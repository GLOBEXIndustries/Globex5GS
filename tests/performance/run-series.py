"""Run paired native traffic endpoints against a held, provisioned N3 session."""

import csv
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import time
from urllib.request import build_opener, ProxyHandler
from urllib.error import URLError


def process_times(pid):
    lines = Path(f"/proc/{pid}/stat").read_text().rsplit(")", 1)[1].split()
    ticks = os.sysconf("SC_CLK_TCK")
    return {name: int(lines[index]) / ticks for name, index in (("user", 11), ("system", 12))}


def process_status(pid):
    wanted = ("VmRSS", "VmHWM", "voluntary_ctxt_switches", "nonvoluntary_ctxt_switches")
    report = {}
    for line in Path(f"/proc/{pid}/status").read_text().splitlines():
        field, _, value = line.partition(":")
        if field in wanted:
            report[field] = int(value.split()[0])
    contexts = ("voluntary_ctxt_switches", "nonvoluntary_ctxt_switches")
    report.update(dict.fromkeys(contexts, 0))
    for thread in Path(f"/proc/{pid}/task").iterdir():
        try:
            for line in (thread / "status").read_text().splitlines():
                field, _, value = line.partition(":")
                if field in contexts:
                    report[field] += int(value)
        except FileNotFoundError:
            continue
    return report


def udp_stats():
    rows = [line.split() for line in Path("/proc/net/snmp").read_text().splitlines()
            if line.startswith("Udp:")]
    return {key: int(value) for key, value in zip(rows[0][1:], rows[1][1:])}


def link_stats():
    data = json.loads(subprocess.check_output(
        ["ip", "-j", "-s", "link", "show", "dev", "glbxtun"], text=True))
    counters = data[0]["stats64"]
    return {f"{direction}_{name}": counters[direction][name]
            for direction in ("rx", "tx") for name in ("packets", "bytes", "errors", "dropped")}


def upf_metrics():
    prefix = "globex5gs_upf_gtpu_"
    opener = build_opener(ProxyHandler({}))
    try:
        with opener.open("http://127.0.0.7:9090/metrics", timeout=0.3) as stream:
            lines = stream.read().decode("ascii").splitlines()
    except (OSError, URLError):
        return {}
    counters = {}
    for line in lines:
        if line.startswith(prefix):
            name, value, *_ = line.split()
            counters[name.removeprefix(prefix)] = int(float(value))
    return counters


def difference(before, after):
    return {key: after[key] - value for key, value in before.items()}


def leg(sender, receiver, size, seconds):
    if sender["sent"] <= 0 or receiver["received"] <= 0:
        raise RuntimeError(f"No validated user-plane traffic: sender={sender!r}, receiver={receiver!r}")
    good = receiver["received"]
    return {
        "offered_pps": round(sender["offered"] / seconds, 3),
        "sent_pps": round(sender["sent"] / seconds, 3),
        "received_pps": round(good / seconds, 3),
        "loss_percent": round(100 * (sender["sent"] - good) / sender["sent"], 5),
        "inner_mbps": round(good * size * 8 / seconds / 1e6, 3),
        "application_mbps": round(good * (size - 28) * 8 / seconds / 1e6, 3),
        "sender": sender,
        "receiver": receiver,
    }


def profile_command(profiler, pid, path):
    if profiler == "strace":
        return ["strace", "-f", "-c", "-o", str(path.with_suffix(".strace")), "-p", str(pid)]
    return [profiler, "record", "-F", "199", "-e", "cpu-clock", "--call-graph", "dwarf,8192",
            "-o", str(path.with_suffix(".perf.data")), "-p", str(pid)]


def create_ue_link(ue):
    for command in (
        ["ip", "netns", "add", "perf-ue"],
        ["ip", "-n", "perf-ue", "link", "set", "lo", "up"],
        ["ip", "netns", "exec", "perf-ue", "ip", "tuntap", "add", "name", "perf-ue0", "mode", "tun"],
        ["ip", "-n", "perf-ue", "link", "set", "perf-ue0", "mtu", "1400", "up"],
        ["ip", "-n", "perf-ue", "addr", "add", f"{ue}/22", "dev", "perf-ue0"],
        ["ip", "-n", "perf-ue", "route", "add", "192.0.2.0/24", "via", "10.30.100.1"],
    ):
        subprocess.run(command, check=True)


