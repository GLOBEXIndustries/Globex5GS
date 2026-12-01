# User-plane acceleration assessment

Globex5GS currently uses its UDP socket and Linux TUN/TAP backend. The Linux Phase 0.7 socket backend can batch GTP-U I/O on that path. The forwarding state and policy remain in the UPF. The options below are candidates for separate qualification once repeated lab runs attribute a bottleneck to an identifiable datapath cost.

## Candidate backends

| Candidate | Function and boundary | Evidence needed before integration |
| --- | --- | --- |
| Linux GTP kernel interface | Kernel GTP-U tunnel endpoints move eligible inner-IP encapsulation and decapsulation to the network stack. A userspace control plane programs tunnels over netlink. The driver source carries IPv6 support beyond the older protocol overview. Globex5GS would have to map PFCP rules, peer and TEID lifecycle, and required N3 extension handling to the tested kernel implementation. [Linux kernel GTP](https://docs.kernel.org/networking/gtp.html), [Linux GTP driver source](https://raw.githubusercontent.com/torvalds/linux/master/drivers/net/gtp.c) | Verify exact kernel and ABI, outer and inner IPv4/IPv6, PDU Session Container and QFI, mobility/path changes, idle buffering, PFCP report/accounting behavior and policy handling before carving out a fast path. |
| XDP and AF_XDP | XDP can classify packets near receive. AF_XDP feeds userspace through a per-queue socket and UMEM rings. Driver and queue support determine whether AF_XDP zero copy is available. The application must retain validated classification, ownership of UMEM frames and correct handoff for traffic it does not consume. [Linux AF_XDP](https://docs.kernel.org/networking/af_xdp.html) | Compare copy and supported zero-copy modes on the intended NIC. Verify RSS/queue binding, redirect/pass behavior, checksums and offloads, memory and lifecycle pressure, IPv6 extensions and fragmentation, GTP-U path messages, and coexistence with management traffic. |
| DPDK | Poll-mode drivers can run a userspace packet path with explicitly provisioned cores, queues and DMA-visible memory. Devices and drivers vary in whether they use VFIO, bifurcated ownership or another mechanism. [DPDK system requirements](https://doc.dpdk.org/guides/linux_gsg/sys_reqs.html), [DPDK Linux drivers](https://doc.dpdk.org/guides/linux_gsg/linux_drivers.html) | Qualify a supported driver and isolated lab interfaces. Show NUMA-aware memory and queue ownership, a clear kernel integration boundary, comparable throughput and CPU budget, and safe cleanup with reclaim of traffic ownership. Preserve operational management and counters. |
| FD.io VPP | VPP includes a GTP-U tunnel graph with IPv4/IPv6 paths, configurable decap next nodes, a QFI option and flow-offload hooks. A separate dataplane integration requires control APIs and consistent session state across the UPF and VPP. [VPP GTP-U interface](https://docs.fd.io/vpp/25.02/cli-reference/clis/clicmd_src_plugins_gtpu.html), [VPP GTP-U implementation](https://raw.githubusercontent.com/FDio/vpp/master/src/plugins/gtpu/gtpu.c) | Demonstrate ownership and ordering for PFCP session updates, recovery after failed updates, and comparable results for forwarding, policy, buffering, usage reporting, discovery scope and multicast. Validate the actual NIC/VPP version for hardware flow offload. |

Keep the Linux socket path as the reference during any backend evaluation. Compare unchanged UE and independently checked packet-level results for IPv4, IPv6, IPv4v6, EPC attachment with data, 5G registration with data, N3/N9 encapsulation where applicable, multicast and broadcast policy, QoS and accounting, and idle buffering and mobility. Check sustained and burst load alongside near-idle latency and overload recovery. Link speed, device nodes, compiled kernel features and a supported driver are readiness signals. Wire goodput, CPU cost and loss require a measured workload on a controlled topology. [Hardware and virtualization](HARDWARE-RECOMMENDATIONS.md)

Linux multiqueue TUN/TAP requires multiple descriptors opened for the same interface with `IFF_MULTI_QUEUE`. Sysfs queue directories, NIC RSS queues and worker affinity each describe different layers. Confirm matching packet distribution and descriptor ownership before evaluating more workers. [Linux TUN/TAP](https://docs.kernel.org/networking/tuntap.html), [Linux networking scaling](https://docs.kernel.org/networking/scaling.html)

An isolated WSL2 veth accepted a minimal pass-only program in generic XDP mode and reported a JIT-compiled program. The kernel also allowed opening an AF_XDP socket. The test attached only to a new private veth, and removed the program when finished. It exercised neither a UMEM-backed receive queue nor native driver zero copy. Kernel GTP was disabled in the running kernel configuration. Direct NIC ownership and physical offload capabilities were unavailable.

AF_XDP is the next hardware qualification candidate because it can retain the Globex5GS PFCP control plane while moving frame I/O to explicit queues. It still needs a proven design for policy publication, bounded slow-path handling, and physical NIC support for single-session inner-flow steering. The existing PFCP-based UPG-VPP is a useful independent comparison, with its own implementation and feature set to validate. Its availability does not establish parity for trusted-LAN multicast and discovery, QER behavior, or future Ethernet PDU support. [UPG-VPP](https://github.com/travelping/upg-vpp)

Keep licensing provenance part of backend evaluation. The reviewed VPP tree uses Apache 2.0, and DPDK identifies component licenses in its own inventory. Select the exact runtime, drivers and linkage model before reviewing redistribution obligations. This phase adds no such code or build dependency. [VPP license](https://github.com/FDio/vpp/blob/master/LICENSE) · [DPDK licensing inventory](https://github.com/DPDK/dpdk/blob/main/license/README) · [Globex5GS licensing requirements](PROJECT.md#licensing-and-distribution)

## Performance diagnostics

`globex5gs-perfcheck` is installed with the UPF on Linux and can run as a regular user. It reads kernel and process data, runs query-only `ip`/`ethtool`/`lspci`/`lscpu` commands when available, and samples counters for one second by default. Zero seconds gives a snapshot. Use the program in the network namespace containing the UPF's interfaces. Use `--upf-pid` if several Globex5GS UPFs are visible. Linux can restrict access to another user's descriptors, socket details and mapped-memory NUMA data. Reported CPU, NIC and UDP counters include other workloads visible in the same environment. RSS output summarizes the indirection table without its key.

```sh
globex5gs-perfcheck --interface enp1s0 --tun glbxtun \
  --inner-mtu 1400 --gtpu-outer-family ipv4 --sample-seconds 2
```

Use `--interface` for each candidate N3 link to check against the expected UE MTU. The estimate includes outer IP, UDP and a 16-byte GTP-U header typical of N3 traffic with a PDU Session Container. Additional extensions, VLAN path and MTU limits, and IPsec can change the result. Verify an actual N3 trace or an independently measured path MTU. The diagnostic identifies the socket backend from the visible TUN and standard UDP/2152 descriptors. Custom GTP-U ports and inaccessible descriptors can leave the backend undetermined. Socket queue occupancy is a snapshot. Where the installed `ss` and Linux permissions expose kernel socket buffer limits, these can differ from requested values due to kernel clamping and accounting. Sampled UDP kernel counters are namespace-wide.

Pass `--subscriber-limits` only with a local, sanitized JSON file containing numeric AMBR in kbit/s. Both arrays are optional, with at least one required. The diagnostic prints counts and directional ranges. The example uses synthetic values.

```json
{
  "subscriber_ambr_kbps": [{ "uplink": 100000, "downlink": 250000 }],
  "session_ambr_kbps": [{ "uplink": 50000, "downlink": 200000 }]
}
```

Read the test subscriber provisioning and negotiated policy when lab goodput falls near a configured cap. An aggregate of provisioned limits gives configuration evidence. Effective rules and limits on the radio, peer and dataplane are independently measurable. Keep the input outside the worktree and exclude identifiers, authentication material, and database connection information. Use a disposable lab namespace when additional traffic probes are required. [Isolated testing](TESTING.md)
