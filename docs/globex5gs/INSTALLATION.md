# Install and operate Globex5GS

Globex5GS is an independent fork of [Open5GS](https://github.com/open5gs/open5gs) maintained by Globex Industries. Phase 0.5 changes names, installation behavior and defaults for new configurations. Existing configuration files remain administrator-owned during reinstall or upgrade.

## Defaults

| Parameter | Fresh-install default |
| --- | --- |
| Product | `Globex5GS` |
| UE IPv4 network and mask | `10.30.100.0/22`, `255.255.252.0` |
| TUN interface and IPv4 address | `glbxtun`, `10.30.100.1/22` |
| IPv4 dynamic assignment range | `10.30.100.2`–`10.30.103.254` |
| Reserved IPv4 addresses | Network `10.30.100.0`, gateway `10.30.100.1`, broadcast `10.30.103.255` |
| IPv6 UE network and TUN gateway | `2001:db8:cafe::/48`, `2001:db8:cafe::1/48` |
| UE DNS, in preference order | `10.20.100.6`, `10.20.100.7` |
| Database | `mongodb://localhost/globex5gs` |
| IPv4 and IPv6 forwarding | Persistent on supported native Linux installs |
| NAT | Independently managed by the administrator |

`smf.yaml` provisions the UE address pool and the DNS list for EPC and 5GC. Set the matching subnet and gateway in `upf.yaml` and match the kernel interface. The SMF allocates dynamic addresses and the UPF uses the selected addresses for forwarding. For multiple independently configured SMFs or overlapping routed networks, plan disjoint ranges or equivalent routing isolation. Existing per-DNN pools and static subscriber settings remain available. Use `10.30.100.1/22` where a YAML `subnet` value represents the TUN gateway, or specify the network prefix with an explicit `gateway`. The DNS list provisions UEs only. An IPv6-only session receives no IPv6 DNS server from these IPv4 defaults. Supply reachable IPv6 resolvers in `smf.dns` if required by the deployment. [Network configuration details](NETWORK-DEFAULTS.md)

## Native Linux source install

Use the build dependencies in [DEVELOPMENT.md](DEVELOPMENT.md). Build the reviewed Globex5GS source on the target architecture. The following example uses the system configuration and state paths listed below.

```sh
meson setup build --prefix=/usr/local --sysconfdir=/etc --localstatedir=/var
ninja -C build
sudo meson install -C build --no-rebuild
```

The privileged native Linux install adds forwarding configuration under `/usr/local/lib/sysctl.d/`, independently of the application prefix. On systemd it also provisions the `globex5gs` service account and installs systemd units and networkd TUN definitions. Keep units stopped while reviewing bind addresses, database access, certificates and forwarding requirements. On an approved host that uses networkd, the provided `.netdev` and `.network` configure `glbxtun`. On other network managers, provision the interface through that manager or use the standalone Linux helper `sudo sh misc/netconf.sh`. Confirm with `ip addr show dev glbxtun`.

For a private development installation, set `-Dinstall_host_configuration=false` and use a private prefix. `DESTDIR` stages files without live host configuration. Debian and Ubuntu packages install their vendor drop-in under `/usr/lib/sysctl.d/` and apply it during supported package configuration. Package installation leaves initial service activation to the administrator. Images and containers leave forwarding policy to their runtime or host. See the override order, troubleshooting commands, and IPv6 router-advertisement notes in [FORWARDING.md](FORWARDING.md).

## Debian and Ubuntu packages

Build packages from the reviewed source on ext4 using the Phase 0 Linux build dependencies plus `debhelper` and `fakeroot`. Populate the Meson wraps from the pinned Phase 0 dependencies before building if the packaging environment has no network access. The packages and `.changes` file are written to the source directory's parent.

```sh
DEB_BUILD_OPTIONS=parallel=8 dpkg-buildpackage -b -uc -us
```

Use your approved local packages or package repository on the intended lab host. For a manual service start after checking the complete core configuration, use the `globex5gs-*d.service` names. The repository also provides source-based Fedora and Alpine containers. A native RPM package recipe is not included.

## Migrate from Open5GS

The optional Phase 0.6 trusted LAN profile is installed disabled. Follow the dedicated deployment guide to configure and test it before enabling the service on an authorized Linux host. [Trusted LAN and multicast](MULTICAST.md)

| Item | Globex5GS example |
| --- | --- |
| Version and options | `globex5gs-amfd -v`, `globex5gs-amfd -h` |
| Service and logs | `systemctl status globex5gs-amfd.service`, `journalctl -u globex5gs-amfd.service` |
| Subscriber CLI | `globex5gs-dbctl`, with `DB_URI` for overrides |
| Configurations and certificates | `/etc/globex5gs/`, `/etc/globex5gs/tls/`, `/etc/globex5gs/hnet/` |
| freeDiameter configuration | `/etc/globex5gs/freeDiameter/` |
| Daemon logs | `/var/log/globex5gs/` |
| Private shared libraries | `/usr/local/lib/globex5gs/` for the source command above, `/usr/lib/<multiarch>/globex5gs/` for DEBs |
| Debian package family and account | `globex5gs`, `globex5gs-amf`, `globex5gs-upf`, `globex5gs` service account and group |
| WebUI | `globex5gs-webui.service`, application `/usr/lib/node_modules/globex5gs/`, retained state `/var/lib/globex5gs/webui/` |

Back up the upstream configuration and subscriber database before planning a migration. Review settings and copy only the required values into the new configuration. Point the core and WebUI to the same intended Globex5GS database. Move subscriber data only through an explicitly planned database export and restore. The legacy `Open5GS` Python import remains a compatibility alias for `Globex5GS`, whose default database is `globex5gs`.

Installed files are namespaced. Running both products concurrently with their defaults still conflicts on loopback addresses and listener ports, including SBI 7777, metrics 9090, Diameter 3868, NGAP 38412, S1AP 36412, PFCP 8805, GTP-U 2152 and WebUI 9999. A shared MongoDB server on 27017 can host distinct databases. Separate network namespaces or dedicated hosts are simplest for concurrent operation. On a shared host, also separate bind and peer addresses, network routes, service credentials, UE IPv6 prefixes, PLMNs and RAN associations before starting services.

## WebUI

Build from the reviewed checkout with a compatible Node.js installation. For a native systemd install, `sudo sh docs/assets/webui/install` builds the application and sets a loopback bind by default. Review the bind address, port and database before starting `globex5gs-webui.service`. Keep custom settings private in `/etc/globex5gs/webui.env`. Use `DB_URI`, `HOSTNAME`, or `PORT` there as needed. Application upgrades retain the state directory, service configuration and enablement state. A fresh default database can be initialized with `mongosh mongodb://127.0.0.1/globex5gs docs/assets/webui/mongo-init.js`. Change the inherited initial administrator password before exposing the WebUI. Use `sudo sh docs/assets/webui/uninstall` to remove the unit and application while preserving configuration, secrets and database contents.