def tcp_case(binary, iperf, lab, state, cpus, pid, case):
    if not iperf:
        raise ValueError("TCP fixture requires iperf3 on PATH or GLOBEX5GS_PERF_IPERF3")
    if not case["name"].replace("_", "").replace("-", "").isalnum():
        raise ValueError("invalid TCP case label")
    iperf = Path(iperf).resolve(strict=True)
    args = [str(iperf)]
    library = iperf.parent.parent / "lib/x86_64-linux-gnu"
    if library.is_dir():
        args = ["env", f"LD_LIBRARY_PATH={library}", *args]
    seconds, parallel = int(case["seconds"]), int(case["flows"])
    reverse = case["mode"] == "tcp-dl"
    name = case["name"]
    ue, lan, *gtp = state
    adapter = Path(binary).with_name("n3-tun")
    command = ["taskset", "-c", str(cpus[1]), str(adapter), *gtp]
    listener = ["ip", "netns", "exec", "perf-lan", "taskset", "-c", str(cpus[3]),
                *args, "-s", "-1", "-B", lan, "-J"]
    client = ["ip", "netns", "exec", "perf-ue", "taskset", "-c", str(cpus[2]),
              *args, "-c", lan, "-t", str(seconds), "-P", str(parallel), "-M", "1300", "-J"]
    if reverse:
        client.append("-R")
    with ((lab / f"{name}.stderr").open("w") as errors,
          subprocess.Popen(command, stdout=subprocess.PIPE, stderr=errors, text=True) as bridge,
          subprocess.Popen(listener, stdout=subprocess.PIPE, stderr=errors, text=True) as server):
        if bridge.stdout.readline().strip() != "ready":
            raise RuntimeError("the test UE's N3/TUN adapter failed to start")
        try:
            for _ in range(50):
                result = subprocess.check_output(
                    ["ip", "netns", "exec", "perf-lan", "ss", "-n", "-l", "-t", "sport", "=", ":5201"],
                    text=True,
                )
                if ":5201" in result:
                    break
                time.sleep(0.05)
            else:
                raise RuntimeError("iperf3 listener failed to start")
            upf_before = process_times(pid)
            bridge_before = process_times(bridge.pid)
            output = subprocess.check_output(client, text=True, stderr=errors, timeout=seconds + 12)
            upf_cpu = difference(upf_before, process_times(pid))
            bridge_cpu = difference(bridge_before, process_times(bridge.pid))
            peer = server.communicate(timeout=8)[0]
            (lab / f"{name}.client.json").write_text(output)
            (lab / f"{name}.server.json").write_text(peer)
            client_data, server_data = json.loads(output), json.loads(peer)
            if "error" in client_data or "error" in server_data:
                raise RuntimeError(f"iperf3 reported an error, see {lab}/{name}.client.json")
            if any(link["remote_host"] != ue for link in server_data["start"]["connected"]):
                raise RuntimeError("test LAN peer saw a translated UE address")
            bridge.terminate()
            adapter_stats = json.loads(bridge.communicate(timeout=4)[0])
            return {
                "name": name, "mode": case["mode"], "flows": parallel, "seconds": seconds,
                "application_mbps": client_data["end"]["sum_received"]["bits_per_second"] / 1e6,
                "tcp_retransmits": client_data["end"]["sum_sent"].get("retransmits"),
                "upf_cpu_seconds": upf_cpu, "adapter_cpu_seconds": bridge_cpu,
                "adapter": adapter_stats,
            }
        finally:
            for process in (server, bridge):
                if process.poll() is None:
                    process.terminate()
                    process.wait(timeout=4)


