# LeoRadar testing strategy

## Local quality gate

CI keeps the six-platform Qt 6.8.3 matrix, adds a dedicated Linux x64 build + CTest job on Qt 6.4.3, and runs the Linux test suite under AddressSanitizer + UndefinedBehaviorSanitizer.

Configure and build with tests enabled:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

For a clean verification, use a fresh build directory rather than relying on stale generated files:

```bash
rm -rf build-quality
cmake -S . -B build-quality -DCMAKE_BUILD_TYPE=Debug -DBUILD_TESTING=ON
cmake --build build-quality --parallel
ctest --test-dir build-quality --output-on-failure
```

## Current automated coverage

### Live monitoring Workspace tests

- `live-monitoring-controller-tests` verifies session start/stop transitions, frozen request/configuration, interval scheduling, successful-cycle counting, cancellation and incomplete-cycle handling.
- `ui-workspace-page-tests` verifies session controls and status, view switching without session reset, shared inventory/selection behavior, inspector content, filtering and incremental table-model updates without a full model reset.
- `ui-live-topology-view-tests` verifies unknown-gateway behavior, valid-scope filtering, selected-interface route matching, stable selection across updates, node selection and unverified-device filtering.
- Cross-platform CI exercises the route-discovery implementation on Linux, Windows and macOS. Native route discovery is read-only; a missing route yields a neutral scope anchor rather than a guessed router.


- `ui-design-token-tests` verifies that the embedded dark stylesheet loads and all centralized color, typography and pixel placeholders resolve.
- `ui-device-filter-tests` verifies numeric IPv4 sorting, status filtering and case-insensitive search across device columns.

`scanner-unit-tests` covers:

- IPv4 CIDR parsing and network normalization.
- Interface discovery address/prefix eligibility, rejection of loopback/link-local/multicast/broadcast/unspecified/IPv6 addresses, and stable supported-interface identities.
- Smallest and largest supported subnets (/30 and /20).
- Malformed CIDR syntax, unsupported prefixes and IPv6 rejection.
- Unspecified, loopback, multicast and broadcast target rejection.
- Preservation of the previous request when parsing fails.
- Scan request prefix and timeout boundaries.
- Rejection of invalid requests before any network probe, with a structured error report.
- Cancellation before work is scheduled, explicitly marked in the scan report; a probe-originated `Cancelled` outcome also stops peer workers and marks the final report cancelled even when the external cancellation token is false.
- Injected probe tests exercise the parallel scan coordinator without network access or a system `ping` dependency.
- Injected probe tests verify all host addresses in a subnet are scheduled, result callbacks are invoked concurrently, results are sorted deterministically, probe failures become report errors, and cancellation interrupts active probes.
- Progress tests verify total/completed target accounting and strictly increasing, final-complete progress notifications under concurrent workers.
- Device details widget tests verify observed fields, ICMP/ARP/reverse-DNS method labels, latency formatting, unknown reachability, copy-button state, tab structure and MAC-based historical observations; unavailable ports/services tabs are not shown.
- ICMP adapter tests cover IPv4/unicast/timeout validation, cancellation before work starts, Linux process startup/timeout/cancellation and abnormal exit behavior. Windows uses the native IP Helper ICMP API, distinguishes an actual timeout/ICMP non-success response from API/system failures, and does not require `ping.exe`; a Windows CI smoke test exercises the native path.
- Selected-interface ICMP binding resolves the selected interface index to its interface name and an IPv4 source address inside the requested CIDR before any probe starts. Linux passes the interface to iputils with `-I`, macOS uses `-b` (`boundif`), and Windows supplies the selected source address to `IcmpSendEcho2Ex`. A deterministic overlapping-CIDR regression test models two adapters on the same subnet and verifies that the explicitly selected, non-default adapter wins; unavailable interfaces and missing matching source addresses fail closed without fallback. CI validates argument/source selection and provider integration, but cannot prove physical packet egress on real multi-NIC hardware. A packet capture on a host with overlapping routes remains a manual acceptance check.
- Active ARP scope tests cover invalid IPv4 targets, out-of-subnet/network/broadcast addresses, timeout bounds, missing interface selection and cancellation before socket creation. They do not send packets or require raw-socket privileges.
- Device registry tests cover same-IP observation merging, preservation of previously collected fields, monotonic reachability, invalid discovery-method rejection, atomic rejection of malformed observations, MAC/latency validation and numeric IPv4 snapshot ordering.
- The post-scan neighbor-table reader uses Linux rtnetlink, Windows GetIpNetTable2/MIB_IPNET_ROW2, and the macOS IPv4 link-layer route table. A cross-platform smoke test queries the current OS cache using a documentation-only test subnet and validates any returned observations. Interface discovery is also exercised against the runner's live interface list without requiring a specific adapter to exist. Results are constrained to the requested IPv4 subnet and selected interface. For a manually entered CIDR (interface index 0), each cached address is matched against the OS-selected egress interface using a connected UDP socket without sending a datagram; unresolved routes are skipped rather than risking a MAC address from the wrong interface. Cached mappings do not automatically imply a device is reachable. Each cache observation stores its read timestamp and OS neighbor state separately from the device's positive last-observed time and identity-evidence timestamps; reading an old cache entry must not make its MAC/vendor metadata appear newly learned. Linux treats only `NUD_REACHABLE` as positive evidence; `STALE`, `DELAY`, `PROBE`, `FAILED`, `INCOMPLETE`, `PERMANENT` and `NOARP` are cache metadata only. Windows uses `MIB_IPNET_ROW2.State` and treats only `NlnsReachable` as positive; stale, delay, probe, incomplete, unreachable and permanent rows are not liveness proof. The current macOS route-table provider cannot reliably distinguish a live neighbor state, so its entries are marked unknown and do not refresh last-seen. Cache-only observations may enrich a known device, but a complete round still marks it missed unless a positive observation was received; cache-only MACs cannot trigger IP-move reconciliation. References: [Linux rtnetlink neighbor states](https://man7.org/linux/man-pages/man7/rtnetlink.7.html) and [Windows MIB_IPNET_ROW2](https://learn.microsoft.com/en-us/windows/win32/api/netioapi/ns-netioapi-mib_ipnet_row2).
- Missing `ping` detection is tested with an isolated empty executable search path on platforms that use the ping process. Windows uses the native ICMP API and no longer depends on `ping.exe`; Windows and macOS network behavior still requires manual platform validation.

`app-starts` verifies that the executable can initialize its Qt application and respond to `--version` without opening a visible window.

## Runtime requirements

- Qt 6.4 or newer (Widgets, Network, Concurrent; Test for tests).
- C++20 compiler and CMake 3.21 or newer.
- The system `ping` utility on Linux (iputils) and macOS. Windows uses the native IP Helper ICMP API.

The scanner returns a structured report containing discovered hosts, an error (when execution fails) and an explicit cancellation state. A no-response result is not conflated with an invalid request or missing runtime dependency.

`NetworkScanner::scan` remains synchronous and must only be called from a background thread. `ScanController` owns that worker lifecycle, cancellation, queued result/progress delivery and the post-scan neighbor-table read. The neighbor-table reader reads existing operating-system cache entries and does not transmit raw ARP packets or require elevated privileges. A cached MAC address is evidence of a link-layer mapping, not proof that a device is currently online. Its cancellation predicate, optional injected probe and result callback may be invoked concurrently. Callbacks must be thread-safe; UI updates must be queued to the GUI thread. Injected probes are intended for deterministic unit tests and future discovery backends; production calls without an injected probe use the native Windows IP Helper ICMP API on Windows, and the platform ping executable on Linux/macOS. Discovered results are sorted by numeric IPv4 address before the final report is returned.

## Still required before calling the scanner production-ready

- Native ping behavior and process lifecycle must be manually validated on Windows and macOS in addition to the Linux fake-process tests.
- Integration tests with a controlled local target rather than depending on public networks.
- Tests for simultaneous result callbacks and duplicate result aggregation.
- ScanController lifecycle tests cover cancellation during active work, destruction while a scan is active (cancel + wait), concurrent-start rejection and starting a new scan after completion. A full MainWindow close-during-scan UI test remains a release integration check.
- Manual validation on Linux, Windows and macOS, including systems where ICMP is filtered or ping is unavailable.
- Manual validation of neighbor-table behavior on real Linux, Windows and macOS networks, including ICMP-filtered hosts and multiple interfaces; CI performs a safe read-only cache smoke test but does not prove discovery quality on every network.
- Sanitizer runs (AddressSanitizer and UndefinedBehaviorSanitizer) on supported Linux toolchains.

Do not interpret an empty ICMP result as proof that every target is offline. It means no target replied to this discovery method within the configured limits.


### Navigation rail UI tests

`leoradar-navigation-tests` verifies that the sidebar exposes the six expected sections, starts on Overview, emits page-selection changes, and ignores invalid page indexes. It runs with `QT_QPA_PLATFORM=offscreen`.


### Reusable UI component tests

`leoradar-ui-component-tests` verifies metric-card value-label access and the semantic labels/content of placeholder pages. It runs with `QT_QPA_PLATFORM=offscreen`.


### Shell component UI tests

`leoradar-network-toolbar-tests` checks the network selector and scan-control defaults. `leoradar-status-footer-tests` checks the ready state, accessible status label, hidden initial progress and mutable progress state. Both run with `QT_QPA_PLATFORM=offscreen`.


### Overview page UI tests

`leoradar-overview-page-tests` verifies the initial metric/target state, dashboard data updates, open-port reset behavior and the quick-scan request signal. It runs with `QT_QPA_PLATFORM=offscreen`.


### Scanner page UI tests

`leoradar-scanner-page-tests` verifies that CIDR and timeout controls use the scanner's supported bounds and that adapter-reset/scan actions emit explicit signals. It runs with `QT_QPA_PLATFORM=offscreen`.


### Devices page UI tests

`ui-devices-page-tests` verifies the initial empty state, search/status filtering, numeric IPv4 ordering, device upsert presentation, selection signaling, details updates and clear behavior. It runs with `QT_QPA_PLATFORM=offscreen`.


### Application scan controller tests

`scan-controller-unit-tests` uses injected scan and environment functions to verify request/environment rejection, environment-check exception conversion (including unknown exceptions and missing error details), result and progress forwarding, completion reporting, concurrent-start rejection, worker-exception conversion and cancellation without depending on a live network or the system `ping` executable.

### Application discovery service tests

`discovery-service-unit-tests` uses a deterministic injected resolver to verify bounded concurrency (eight active requests), a 4096-request queue ceiling, queue draining, duplicate suppression, generation changes, active lookup abortion (including service shutdown), stale callback rejection, successful hostname filtering and invalid input handling. It does not query public DNS servers.

### Application device inventory tests

`device-inventory-service-tests` verifies application-level observation merging, signal publication, preservation of partial data, rejection without mutation, value-based lookup/snapshots, inventory reset behavior, and delayed reverse-DNS enrichment that updates hostname provenance/time without changing reachability, latency, or last-observed time.

### DNS enrichment and history snapshots

- Reverse-DNS requests are asynchronous, generation-scoped, deduplicated, and bounded to eight active lookups plus 4,096 queued lookups. A new scan generation aborts older requests; callbacks from an older generation cannot update the current inventory.
- History is persisted as an immutable snapshot at scan completion. The snapshot records the exact number of queued and active reverse lookups at that boundary when DNS enrichment is enabled. Later DNS callbacks may enrich the current live inventory, but never mutate an already-saved history entry.
- History detail explicitly distinguishes DNS disabled, legacy records with unknown enrichment status, pending lookups at save time, and no pending lookups at save time. A pending count is a snapshot of outstanding work, not a promise that every reverse lookup will return a hostname.
- `discovery-service-tests` covers concurrency/queue bounds, deduplication, lookup failures, generation draining, cancellation, destruction safety, and late callbacks. `scan-history-unit-tests` uses a delayed resolver to verify that saved pending counts and device data remain unchanged after a DNS result arrives or its generation is cancelled.
- Automated tests use a deterministic resolver and do not depend on external DNS, local network response times, or OS resolver configuration. Actual reverse-DNS availability and response quality remain environment-dependent.

### Discovery provider coverage and absence decisions

- Every completed scan records independent status for ICMP, active ARP, the OS neighbor cache, mDNS and SSDP. Status distinguishes not requested, completed, degraded, failed, not run and cancelled; it also stores observation count, completion time, last observation time and any provider error.
- Each device retains the last observation timestamp for every provider that has contributed evidence. A new live round may mark a prior device missed or retire its old IP only when every provider that previously observed that device completed successfully in the current round. A failed, skipped, disabled or cancelled relevant provider preserves the device's prior state instead of asserting absence.
- ICMP completion remains independently governed by completed/total target counts and the main scan error. A local-service failure does not block absence decisions for an ICMP-only device, but it does protect a device whose only prior evidence was mDNS or SSDP. ARP and neighbor-cache evidence are tracked separately.
- The live status and saved history expose degraded provider states. History stores provider status and per-device last-observed timestamps; history comparisons deliberately ignore timestamp-only changes.
- live-scan-cycle-tests inject failed SSDP and ARP coverage and verify that only devices dependent on the failed provider are retained. local-service-discovery-tests verifies protocol-specific provider identity and explicit setup failure; scan-controller-unit-tests verifies that socket setup failures reach the final report.
- CI tests provider state transitions with deterministic failures. Multicast UDP is best-effort: a successful local send and completed receive window prove only that the provider ran, not that every device received the query or was required to answer. Firewalls, IGMP snooping, Wi-Fi client isolation, VLAN boundaries, multicast filtering and device-specific response policies can still hide devices. No response is not proof that a device is offline.

### Live identity continuity

- Each hostname, MAC address and vendor value carries its own UTC observation timestamp and discovery-method provenance. These identity timestamps are independent from the per-round `lastObservedUtc`, reachability and latency fields.
- A new live round retains the prior identity when the current round has no contradictory MAC evidence, or when the newly observed MAC matches. A newly observed/different MAC prevents the previous IP's hostname/vendor from being inherited; if the conflict is discovered later in the same round, previously inherited metadata is cleared.
- Reverse-DNS results may enrich the retained inventory during the live-monitoring wait interval. They do not create a device, mark it reachable, or refresh its last-observed time. The next round advances the discovery generation and rejects/aborts callbacks from older work.
- `live-scan-cycle-tests` covers metadata provenance/age retention, changed-MAC identity rejection, late conflict discovery, DNS enrichment without stale liveness, fresh-MAC IP-move retirement, simultaneous current addresses, IP reuse by another MAC, rejection of moves inferred only from inherited MAC data, stale/unknown neighbor-cache entries that cannot refresh last-seen or suppress missed status, conflicting stale MAC rejection, and positive `Reachable` neighbor-state handling. `device-inventory-service-tests` covers delayed DNS updates after a round has completed and inventory-removal notifications. `ui-devices-page-tests` and `ui-network-map-tests` verify that retired addresses disappear from both live views. MAC compatibility is a conservative identity heuristic; IP-to-MAC evidence can still be stale in the operating-system neighbor cache, which is addressed separately by the neighbor-cache freshness issue.

### Live IP move reconciliation

- After a complete, successful round, an old IP is retired from the current inventory only when its validated unicast MAC is observed at another IP and the old address itself was not observed in that round.
- If the same MAC is observed at multiple current IPs, every currently observed address is retained. This avoids collapsing simultaneous multi-address observations into one device.
- If an old IP is observed again with a different MAC, that address is treated as current IP reuse; the new identity replaces the old one, while the previous round remains available in scan history.
- Cancelled, failed or incomplete rounds never retire addresses. A missing response alone is not enough to infer a move.
- Retired addresses are removed incrementally from the live inventory, device list and network map. Previously persisted history entries are not rewritten; when history recording is enabled, the old IP remains in its earlier round.
- MAC matching accepts validated unicast addresses, including locally administered addresses, but MACs are not cryptographic or globally reliable device identifiers. Spoofing, virtualization, privacy randomization and stale neighbor-cache entries can produce false matches or prevent a match. Automated tests validate reconciliation logic; real network behavior depends on fresh neighbor evidence and must be checked on representative networks.

## Network Map tests

- `network-map-unit-tests`: deterministic IPv4 sorting, address grouping, deduplication, scope exclusion, typed status and search filters.
- `ui-network-map-tests`: real Qt scene updates, selection restoration, retained zoom, device navigation signals, filtering, inventory reset, and deferred rendering while hidden.
- Manual acceptance: scan an authorized local network; open the map during discovery, inspect devices, change theme/language, use mouse-wheel zoom and drag, filter by address group, open a device row, and save a PNG of the visible viewport. Verify that no physical links or gateway are inferred from address grouping.

## Scan history

`scan-history-unit-tests` covers persistence round trips, cancellation metadata, deletion, retention, corruption handling and IP-keyed comparison. Manual acceptance: scan an authorized subnet, restart LeoRadar, inspect the saved record, compare two scans of the same scope, change language, export JSON and confirm deletion. Verify a malformed history file is not overwritten and a failed write is reported.

## Release-specific coverage

The candidate adds OUI parser tests, bounded mDNS/SSDP packet parser tests, device history matching across DHCP changes and package smoke checks. Native DEB/RPM workflows build against distribution Qt and install the resulting packages. Physical map and topology require manual acceptance on actual hardware; the automated fixtures do not establish real positioning accuracy. See `docs/release-checklist.md` for publication gates.

## Custom-CIDR live-monitoring route pinning

- `NetworkInterfaceDiscovery::routeIcmpBinding` captures the OS-selected egress interface index, interface name and local IPv4 source address through a UDP route lookup; it does not send a datagram.
- Custom-CIDR live sessions retain that route snapshot and bind every ICMP round to the captured interface/source address. Before each later round, the application resolves the route again; an interface or source-address change stops the session and requires the user to review the target and start a new session.
- `test_scanner` covers route identity changes and fail-closed behavior when the pinned interface is no longer available. CI exercises the Linux, Windows and macOS build/test matrix.
- The route lookup is a snapshot, not a guarantee that a remote network will accept traffic. A route can change during an active round; ICMP remains bound to the captured egress interface/source address and may fail rather than silently selecting another interface. Automated tests do not prove physical packet egress on every vendor driver or VPN implementation; that requires packet capture on representative hardware.
