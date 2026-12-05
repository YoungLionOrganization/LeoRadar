# Release checklist

Target: `v0.1.0`. This document distinguishes implementation from completed validation.

## Before public publication

- [x] Define an explicit publisher allowlist and require both dispatching actors to match.
- [x] Versioned release notes, version consistency and exact asset allowlist.
- [x] Windows/macOS Qt runtime deployment configuration and extracted-archive smoke test.
- [x] Linux system-runtime documentation, DEB/RPM package build/install jobs, local Arch recipe.
- [x] App icon, desktop entry, AppStream metadata, About panel, device-history tab.
- [x] Treat device detail labels as plain text and neutralize spreadsheet formula prefixes in CSV exports.
- [x] Local OUI lookup and optional scoped ARP, mDNS and SSDP discovery with parser tests.
- [ ] Successful CI push run on the final candidate SHA (six platforms, minimum Qt, sanitizers, Debian).
- [ ] Successful Build Release Artifacts workflow (automatic after successful push CI or manually dispatched) on the identical SHA, including native packages and archive smoke checks.
- [ ] Real-device acceptance: Linux/Windows/macOS start, authorized local scan, cancellation, language/theme switching, history, map filtering, close/reopen and export. Record failures and supported environments.
- [x] Configure verified Qt runtime corresponding-source archive and bundled license texts; inspect actual release output. No legal compliance certification is implied.
- [ ] Verify release environment approval settings and authorized publisher access.
- [ ] Successful Publish Release preflight and publication with exact commit, actor allowlist, assets and manifest verification.

## Later milestones (not advertised as complete)

- Full TCP/UDP port and detailed service inventory; IPv6 and SNMPv3; more complete OUI data including MA-M/MA-S.
- Real hardware ranging calibration, security review, topology controller adapters, historical topology measurements.
- AppImage, DMG, Windows installer, native store submissions, signed YoungLion APT/RPM/Pacman repositories, Flatpak/Snap/Alpine; these need their own build and credential verification.
- Performance profiles with /20 networks, accessibility and high-DPI manual checks, leak testing, SBOM, signed artifacts, macOS notarization.
- Stable release after acceptance criteria are satisfied.

The candidate artifact workflow runs automatically after a successful push CI on the current main SHA, or manually. Stale or pull-request results do not trigger a candidate. Manual publication remains available. A version-specific release-request.json introduced or changed in the exact candidate commit explicitly authorizes publication after successful CI and artifact build. The publisher allowlist, SHA, branch, duplicate, digest and release-environment gates remain enforced. Later unrelated commits are not authorized by that request.