def run_case(binary, lab, state, cpus, profiler, pid, case):
    name, mode, size, pps, seconds, flows = (case[key] for key in
                                            ("name", "mode", "inner_bytes", "pps", "seconds", "flows"))
    if not name.replace("_", "").replace("-", "").isalnum() or mode not in ("ul", "dl", "bidir"):
        raise ValueError(f"invalid benchmark case {name}")
    size, pps, seconds, flows = map(int, (size, pps, seconds, flows))
    gate = lab / f"{name}.start"
    gnb_mode = {"ul": "tx", "dl": "rx", "bidir": "both"}[mode]
    lan_mode = {"ul": "rx", "dl": "tx", "bidir": "both"}[mode]
    common = [*state, *map(str, (size, pps, seconds, flows))]
    gnb = [binary, "gnb", gnb_mode, *common, str(cpus[1]), str(cpus[2]), str(gate)]
    lan = ["ip", "netns", "exec", "perf-lan", binary, "lan", lan_mode, *common,
           str(cpus[3]), str(cpus[4]), str(gate)]
    children = []
    tracer = None
    with (lab / f"{name}.stderr").open("w") as diagnostics:
        try:
            for command in (gnb, lan):
                children.append(subprocess.Popen(
                    command, stdout=subprocess.PIPE, stderr=diagnostics, text=True))
            for child in children:
                if child.stdout.readline().strip() != "ready":
                    raise RuntimeError(f"traffic process failed before the start barrier: {child.args}")
            if profiler:
                tracer = subprocess.Popen(profile_command(profiler, pid, lab / name),
                                          stderr=diagnostics, stdout=subprocess.DEVNULL)
                time.sleep(0.15)
            before = process_times(pid)
            before_status = process_status(pid)
            before_udp = udp_stats()
            before_tun = link_stats()
            before_metrics = upf_metrics()
            gate_tmp = gate.with_suffix(".tmp")
            gate_tmp.write_text(f"{time.monotonic_ns() + 250_000_000}\n")
            gate_tmp.replace(gate)
            results = []
            for child in children:
                output, _ = child.communicate(timeout=seconds + 10)
                if child.returncode:
                    raise subprocess.CalledProcessError(child.returncode, child.args)
                results.append(json.loads(output))
            final_status = process_status(pid)
            after_metrics = upf_metrics()
            outcome = {
                "name": name, "mode": mode, "pps_target_per_direction": pps,
                "inner_bytes": size, "flows": flows, "seconds": seconds,
                "upf_cpu_seconds": difference(before, process_times(pid)),
                "upf_process": final_status,
                "upf_context_switches": {
                    key: final_status[key] - before_status[key]
                    for key in before_status if key.endswith("_switches")
                },
                "upf_namespace_udp": difference(before_udp, udp_stats()),
                "upf_tun": difference(before_tun, link_stats()),
                "upf_io_metrics": difference(
                    {key: value for key, value in before_metrics.items() if key in after_metrics},
                    after_metrics,
                ),
            }
            if mode in ("ul", "bidir"):
                outcome["uplink"] = leg(results[0], results[1], size, seconds)
            if mode in ("dl", "bidir"):
                outcome["downlink"] = leg(results[1], results[0], size, seconds)
            return outcome
        finally:
            for child in children:
                if child.poll() is None:
                    child.terminate()
                child.wait(timeout=4)
            if tracer is not None and tracer.poll() is None:
                tracer.send_signal(signal.SIGINT)
                tracer.wait(timeout=5)


def main():
    binary, matrix, root, pinning, profiler, iperf = sys.argv[1:]
    lab = Path(root)
    cpus = list(map(int, pinning.split(",")))
    if len(cpus) != 5 or len(set(cpus)) != 5 or not set(cpus) <= os.sched_getaffinity(0):
        raise ValueError("specify 5 distinct allowed CPU IDs: UPF,gNB TX,gNB RX,LAN TX,LAN RX")
    pid = int((lab / "upf.pid").read_text().strip())
    for thread in Path(f"/proc/{pid}/task").iterdir():
        os.sched_setaffinity(int(thread.name), {cpus[0]})
    state = (lab / "state").read_text().split()
    if len(state) != 6:
        raise ValueError(f"unexpected session state {state!r}")
    # Registration emits UE IPv4, gNB IPv4, UPF IPv4, two TEIDs, and QFI.
    state.insert(1, "192.0.2.2")
    with open(matrix, newline="") as stream:
        cases = list(csv.DictReader(stream))
    tcp_modes = ("tcp-ul", "tcp-dl")
    if any(case["mode"] in tcp_modes for case in cases):
        create_ue_link(state[0])
    with (lab / "measurements.jsonl").open("w") as results:
        for case in cases:
            if case["mode"] in tcp_modes:
                record = tcp_case(binary, iperf or shutil.which("iperf3"), lab, state, cpus, pid, case)
            else:
                record = run_case(binary, lab, state, cpus, profiler, pid, case)
            text = json.dumps(record, sort_keys=True)
            print(text, flush=True)
            results.write(text + "\n")
            results.flush()


if __name__ == "__main__":
    main()
