# LeoRadar architecture

## Current source boundaries

The source tree is organized by responsibility:

- `src/app/`: application entry point and process setup.
- `src/ui/`: Qt Widgets presentation, centralized theme tokens and `ThemeManager` (application-wide QSS application, saved theme ID and fallback), reusable shell components, the data-driven Overview/Scanner/Devices/Network Map/History/Workspace pages, live topology and device-list widgets, reusable widgets, numeric device filtering/sorting, and the tabbed device details widget.
- `src/application/`: `ScanController` owns scan execution lifecycle, cancellation, worker scheduling, progress/result delivery and post-scan neighbor-cache enrichment. `DiscoveryService` owns bounded asynchronous reverse-DNS scheduling, request deduplication and generation-scoped cancellation. `DeviceInventoryService` owns device-inventory use cases and the `DeviceRegistry`, validates/merges observations, and publishes inventory changes. `LiveMonitoringController` owns the live-session state machine, frozen scan request, interval scheduling and session metrics. These services keep application orchestration out of widgets.
- `src/core/`: scan request/report types, bounded ICMP coordination, the shared device model/registry, and evidence-typed network-topology rules.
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
- The shell and page components are independently testable. `MainWindow` composes the page stack, validates user input and forwards observations to `DeviceInventoryService`; it no longer owns the registry, worker scheduling, scan cancellation or neighbor-cache collection. `DevicesPage` receives inventory updates through service signals.

## Current scan flow

1. `NetworkInterfaceDiscovery` enumerates active, non-loopback IPv4 interfaces and filters to the scanner's supported `/20`–`/30` prefixes. The UI retains the selected interface by stable index/address identity and creates a `ScanRequest`.
2. `MainWindow` submits the request to `application/ScanController`, which validates it and the runtime environment before starting work.
3. `ScanController` owns the worker lifecycle and cancellation token. `NetworkScanner` schedules bounded concurrent ICMP probes; the ICMP adapter owns process startup, timeout, exit-code classification and termination.
4. Scan results and progress are marshalled onto the controller's GUI-thread affinity and emitted as application signals. `MainWindow` forwards observations to `DeviceInventoryService`, which merges them into `DeviceRegistry` and emits an updated device; the UI updates from that signal.
5. After a successful, non-cancelled ICMP pass, `ScanController` invokes the read-only platform neighbor-table adapter and includes those observations in the final report.
6. `MainWindow` submits discovered IPv4 addresses to the application `DiscoveryService`. The service queues unique reverse-DNS requests, runs at most eight lookups concurrently with a 4096-entry pending-queue ceiling and emits successful hostnames; `MainWindow` forwards those hostname observations to `DeviceInventoryService`.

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
- `NetworkScanner` callbacks may originate on worker threads; `ScanController` marshals result and progress notifications to its GUI-thread affinity before emitting application signals.
- `MainWindow`, `DiscoveryService` and `DeviceInventoryService` are owned by the GUI thread. Inventory mutations and their signals update the visible model on that thread; discovery workers never mutate widgets or models.
- Cancellation is propagated through the controller's atomic token to active probes. A cancelled scan skips the post-scan neighbor-table read.
- `ScanController` cancels and waits for its worker during destruction, so closing the main window cannot leave a worker using a destroyed controller.

## Deliberate limitations and next boundaries

- The application entry point applies the saved theme through `ThemeManager` before constructing the main window. Dark Gold is currently the only supported theme; unknown saved IDs fall back to it. Theme selection UI is intentionally deferred until a second complete theme exists. Theme loading and preference behavior have UI tests, but those tests must still pass in a real build/CI run.

- The neighbor-table integration is cache enrichment and remains separate from active ARP. Linux active ARP sends only to a validated host inside the selected interface's scan subnet, requires CAP_NET_RAW (or equivalent privileges), validates the reply against the selected interface and local MAC, and never treats a timeout as proof that a host is offline. Windows and macOS active ARP backends are not implemented yet.
- `ScanController` now owns worker scheduling, cancellation and post-scan neighbor-cache enrichment. The ICMP probe scheduler remains in `NetworkScanner`; extracting discovery behind a stable port and introducing explicit scan profiles are future refactors.
- `DeviceInventoryService` owns the `DeviceRegistry` and exposes value-based lookup/snapshot operations, validated observation merging, reset and inventory-change signals. `MainWindow` no longer reaches into registry storage. Keep the core registry as the domain data structure; do not move it into UI or introduce database concerns here.
- Reverse DNS uses Qt's asynchronous `QHostInfo::lookupHost()` API. A new scan generation aborts active lookup IDs with `QHostInfo::abortHostLookup()`, clears queued work and rejects late callbacks. Resolver concurrency is capped at eight and the pending queue at 4096 unique addresses; active requests are aborted on generation changes and service destruction. Failed and unchanged hostnames remain silent as before.
- Vendor lookup, TCP/UDP scanning, persistence, exports and network-map presentation are not part of the current implementation.
- Further decomposition should follow real feature boundaries; empty placeholder directories and speculative abstractions are intentionally avoided.

