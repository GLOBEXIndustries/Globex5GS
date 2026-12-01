"""LAN peer for the three-UE NGAP/N3 multicast test."""

import ipaddress
import selectors
import socket
import struct
import sys
import time


def peer(interface, ready_file):
    index = socket.if_nametoindex(interface)
    local4, local6 = "192.0.2.2", "2001:db8:60::2"
    ports = (49731, 45971)
    lan_groups = ("239.214.23.19", "ff15::17a")
    ue_groups = ("239.214.23.91", "ff15::97d")
    mdns_groups = ("224.0.0.251", "ff02::fb")
    mdns_payload = (struct.pack("!6H", 0, 0, 1, 0, 0, 0) +
                    b"\x04_lab\x04_tcp\x05local\x00\x00\x0c\x00\x01")
    with selectors.DefaultSelector() as selector:
        control = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        control.bind((local4, 34795))
        selector.register(control, selectors.EVENT_READ, "control")
        senders = []
        mdns_senders = []
        for family, local, group in zip((socket.AF_INET, socket.AF_INET6),
                                         (local4, local6), ue_groups):
            sender = socket.socket(family, socket.SOCK_DGRAM)
            sender.bind((local, ports[0]))
            mdns_sender = socket.socket(family, socket.SOCK_DGRAM)
            mdns_sender.bind((local, 5353))
            listener = socket.socket(family, socket.SOCK_DGRAM)
            if family == socket.AF_INET6:
                listener.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_V6ONLY, 1)
            listener.bind(("" if family == socket.AF_INET else "::", ports[1]))
            if family == socket.AF_INET:
                sender.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF,
                                  socket.inet_aton(local))
                sender.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 36)
                mdns_sender.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_IF,
                                       socket.inet_aton(local))
                mdns_sender.setsockopt(socket.IPPROTO_IP, socket.IP_MULTICAST_TTL, 255)
                listener.setsockopt(socket.IPPROTO_IP, socket.IP_ADD_MEMBERSHIP,
                                    socket.inet_aton(group) + socket.inet_aton(local))
                listener.setsockopt(socket.IPPROTO_IP, socket.IP_RECVTTL
                                    if hasattr(socket, "IP_RECVTTL") else 12, 1)
            else:
                sender.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_MULTICAST_IF, index)
                sender.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_MULTICAST_HOPS, 36)
                mdns_sender.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_MULTICAST_IF, index)
                mdns_sender.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_MULTICAST_HOPS, 255)
                listener.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_JOIN_GROUP,
                                    socket.inet_pton(family, group) + struct.pack("=I", index))
                listener.setsockopt(socket.IPPROTO_IPV6, socket.IPV6_RECVHOPLIMIT, 1)
            selector.register(listener, selectors.EVENT_READ, family)
            senders.append(sender)
            mdns_senders.append(mdns_sender)
        with open(ready_file, "x", encoding="ascii"):
            pass
        seen = set()
        while True:
            for key, _ in selector.select():
                if key.data == "control":
                    command, address = control.recvfrom(32)
                    assert address[0] == "192.0.2.1", address
                    if command == b"done":
                        assert seen == {socket.AF_INET, socket.AF_INET6}, seen
                        return
                    assert command in {b"4n", b"4r", b"6n", b"6r", b"4m", b"6m", b"4b"}, command
                    ipv6 = command[:1] == b"6"
                    if command == b"4b":
                        start = time.monotonic()
                        for sequence in range(1000):
                            delay = start + sequence / 1000 - time.monotonic()
                            if delay > 0:
                                time.sleep(delay)
                            payload = struct.pack("!I", sequence) + bytes(1196)
                            senders[0].sendto(payload, (lan_groups[0], ports[1]))
                        print(f"LAN sent 1,000 packets in {time.monotonic() - start:.3f}s",
                              flush=True)
                        continue
                    if command[1:] == b"m":
                        endpoint = ((mdns_groups[1], 5353, 0, index) if ipv6
                                    else (mdns_groups[0], 5353))
                        mdns_senders[ipv6].sendto(mdns_payload, endpoint)
                    else:
                        endpoint = ((lan_groups[1], ports[1], 0, index) if ipv6
                                    else (lan_groups[0], ports[1]))
                        senders[ipv6].sendto(b"lan-probe", endpoint)
                else:
                    data, ancillary, _, address = key.fileobj.recvmsg(1024, 64)
                    hop_values = [struct.unpack("=i", value)[0]
                                  for level, kind, value in ancillary
                                  if (level, kind) in ((socket.IPPROTO_IP, socket.IP_TTL),
                                                       (socket.IPPROTO_IPV6, socket.IPV6_HOPLIMIT))]
                    assert hop_values == [35], hop_values
                    assert key.data not in seen, ("duplicate uplink", address)
                    assert data == b"ue-packet" and address[1] == ports[0], (data, address)
                    assert ipaddress.ip_address(address[0]) in ipaddress.ip_network(
                        "10.30.100.0/22" if key.data == socket.AF_INET
                        else "2001:db8:cafe::/48"), address
                    seen.add(key.data)
                    print(f"LAN received original UE endpoint {address} with hop count 35",
                          flush=True)


if __name__ == "__main__":
    peer(*sys.argv[1:])
