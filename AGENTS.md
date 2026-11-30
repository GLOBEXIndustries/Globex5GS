# Globex5GS repository instructions

Read this file before starting work. Consult any more specific repository instructions and the [Globex5GS project documentation](docs/globex5gs/PROJECT.md). Globex5GS is Globex Industries' independent fork of Open5GS for private enterprise LTE and 5G SA. The first feature objective is standards-compliant Ethernet PDU sessions with preservation of IPv4, IPv6, and IPv4v6 behavior. Phase 0 covers the upstream baseline. Phase 0.5 covers administrator-facing branding, network defaults and installation. Phase 1 requires a separate design assignment.

## Source control

- `origin` is `https://github.com/GLOBEXIndustries/Globex5GS.git`. Use it for authorized publication. `upstream` is `https://github.com/open5gs/open5gs.git` and serves only as a fetch source. Keep the upstream push URL disabled locally and `remote.pushDefault` set to `origin`.
- Keep `main` stable. Use `develop` for integration, `feature/ethernet-pdu` and other `feature/*` branches for feature work, `fix/*` for fixes, and `release/*` for release preparation. Inspect existing branches and worktree changes before switching or creating branches.
- Fetch upstream for comparison. Review and coordinate upstream integration before any merge or rebase. Preserve shared history and user changes. Never force-push or push to upstream. Obtain explicit authorization before committing or pushing Phase 0 or 0.5. Use scoped, descriptive commits and run `git diff --check`.

## Builds and changes

- Use the Linux environment described in [DEVELOPMENT.md](docs/globex5gs/DEVELOPMENT.md). Build on the native Linux filesystem with Meson and Ninja, separate debug, release and sanitizer directories, and project-private prefixes. Cross-check changes against [BASELINE.md](docs/globex5gs/BASELINE.md).
- Use `Globex5GS`, `globex5gs`, and `GLOBEX5GS` for product-facing names. Keep inherited copyrights, dependency and protocol identifiers, and historical Open5GS attribution. Preserve package and runtime path separation from Open5GS.
- The default UE IPv4 pool is `10.30.100.0/22` with gateway `10.30.100.1/22` on `glbxtun` and ordered UE DNS `10.20.100.6`, `10.20.100.7`. Preserve the default IPv6 pool and administrator overrides. Supported native installs enable both forwarding keys through `sysctl.d`. NAT remains administrator-managed. Use `-Dinstall_host_configuration=false` or `DESTDIR` for development install validation. [Installation and migration](docs/globex5gs/INSTALLATION.md)
- Follow nearby Open5GS C style, the repository's `.editorconfig`, and its Meson compiler settings. Use four spaces for C and headers, LF endings, and a final newline. Reuse existing `ogs_*` types and helpers, and preserve resource ownership and cleanup conventions. Keep protocol or generated-code changes tied to the relevant specification, generator and input revision. Preserve license and attribution headers.
- Run relevant native unit and isolated integration tests. For work that touches session or forwarding behavior, exercise EPC attachment, 5G registration, and IPv4, IPv6 and IPv4v6 regression cases. Add focused regression coverage when behavior changes. Record commands, build flavor, source hash, results and known baseline failures. Keep source changes small and compatible with upstream conventions where practical.

## Isolation and documentation

- Use synthetic subscribers in a disposable local MongoDB instance and run core functions in a private network namespace or dedicated VM. Keep experimental core, PLMN, data network, certificates and provisioning separate from operational infrastructure. Require explicit authorization before deployment, connection to any operational RAN or primary core, production LAN bridging, persistent network modifications, or destructive operations.
- Treat the repository as public. Keep credentials, real subscriber identifiers and authentication material, private configs, database files, production traces and packet captures outside the worktree. The ignored `/.globex5gs-local/` path is available for local scratch files. Inspect intended additions and staged diffs for disclosure. Never force-add private files or bypass secret controls.
- Keep Globex5GS decisions, environment changes, test evidence and user-visible changes under `docs/globex5gs/`. Preserve inherited documentation and copyright when maintaining the fork. Review [PROJECT.md](docs/globex5gs/PROJECT.md) for licensing, [ARCHITECTURE.md](docs/globex5gs/ARCHITECTURE.md) for the source map, and [TESTING.md](docs/globex5gs/TESTING.md) for the isolated lab.