## Logical network map

- `core/NetworkMapModel` validates the scan scope, partitions IPv4 observations deterministically, deduplicates by address, and applies typed status and text filters. It performs no network I/O.
- `NetworkMapPage` receives device upserts and resets from the same inventory service as DevicesPage. MainWindow freezes the successfully submitted CIDR and locally assigned addresses for that scan. Changing the target controls does not relabel previous results.
- The Qt Graphics View canvas uses native lightweight graphics items, theme tokens, and a coalescing timer. Hidden pages defer rendering; updates preserve zoom and viewport center unless a new scope/filter or explicit selection requires repositioning. Address groups are visual partitions, not physical topology.
- The map links to the actual device row by IP; explicit navigation reveals the row if a table filter would hide it. Table selection is forwarded to the map. PNG export captures the visible viewport only, bounding memory use by viewport dimensions.

## Live monitoring Workspace

`WorkspacePage` is the single live-monitoring destination. It owns the session controls and presentation selection, but it does not probe the network or own device inventory. `LiveMonitoringController` freezes the session's `ScanRequest`, schedules non-overlapping cycles, tracks waiting/countdown state and records only fully completed cycles. `MainWindow` connects it to the existing `ScanController`, `LiveScanCycle`, `DeviceInventoryService` and history writer.

Both live views consume the same `DeviceInventoryService` snapshot:

- `LiveTopologyView` renders a stable hub-and-spoke monitoring projection. A router/gateway is shown only when a usable default route matches the selected interface and scope; otherwise the center is explicitly a neutral scope anchor. Multiple routes are not collapsed into a fabricated single router. Spokes are logical monitoring associations, not physical-link evidence.
- `LiveDeviceListView` is a presentation adapter over that same snapshot. Its table model applies incremental insert/remove/move/data updates and preserves the selected IP across ordinary refreshes.
- Workspace synchronizes selection between the views and the Devices page. Switching views does not restart the session or reset the inventory, counters or viewport state.
- Default IPv4 route discovery reads the local operating-system route table on Linux, Windows and macOS. This is read-only and does not send probes.

A failed or incomplete cycle does not count as a successful completed cycle. A single missed response does not establish that a device is offline; unknown and last-observed states remain distinct. Animation is optional, bounded and decorative, and the topology's text/details explain the evidence semantics.

## Scan history

`core/ScanHistory` owns schema-versioned local JSON persistence, validation, a 50-entry retention limit and IP-keyed comparison. It atomically writes through QSaveFile and retains the previous file on failed writes. MainWindow captures scan parameters after successful submission and snapshots the inventory in the scan-finished handler. This deliberately excludes later asynchronous DNS callbacks. HistoryPage renders independent snapshots; it does not replace or modify live inventory or map state. No cloud transfer occurs.

## Network performance layers

`NetworkPerformanceModel` classifies measured latency and observed reachability independently of the UI. Historical detection counts are cached per exact scan network, prefix and interface index when scope or history changes; the map page renders readings for the current filtered inventory. Only complete non-cancelled error-free saved scans enter the denominator, with a minimum of two samples. Missing data stays unknown. Traffic, throughput, packet loss, radio signal and physical link quality are not inferred from ICMP discovery; their layer options communicate the missing measurement source. Logical address membership edges retain their original semantics.

## Network Time Machine

The replay model orders saved scan attempts by UTC timestamp and compares complete attempts with the nearest preceding complete scan of the same scope and adapter. Unique MAC matches are reserved before IP fallbacks to avoid false DHCP changes when addresses are reused. Replay filters and change records are derived, never persisted separately. The map maintains distinct live and replay inventories; historical selection cannot navigate to current device details. The timeline uses stable history IDs during updates and historical heatmap calculations only include scans up to the selected timestamp. Playback advances snapshots locally and stops at the newest saved record; it does not schedule network activity.

## Intelligent device and security map

`NetworkSecurityModel` classifies current device records from hostname and manufacturer hints, normalizes usable unicast MAC identities, and derives review signals against an explicitly chosen baseline. Classification uncertainty is separate from security status. The map renders scalable local vector thumbnails across all modes and an independent security presentation mode in the existing selector. Trust marks use local QSettings and are keyed by MAC; historical assessments exclude present-day marks. No threat scoring, network enforcement, new service probing or verified IP-conflict detection is implied.

