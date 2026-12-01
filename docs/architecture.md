# LeoRadar architecture

## Current source boundaries

The source tree is organized by responsibility:

- `src/app/`: application entry point and process setup.
- `src/ui/`: Qt Widgets presentation, centralized theme tokens and `ThemeManager` (application-wide QSS application, saved theme ID and fallback), the reusable `shell/NavigationRail`, `shell/NetworkToolbar` and `shell/StatusFooter` components, the data-driven `pages/OverviewPage`, `pages/ScannerPage` and `pages/DevicesPage`, reusable widgets, numeric device filtering/sorting, and the tabbed device details widget.
- `src/core/`: scan request/report types, bounded scan coordination, and the shared device model/registry.
- `src/discovery/`: discovery-method adapters. The ICMP adapter validates its executable, IPv4 unicast target and bounded timeout before running the platform ping executable through QProcess. The active ARP adapter currently sends one interface-scoped Linux Ethernet/ARP request per target; other platforms return an explicit unsupported result.
- `src/platform/`: operating-system-specific integrations. Interface discovery enumerates supported active IPv4 adapters; the neighbor-table reader obtains existing IPv4 link-layer mappings without sending raw ARP frames.
- `tests/unit/`: deterministic scanner, process and device-model tests.

## UI shell boundary

- `NavigationRail` owns the persistent sidebar brand, section list, accessibility labels and selected-page state. It emits a page index; it does not know about page widgets or scan behavior.
- `NetworkToolbar` owns the network-interface selector and global scan/stop/refresh controls; `MainWindow` connects those controls to application behavior.
- `StatusFooter` owns the progress bar and accessible scan-status label; `MainWindow` updates them from scan events.
- `MetricCard` owns its presentation and exposes its value label; the placeholder-page factory gives unfinished sections a consistent, explicit state.
- `OverviewPage` owns its dashboard layout and local presentation state. It exposes narrow methods for target summary and device metrics, and emits a scan request rather than invoking the scan engine.
- `ScannerPage` owns CIDR and timeout controls. It exposes those controls and emits explicit adapter-reset/scan requests; it does not perform scanning or discover interfaces itself.
- `DevicesPage` owns the device inventory UI, source/proxy models, search/status filters, empty states, column visibility, CSV export, and details presentation. It exposes device upsert/clear/count operations and a device-selection signal; it does not own the registry or scan lifecycle.
- The shell and page components are independently testable. `MainWindow` composes the page stack and coordinates scan lifecycle; the next boundary is an application-level scan controller and discovery service.

## Current scan flow

1. `NetworkInterfaceDiscovery` enumerates active, non-loopback IPv4 interfaces and filters to the scanner's supported `/20`–`/30` prefixes. The UI retains the selected interface by stable index/address identity and creates a validated `ScanRequest`.
2. The scan runs on a background worker. `NetworkScanner` schedules bounded concurrent ICMP probes and supports cancellation.
3. The ICMP adapter checks cancellation before process startup, then owns process startup, timeout, exit-code classification and termination.
4. Results are delivered to the UI through queued invocations; the UI merges observations into `DeviceRegistry`.
5. After a successful, non-cancelled ICMP pass, the platform neighbor-table reader collects matching MAC mappings and the UI merges those observations into the same device records.
6. Reverse-DNS lookups are asynchronous and do not block the scan worker.

## Data and correctness rules

- A device is keyed by its numeric IPv4 address within the current scan.
- Observations from multiple methods enrich one record; missing values never erase known values.
- Reachability is monotonic during a scan: a positive ICMP observation is not downgraded by a cache-only observation.
- A MAC mapping is not proof of current liveness. Only a positive reachability observation can mark a device reachable.
- An ICMP timeout or missing ARP cache entry is not sufficient evidence to label a host offline.
- Linux, Windows and macOS use native read-only neighbor-table APIs; the application does not require administrator/root privileges for this cache read.

## Threading and cancellation

- The GUI thread owns all widgets and the visible table model.
- Scan coordination and process probes run off the GUI thread.
- Result callbacks may be invoked concurrently; progress notifications are serialized but still run on a worker thread.
- UI mutations are queued to the GUI thread.
- Cancellation is propagated to active probes. A cancelled scan skips the post-scan neighbor-table read.
- The main window waits for the worker to finish during shutdown.

## Deliberate limitations and next boundaries

- The application entry point applies the saved theme through `ThemeManager` before constructing the main window. Dark Gold is currently the only supported theme; unknown saved IDs fall back to it. Theme selection UI is intentionally deferred until a second complete theme exists. Theme loading and preference behavior have UI tests, but those tests must still pass in a real build/CI run.

- The neighbor-table integration is cache enrichment and remains separate from active ARP. Linux active ARP sends only to a validated host inside the selected interface's scan subnet, requires CAP_NET_RAW (or equivalent privileges), validates the reply against the selected interface and local MAC, and never treats a timeout as proof that a host is offline. Windows and macOS active ARP backends are not implemented yet.
- The current scan coordinator still owns the ICMP pass; a dedicated application controller and explicit scan-profile model are future refactors.
- `MainWindow` still coordinates scan orchestration and owns the device registry. The target direction is `UI → Application → Core`; the next extraction is a tested application-level scan controller and discovery service. Avoid wholesale directory moves before those boundaries exist.
- Reverse DNS is currently initiated by the UI after an ICMP result; it should move behind a discovery service boundary with bounded concurrency and tests.
- Vendor lookup, TCP/UDP scanning, persistence, exports and network-map presentation are not part of the current implementation.
- Further decomposition should follow real feature boundaries; empty placeholder directories and speculative abstractions are intentionally avoided.
