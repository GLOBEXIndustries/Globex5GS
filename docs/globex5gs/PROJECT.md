# Globex5GS

Globex Industries maintains Globex5GS, an independent fork of Open5GS for private enterprise LTE and 5G SA. The first development objective is Ethernet PDU sessions for compatible 5G SA UEs on an enterprise Layer 2 data network. Intended use cases include transparent frame transport, external DHCP, broadcast and multicast, and VLAN integration without mandatory NAT. Existing IPv4, IPv6, and IPv4v6 sessions are compatibility requirements.

The intended physical RAN is Nokia AirScale. The experimental core and PLMN will be separate from the existing operational Open5GS deployment. Phase 0 used local software tests and private Linux namespaces. AirScale integration, compatible UE selection and PLMN assignment require a separate engineering and lab effort.

## Repository

| Role | Repository |
| --- | --- |
| Globex Industries origin | [GLOBEXIndustries/Globex5GS](https://github.com/GLOBEXIndustries/Globex5GS) |
| Open5GS upstream | [open5gs/open5gs](https://github.com/open5gs/open5gs) |

On 2026-11-26 both `main` heads and their merge base resolved to `78f1b0af7d79049796158e0fe1ad8147b59f8a7a`. The divergence was 0 commits on each side. The checked-out Meson version is `2.8.0`. The nearest tag is `v2.8.0`, which peels to `157f611a530e292e40ec50f9d23f0ef5d4fcd6a6`. `git describe --tags --long` reports `v2.8.0-464-g78f1b0af7`.

## Licensing and distribution

The checked-out `meson.build` declares `AGPL-3.0-or-later`. The inherited [license](../../LICENSE) contains the AGPL v3 text. The [Debian copyright inventory](../../debian/copyright) records ownership and per-path terms, including third-party code, Meson dependencies and 3GPP-derived materials. Preserve these files and original notices. Review third-party terms, generated materials and the actual packaged dependency set before distribution. Upstream documents a separate commercial licensing option and its contributor agreement for submissions to Open5GS. [Open5GS README](../../README.md)

Before future distribution, review AGPL §§4–6 for license and notice preservation, marking changes, and providing Corresponding Source for covered object code. Review §13 for a prominent, no-charge Corresponding Source offer to remote users of a modified program that supports network interaction. Confirm how the obligations apply to the proposed distribution, hosted services and included components during release review. [GNU AGPL v3](https://www.gnu.org/licenses/agpl-3.0.en.html)

## Project records

| Document | Contents |
| --- | --- |
| [DEVELOPMENT.md](DEVELOPMENT.md) | Workstation, Git, package setup and baseline reproduction |
| [INSTALLATION.md](INSTALLATION.md) | Globex5GS defaults, package and source installs, and migration |
| [FORWARDING.md](FORWARDING.md) | Native forwarding installation, administrator overrides and isolation |
| [NETWORK-DEFAULTS.md](NETWORK-DEFAULTS.md) | UE address allocation and DNS behavior |
| [MULTICAST.md](MULTICAST.md) | Routed trusted LAN access, multicast, discovery and lab evidence |
| [PERFORMANCE.md](PERFORMANCE.md) | Phase 0.7 baseline, optimized comparisons and qualification status |
| [USER-PLANE-ARCHITECTURE.md](USER-PLANE-ARCHITECTURE.md) | Packet ownership, socket batching and session-state boundaries |
| [UPF-V2-ARCHITECTURE.md](UPF-V2-ARCHITECTURE.md) | Experimental parallel forwarding, ordering and PFCP ownership |
| [UPF-V2-DEPLOYMENT.md](UPF-V2-DEPLOYMENT.md) | Isolated native backend configuration, diagnostics and rollback |
| [UPF-V2-PERFORMANCE.md](UPF-V2-PERFORMANCE.md) | Native UPF validation, measured performance and qualification gates |
| [BENCHMARKING.md](BENCHMARKING.md) | Reproducible single-session N3/N6 harness and profiling |
| [HARDWARE-RECOMMENDATIONS.md](HARDWARE-RECOMMENDATIONS.md) | Observed hardware, NUMA and virtualization guidance |
| [KERNEL-TUNING.md](KERNEL-TUNING.md) | Socket profiles and MTU budgets |
| [ACCELERATION.md](ACCELERATION.md) | Backend candidates and performance diagnostics |
| [BITRATES.md](BITRATES.md) | Provisioning and wire bitrate limits |
| [PHASE-0.5.md](PHASE-0.5.md) | Rebranding, installation and regression evidence |
| [BASELINE.md](BASELINE.md) | Build and automated test evidence |
| [TESTING.md](TESTING.md) | Network lab and simulator assessment |
| [ARCHITECTURE.md](ARCHITECTURE.md) | Source and test harness map |
| [ETHERNET-PDU.md](ETHERNET-PDU.md) | Standards and open design questions |
| [CI.md](CI.md) | Inherited workflows and proposed CI |
| [ROADMAP.md](ROADMAP.md) | Phase boundaries and Phase 1 deliverables |
| [CHANGELOG.md](CHANGELOG.md) | Globex5GS initialization record |
