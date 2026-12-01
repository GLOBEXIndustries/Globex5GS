# Isolated N3 performance fixture

The fixture establishes one simulated UE and one PDU session through the existing NAS, NGAP, SMF and PFCP test paths. It retains the provisioned session while traffic endpoints use the real N3 UDP socket and the Linux N6 TUN and veth path. Linux namespaces isolate the lab. The fixture uses one disposable MongoDB and synthetic subscriber. Keep output directories and packet traces private and outside Git.

## Run a comparison

Use an already-built native Linux release tree with the existing registration test. Prepare one adapter from the frozen baseline and reuse it with both test binaries. The prepare script compiles a copy of the multi-UE fixture with one UE and a hold point, then links it against the existing test objects under the release tree. It also builds the native traffic endpoints. The frozen source is read-only.

```bash
python3 tests/performance/prepare.py "$BASE_BUILD" "$ADAPTER_DIR"
bash tests/performance/run-n3-bench.sh \
  "$BASE_BUILD" "$ADAPTER_DIR" "$MONGOD" "$LOG_DIR" tests/performance/matrix.csv

GLOBEX5GS_PERF_RX_BATCH=16 GLOBEX5GS_PERF_TX_BATCH=16 \
bash tests/performance/run-n3-bench.sh \
  "$BASE_BUILD" "$ADAPTER_DIR" "$MONGOD" "$LOG_DIR" tests/performance/matrix.csv \
  "$CANDIDATE_BUILD/src/upf/globex5gs-upfd"
```

Supply absolute paths for the existing build, MongoDB binary and log directory. The runner selects a candidate UPF only in the disposable mount namespace, using its own release libraries. Other network functions, test state, CPU assignments, generator and matrix are shared. Copy this test directory into the Linux scratch workspace before changing any scripts used by active runs.

- `quick.csv` checks uplink, downlink and simultaneous bidirectional connectivity at a low offered rate before a long run.
- `matrix.csv` exercises 64-, 512- and 1,400-byte inner IP packets, one or 16 flows, and repeated high-rate runs.
- `GLOBEX5GS_PERF_CPUS` sets five distinct logical CPU IDs for UPF, gNB transmit, gNB receive, LAN transmit and LAN receive. The example default is `2,4,5,6,7`. Record available CPUs and concurrent workload for each comparison.
- `GLOBEX5GS_PERF_RX_BATCH`, `GLOBEX5GS_PERF_TX_BATCH`, `GLOBEX5GS_PERF_RX_BUFFER` and `GLOBEX5GS_PERF_TX_BUFFER` generate optional candidate `upf.performance` settings in the scratch YAML. Measure the one-packet and batched cases against the same effective socket capacities. Check `upf-sockets.txt` for Linux's reported capacities, including its buffer accounting, and keep any intentionally tuned run separate.

## Separate profiling and TCP fixtures

Set `GLOBEX5GS_PERF_PROFILER=strace` for syscall counts or set it to the absolute path of a Linux `perf` binary for software CPU-clock samples. Run these separately using `profile.csv`. Tracing changes timing and queue loss, so use its syscall counts and stacks for attribution.

Use `tcp.csv` and optionally set `GLOBEX5GS_PERF_IPERF3` to the absolute path of an installed or extracted iperf3 binary. The client runs in a separate UE namespace, with a native adapter carrying that Linux TUN over the provisioned N3 session. LAN iperf3 checks the original UE source address. The fixture measures one and four TCP streams in both directions and records adapter CPU, forwarding and errors separately.

The JSONL measurements distinguish offered, sent and received rates, inner IP and application throughput, duplicate and reordered packets, sampled one-way latency, process CPU, TUN errors and drops, UDP errors and supported UPF I/O counters. One-way timestamps come from the same Linux monotonic clock, one stamp per send burst. These results cover the software N3 and N6 path using loopback and veth. The virtual endpoints, their CPU use, local socket queues and operating-system scheduling affect the observed ceiling. Hardware and over-the-air evaluation require an independent lab run.