## Physical Location Map

`PhysicalMap` is a Qt Core model for UUID-addressed floors, normalized manual coordinates and optional room labels. MAC-keyed annotations survive DHCP changes and are independent of scan history. It validates versioned JSON, capacity limits and coordinates; floor removal also removes its annotations. The map page owns local atomic metadata persistence and imported raster plan copies. Graphics items support manual drag placement; rebuilding is deferred while an item owns the mouse grab. The physical view reuses the existing classified device thumbnails and search/status filters. Historical snapshots do not show or edit present-day physical coordinates. No location telemetry is inferred from LAN scans.

### Automatic physical location

`PhysicalLocation` validates a local versioned ranging feed, computes a linear least-squares 2D multilateration estimate from fresh calibrated distance or RSSI-derived ranges, and rejects degenerate geometry, stale timestamps and large range residuals. Its normalized estimates are volatile, subordinate to explicit manual annotations, and excluded from replay. A bounded asynchronous Linux `iw station dump` collector obtains actual local peer RSSI; the strongest observed value per MAC is shown as a signal, not a location. No remote controller credentials or arbitrary network endpoints are assumed. External adapters must supply real calibrated telemetry to enable automatic coordinates.

### Router telemetry and partial range evidence

The optional router SSH source uses an explicitly configured target, a fixed read-only AP station command, strict host key checking and bounded asynchronous processes. The multi-anchor Python collector publishes simultaneous station observations into the existing local feed with optional per-MAC calibration. Uncalibrated observations are retained separately from coordinates. For a selected unresolved device, the view draws clipped distance contours from valid calibrated ranges. Nonlinear damped least-squares refinement improves the initial coordinate fit; it cannot compensate for absent or inaccurate telemetry.

### Association discovery and diagnostics

The read-only router collector supports explicitly authorized SSH targets with hostapd/ubus, iw, and iwinfo RPC AP association sources. Parsed records retain the observed AP interface and optional RSSI. Local iw link results associate only local interface IPv4 addresses with the observed BSSID. The measurement status dialog distinguishes missing files, invalid or insufficient ranging data, Wi-Fi query results, authentication/host-key/connect errors, and match coverage. Association evidence is not treated as an exact position.

## Intelligent Network Topology

`NetworkTopology` builds an evidence-typed graph over scoped IPv4 observations. Linux kernel default routes, local Wi-Fi BSSID association, authorized router AP association and readable local lldpcli neighbor records supply distinct relationships. Optional timestamped local controller snapshots supply LLDP/CDP/FDB and VLAN metadata, resolved only against unique observed MACs. Unresolved devices retain dashed subnet membership; stale imported evidence is separately styled. The topology scene is adaptive and reuses thumbnail nodes and inspector; large graphs isolate selected edges. Historical views suppress all current route, association and neighbor data. No topology measurements are invented from latency or names.

## Alpha discovery and packaging changes

The OUI database reads local IEEE MA-L text/CSV data without contacting an external service or guessing randomized MAC vendors. Opt-in active ARP runs only after unanswered ICMP on the selected local subnet, and a provider failure disables the additional probe rather than failing the main scan. Optional local service discovery sends bounded multicast mDNS and SSDP queries on that selected interface; only in-scope responder addresses are accepted, and no description URL is retrieved. The device inspector uses saved history observations rather than unimplemented tabs. Qt runtime deployment for Windows/macOS and system-Qt native Linux builds are separated from ordinary development builds.

## Live monitoring

MainWindow schedules the next scan with a single-shot timer after completion. The `LiveScanCycle` model separates current observations from retained inventory; only a complete scan may downgrade absent entries to unknown and remove stale latency. DNS cannot create or refresh liveness evidence. The per-round snapshot, not the retained inventory, is stored in history. Timers stop on shutdown, user stop, scan failure or selected adapter subnet change. No background service is installed.

## Desktop widget summaries

`DesktopStatus` writes a versioned, aggregate-only JSON snapshot via QSaveFile in the private Linux XDG runtime directory, with a QLockFile preventing competing publishers. Sharing is off by default; the app removes its owned snapshot on shutdown or opt-out. Readers reject stale and malformed data, unsafe file ownership/mode and symlinks. Plasma/GNOME/Xfce/Conky and the portable window consume the same helper, without a network listener or separate scanner. The UI reports sharing failures explicitly. Shell compatibility remains experimental.
