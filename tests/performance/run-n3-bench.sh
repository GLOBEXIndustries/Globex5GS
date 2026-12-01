#!/usr/bin/env bash
set -euo pipefail

launcher=$(realpath -- "$0")
if [[ $$ != 1 ]]; then
    if [[ $EUID == 0 || ( $# -ne 5 && $# -ne 6 ) ]]; then
        echo "Run as the build user: $0 BASE_BUILD ADAPTER_DIR MONGOD LOG_DIR MATRIX [UPF_BINARY]" >&2
        exit 2
    fi
    build=$(realpath -e -- "$1")
    executable=$(realpath -e -- "${6:-$build/src/upf/globex5gs-upfd}")
    exec sudo unshare --mount --propagation private --net --pid --fork --kill-child --mount-proc \
        bash "$launcher" "$(id -un)" "$build" "$(realpath -e -- "$2")" \
        "$(realpath -e -- "$3")" "$(realpath -e -- "$4")" "$(realpath -e -- "$5")" "$executable" \
        "${GLOBEX5GS_PERF_CPUS:-2,4,5,6,7}" "${GLOBEX5GS_PERF_PROFILER:-}" \
        "${GLOBEX5GS_PERF_RX_BATCH:-}" "${GLOBEX5GS_PERF_TX_BATCH:-}" \
        "${GLOBEX5GS_PERF_RX_BUFFER:-}" "${GLOBEX5GS_PERF_TX_BUFFER:-}" \
        "${GLOBEX5GS_PERF_IPERF3:-}" "${GLOBEX5GS_PERF_TUN_QUEUE:-}"
fi

[[ $EUID == 0 && $# == 15 ]]
[[ $(ip -o link show | cut -d: -f2 | xargs) == lo ]]
user=$1
build=$2
adapter=$3
mongod=$4
logs=$5
matrix=$6
upf=$7
cpus=$8
profiler=$9
rx_batch=${10}
tx_batch=${11}
rx_buffer=${12}
tx_buffer=${13}
iperf=${14}
tun_queue=${15}
base_upf="$build/src/upf/globex5gs-upfd"
for option in "$rx_batch" "$tx_batch" "$rx_buffer" "$tx_buffer"; do
    [[ -z $option || $option =~ ^[0-9]+$ ]]
done
if [[ -n $tun_queue ]]; then
    [[ $tun_queue =~ ^[1-9][0-9]{0,4}$ && $tun_queue -le 65535 ]]
fi
if [[ -n $rx_batch$tx_batch$rx_buffer$tx_buffer && $upf == "$base_upf" ]]; then
    echo 'Performance configuration overrides require an explicit Phase 0.7 candidate binary.' >&2
    exit 2
fi
uid=$(id -u "$user")
gid=$(id -g "$user")
[[ $uid != 0 && -x $upf && -x $mongod && -x $build/tests/registration/registration-perf &&
   -x $adapter/n3-traffic ]]
as_user() { runuser -u "$user" -- "$@"; }
umask 077
lab=$(as_user mktemp -d "$logs/n3-series.XXXXXX")
printf 'N3 benchmark output: %s\n' "$lab"
db="$lab/db"
mkdir "$db"
mount -t tmpfs -o "mode=0700,uid=$uid,gid=$gid,nosuid,nodev,noexec,size=2g" tmpfs "$db"
mount -t tmpfs -o mode=0755,size=16m tmpfs /run
control=
cleanup() {
    if [[ -n $control ]]; then
        touch "$lab/done"
        wait "$control" || :
    fi
    as_user "$mongod" --dbpath "$db" --shutdown >/dev/null 2>&1 || :
    find "$lab" -maxdepth 1 -type f -exec chown -h "$uid:$gid" {} +
}
trap cleanup EXIT

ip link set lo up
ip tuntap add name glbxtun mode tun user "$uid"
ip addr add 10.30.100.1/22 dev glbxtun
ip -6 addr add 2001:db8:cafe::1/48 dev glbxtun nodad
if [[ -n $tun_queue ]]; then
    ip link set dev glbxtun txqueuelen "$tun_queue"
fi
ip link set glbxtun up
ip -details link show dev glbxtun >"$lab/tun-configuration.txt"
ip netns add perf-lan
ip link add perf-n6 type veth peer name peer netns perf-lan
ip link set perf-n6 up
ip addr add 192.0.2.1/24 dev perf-n6
ip -n perf-lan link set lo up
ip -n perf-lan link set peer up
ip -n perf-lan addr add 192.0.2.2/24 dev peer
ip -n perf-lan route add 10.30.100.0/22 via 192.0.2.1 dev peer
sysctl -qw net.ipv4.ip_forward=1
ping -qc 1 -W 1 192.0.2.2 >/dev/null

awk -v receive_batch="$rx_batch" -v transmit_batch="$tx_batch" \
    -v receive_buffer="$rx_buffer" -v transmit_buffer="$tx_buffer" '
    {
        print
        if ($0 == "upf:" && (receive_batch transmit_batch receive_buffer transmit_buffer != "")) {
            print "  performance:"
            print "    backend: socket"
            if (receive_batch != "") print "    receive_batch: " receive_batch
            if (transmit_batch != "") print "    transmit_batch: " transmit_batch
            if (receive_buffer != "") print "    receive_buffer: " receive_buffer
            if (transmit_buffer != "") print "    transmit_buffer: " transmit_buffer
        }
    }
' "$build/configs/sample.yaml" >"$lab/core.yaml"
chown "$uid:$gid" "$lab/core.yaml"
if [[ $upf != "$base_upf" ]]; then
    printf '#!/bin/bash\nexec %q "$@"\n' "$upf" > /run/perf-candidate-upf
    chmod 0755 /run/perf-candidate-upf
    mount --bind /run/perf-candidate-upf "$base_upf"
fi
sha256sum "$upf" "$adapter/n3-traffic" "$build/tests/registration/registration-perf" |
    tee "$lab/binaries.sha256"
as_user "$mongod" --bind_ip 127.0.0.1 --port 27017 --dbpath "$db" \
    --nounixsocket --logpath "$lab/mongod.log" --fork
as_user env DB_URI=mongodb://127.0.0.1:27017/globex5gs_performance \
    GLOBEX5GS_PERF_READY="$lab/state" GLOBEX5GS_PERF_DONE="$lab/done" \
    timeout 420s stdbuf -oL -eL "$build/tests/registration/registration-perf" \
    -c "$lab/core.yaml" multi-ue-test >"$lab/session.log" 2>&1 &
control=$!
for _ in {1..600}; do
    [[ ! -s $lab/state ]] || break
    kill -0 "$control" 2>/dev/null || break
    sleep 0.1
done
if [[ ! -s $lab/state ]]; then
    tail -n 70 "$lab/session.log" >&2
    exit 1
fi
pgrep -x globex5gs-upfd >"$lab/upf.pid"
ss -aunmp 'sport = :2152' >"$lab/upf-sockets.txt"
printf 'UPF,gNB send,gNB receive,LAN send,LAN receive\n%s\n' "$cpus" >"$lab/cpu-affinity.csv"
python3 "$(dirname "$launcher")/run-series.py" "$adapter/n3-traffic" "$matrix" "$lab" "$cpus" "$profiler" "$iperf"
touch "$lab/done"
wait "$control"
control=
