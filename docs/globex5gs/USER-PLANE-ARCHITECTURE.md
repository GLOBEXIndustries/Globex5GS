# User-plane architecture

Globex5GS processes N3 and N6 traffic using the UPF's socket backend and the existing PFCP forwarding model. This phase operates on IP PDU sessions. Trusted LAN routing, address ownership, DNN boundaries, multicast and discovery retain their Phase 0.6 behavior. [Trusted LAN architecture](MULTICAST.md)

## Packet and control ownership

One event-loop thread runs PFCP FSM work, session timers and N3/N6 callbacks. UDP and TUN descriptors are nonblocking. Before Phase 0.7, the callbacks already drained up to 32 packets per readiness event, while each GTP-U receive, GTP-U send and TUN read or write used an individual syscall. Linux epoll is level-triggered here and can deliver another readiness event after a bounded callback. Session and rule pointers stay on the owner thread. This avoids changing the lifetime and locking assumptions made by PFCP modification, handover, downlink notification and release. [Linux networking scaling](https://docs.kernel.org/networking/scaling.html)

| Path | State-dependent operations |
| --- | --- |
| N3 ingress | Strip and validate the UDP-carried GTP-U header. Resolve TEID or session, inspect QFI and packet filter, and check UE source address or framed route. Forward through existing FAR and usage-accounting behavior. |
| N6 ingress | Read the TUN or TAP packet, classify multicast or look up the UE by IPv4 or IPv6 ownership, and fall back to the framed-route trie where applicable. Resolve PDR/FAR and account usage before forwarding or buffering. |
| N3 egress | Build the GTP-U header in reserved packet headroom with the selected TEID and applicable QFI. Transfer packet ownership to the send path or the existing idle FAR buffer. |
| Multicast | Match the trusted TUN/DNN, verify each recipient's current rule and address ownership, exclude the originating session, and allocate independent storage when the existing PFCP path can buffer or mutate the packet. |

URR volume and packet counts use 64-bit values. Their threshold and timing behavior remains on the forwarding path. The baseline deliberately leaves expensive per-QFI Prometheus calls disabled. Optional socket batches use aggregate event-loop counters and publish deltas once a second. The throughput report separates kernel ingress drops, socket drops, UPF validation drops and simulator receive loss. [Performance measurements](PERFORMANCE.md)

## Linux socket batching

The receive path can make one nonblocking `recvmmsg` call for up to the configured batch limit. Some or all slots can be empty when only a few datagrams are available. Talloc builds reuse unused slots in later callbacks. Fixed-pool builds return spare receive buffers at callback exit to keep them available to TUN and idle downlink buffering. A validated receive transfers that slot to the existing packet processor, which owns it until forwarding, buffering or disposal. Truncated and undersized GTP datagrams are discarded. If every receive allocation fails, the callback discards one pending datagram and gives the rest of the event loop a turn.

The transmit queue accepts only G-PDUs already approved and encapsulated by the existing PFCP path. It owns packet buffers and snapshots the send address and TEID. The queue batches consecutive packets using the same socket, flushes before returning from the callback and discards a bounded suffix under backpressure. Partial progress, interrupted calls and individual datagram errors preserve the order of the remaining attempts. The callback also flushes before immediate N3 Echo or Error Indication transmission, and before allocating a local TAP ARP or Neighbor Discovery reply. Idle FAR buffers, End Markers and PFCP transmissions retain their existing ownership and ordering. The queue never spans a PFCP event or shutdown boundary. The UDP port, encapsulation format and Linux TUN setup are unchanged. [Batch receiving](https://man7.org/linux/man-pages/man2/recvmmsg.2.html) · [Batch sending](https://man7.org/linux/man-pages/man2/sendmmsg.2.html)

Both batch sizes default to one. An explicitly requested Linux batch is bounded at 32. If the running kernel lacks one of the syscalls, the daemon logs the affected direction's fallback. Packet capacity remains bounded by the existing UPF buffer pool and `OGS_MAX_PKT_LEN`. Multicast still uses independent copies, since existing buffering can retain and mutate each GTP header. Socket batching reduces syscalls on the same forwarding path. Each datagram still traverses the kernel socket and TUN mechanisms.

## Parallel state and deployment boundaries

Adding receive queues alone can leave one UE's N3 traffic on one receive queue, because its outer IP, UDP and TEID are shared across inner flows. Notify-based handoff to another thread also adds a transfer for each packet. TUN multiqueue and inner-header steering would need measurements of single-session flow distribution and queue locality before it would make sense to add forwarding workers. [Linux multiqueue TUN](https://docs.kernel.org/networking/tuntap.html) · [Hardware and virtualization](HARDWARE-RECOMMENDATIONS.md)

A stateful worker design would need a generation-bound immutable PDR/FAR/QER read view, live URR accounting and deferred reclamation after all workers and queues have released that generation. Same-inner-flow packets must map to the same worker while a generation is active. Release and handover must quiesce queues before returning TEIDs or sending End Markers. Offload can only act on rule sets it implements faithfully. Buffered multicast, framed routes, complex policy, session transition and IPv6 link behavior need a safe path back to the state owner. No parallel forwarding workers or offload backend are active in this build. [Acceleration assessment](ACCELERATION.md)
