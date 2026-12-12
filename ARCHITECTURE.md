# LeoRadar — Architecture and engineering requirements

Audit baseline: `d6a41da39a4e3519a00d491760636d96f9273998` (main, 2026-12-13). [CI #893](https://github.com/YoungLionOrganization/LeoRadar/actions/runs/49031719952) succeeded at this revision; artifact run #56 was queued at audit. [v0.1.0](https://github.com/YoungLionOrganization/LeoRadar/releases/tag/v0.1.0) was published 2026-12-05 as an early preview. Version 2 is an owner development direction, not an authorized version bump or release.

## Shared preamble

This is the living architecture contract. Read only this preamble and the stable numbered requirement, its ancestors and prerequisites selected by [ROADMAP.md](ROADMAP.md). Existing source facts, reported issues, target contracts and actual verification are distinct. [AGENTS.md](AGENTS.md) governs changes. [plans/roadmap.md](plans/roadmap.md) remains the strategic delivery order; the root roadmap is the granular execution ledger.

### System boundary

- C++20 / Qt 6 Widgets, application controllers, domain models and platform/discovery adapters; optional OpenGL topology viewport. Arch/CachyOS primary hands-on target; Windows/macOS qualified separately.
- Scope and authorization are frozen before any network operation. Active providers may use only the authorized interface and local target; unsupported capability fails visibly.
- Observation → validated scoped inventory → immutable round/history → typed topology, heatmap, replay, security and physical-location projections. UI must not own independent network discovery or invent evidence.
- Optional router/controller collectors are explicitly configured read-only inputs. No guessed physical links, distances, traffic, vulnerability or offline claims from incomplete evidence.
- Desktop widgets read opt-in private aggregate snapshots; no new scanner, service or network listener. Local privacy, least privilege, GPLv3, accessibility, portability and resource efficiency are core requirements.

```mermaid
flowchart TD
  SCOPE[Authorized site / interface / scope] --> SCAN[ScanController / LiveMonitoringController]
  SCAN --> PROVIDERS[Bounded discovery providers]
  PROVIDERS --> E[Typed observations / coverage]
  E --> INV[DeviceInventoryService / Registry]
  E --> HIST[Immutable round history]
  INV --> VIEW[Live monitoring / devices]
  INV --> MAP[Typed map projections]
  HIST --> MAP
  TELE[Authorized router / ranging telemetry] --> MAP
  MAP --> LOCATION[Physical estimate / uncertainty]
  MAP --> GRAPH[Logical / observed topology]
  MAP --> HEAT[Heatmap / replay / security]
  INV --> SNAP[Opt-in private aggregate status]
  SNAP --> WIDGET[Desktop widgets]
```

### Delivery and evidence policy

- P0: scope, identity, data integrity, telemetry safety and release gates. P1: experience, performance and bounded advanced methods after prerequisites. P2: future design, not approved implementation by default.
- Order: 4/1/2/5 → 8/13/3/7/11/18 → 9/10/12/14–17 → 19/20; 22 applies throughout. Independent work may proceed; Version 2 and 6/21 expansion do not replace stability.
- All 46 open issues at this audit have a primary brief. Their source-review findings need reproduction on current code; issue status alone is not a test result.
- No unauthorized probing, scan expansion, active telemetry by default, new release/tag or release-request modification. Automatic candidate builds may run after CI; publication is separately exact-commit authorized.
- Preserve existing strategic/product/UX plans, current user choices and source compatibility. Keep historical evidence local and redact network identifiers in shared diagnostics.

Primary references: [product specification](plans/product-spec.md), [live monitoring design](plans/livemonitor.md), [strategic roadmap](plans/roadmap.md), [source architecture](docs/architecture.md), [design system](docs/design-system.md), [testing](docs/testing.md), [desktop widgets](docs/desktop-widgets.md), [release checklist](docs/release-checklist.md), [license](LICENSE).


## 1.0 Inventory identity and observation reconciliation

**Priority:** P0. **Ownership / inspection:** src/core/device.cpp; src/application/device_inventory_service.cpp; src/core/live_scan_cycle.cpp; tests/unit/test_device.cpp; tests/unit/test_device_inventory_service.cpp.

Separate observed address, stable identity, source/time, metadata and reachability. An IP or MAC alone is not a globally permanent device identifier.

### 1.1 Merge repeated observations into one scoped record

**Contract / acceptance:** Exercise repeated ICMP, ARP and DNS fixture events; one record, no erased valid metadata and deterministic snapshot.

### 1.2 Keep conflicting identifiers and histories separate

**Contract / acceptance:** Exercise IP reuse, randomized MAC, ambiguous identity and simultaneous observations; never silently merge unrelated devices.

### 1.3 Detect conflicting same-IP MAC evidence

**Contract / acceptance:** Retain conflicting source/time observations, mark ambiguous identity, avoid overwriting unrelated metadata; require corroboration before claiming address conflict.

**Issues:** [#16](https://github.com/YoungLionOrganization/LeoRadar/issues/16) — Detect conflicting MAC evidence for the same IPv4 address. Reproduce the reported condition on current source before implementation.

### 1.4 Retain identity metadata across live rounds

**Contract / acceptance:** Carry known MAC/name/vendor with provenance and staleness without carrying prior reachability as current; late enrichment must match scope/generation.

**Issues:** [#6](https://github.com/YoungLionOrganization/LeoRadar/issues/6) — Keep identity metadata across live rounds without reusing stale reachability. Reproduce the reported condition on current source before implementation.

### 1.5 Reconcile IP moves in retained inventory

**Contract / acceptance:** Only unique validated identity permits DHCP move reconciliation; preserve historical addresses, do not inflate counts or invent multi-address warnings.

**Issues:** [#7](https://github.com/YoungLionOrganization/LeoRadar/issues/7) — Reconcile device IP moves in the retained live inventory. Reproduce the reported condition on current source before implementation.

### 1.6 Validate MAC identity uniformly

**Contract / acceptance:** Use one canonical unicast MAC validator in registry/history/replay/trust; reject malformed/multicast identity and avoid guessing vendor for randomized addresses.

**Issues:** [#15](https://github.com/YoungLionOrganization/LeoRadar/issues/15) — Use validated MAC identity consistently in replay and history import. Reproduce the reported condition on current source before implementation.

### 1.7 Define typed evidence and confidence

**Contract / acceptance:** Model method, observed time, scope, freshness and confidence; distinguish fresh positive observations, cached mappings, absent/unknown and inference.

### 1.8 Preserve inventory ownership

**Contract / acceptance:** Registry remains domain model, DeviceInventoryService owns mutation and emits value snapshots; no view-side competing identity logic.

### 1.9 Document current inventory boundary

**Contract / acceptance:** docs/architecture.md and src/core/device.h identify IP-keyed registry and application service; this does not certify conflict handling.

**Baseline evidence only:** docs/architecture.md; src/core/device.h. No fresh execution is asserted.

## 2.0 Session lifecycle and continuous monitoring

**Priority:** P0. **Ownership / inspection:** src/application/live_monitoring_controller.cpp; src/application/scan_controller.cpp; src/core/live_scan_cycle.cpp; tests/unit/test_live_monitoring_controller.cpp; tests/unit/test_live_scan_cycle.cpp.

One authoritative monitoring session owns frozen scope, provider options, interval, generation and non-overlapping cycles. Views consume the same data without restarting it.

### 2.1 Replay a complete simulated interval

**Contract / acceptance:** Compare completed-cycle totals, waiting state, countdown, progress and inventory against deterministic fixture.

### 2.2 Stop and restart with pending callbacks

**Contract / acceptance:** Cancel owned work, invalidate old generations and ignore delayed callbacks; close while scanning without stale signals.

### 2.3 Do not refresh last-seen from stale cache

**Contract / acceptance:** Retain neighbor mapping with source/time; only fresh permitted evidence updates liveness timestamp; retained stale cache cannot keep a host reachable.

**Issues:** [#8](https://github.com/YoungLionOrganization/LeoRadar/issues/8) — Do not refresh last-seen time from stale neighbor-cache entries. Reproduce the reported condition on current source before implementation.

### 2.4 Require provider completeness for absence

**Contract / acceptance:** Track coverage/outcome per requested method; failed neighbor/ARP/service provider cannot cause false missed/absent state for hosts it alone observed.

**Issues:** [#10](https://github.com/YoungLionOrganization/LeoRadar/issues/10) — Prevent incomplete discovery-provider rounds from asserting device absence. Reproduce the reported condition on current source before implementation.

### 2.5 Freeze and revalidate monitoring scope

**Contract / acceptance:** For custom CIDR and selected interface, detect route/VPN/adapter changes before subsequent work; pause/stop safely and ask user to reconfirm.

**Issues:** [#5](https://github.com/YoungLionOrganization/LeoRadar/issues/5) — Prevent custom-target live monitoring from following a changed network route. Reproduce the reported condition on current source before implementation.

### 2.6 Separate scan and retained snapshots

**Contract / acceptance:** Per-round observations, retained metadata and missed status remain distinct; history records actual round, not cumulative inventory.

### 2.7 Define monitoring state transitions

**Contract / acceptance:** Idle/start/scanning/waiting/stopping/error, cancellation, partial round and retry; no overlap or silent background restart.

### 2.8 Qualify interval and resource controls

**Contract / acceptance:** Bound refresh interval, concurrency, timeout and retry; use completion-relative scheduling and show last successful measurement.

### 2.9 Retain view and selection state

**Contract / acceptance:** Switch topology/list/fullscreen without restarting monitoring, losing device selection or changing scope; hiding devices never deletes inventory.

## 3.0 Topology evidence and graph model

**Priority:** P0. **Ownership / inspection:** src/core/network_topology.cpp; src/core/network_topology.h; src/ui/pages/network_map_page.cpp; tests/unit/test_network_map.cpp.

Logical subnet association, verified route, Wi-Fi association, LLDP/CDP/FDB and stale evidence have distinct meanings. No visual edge asserts physical adjacency without adequate evidence.

### 3.1 Compare fixture inventory with expected map labels

**Contract / acceptance:** Verify typed edges, neutral scope anchor, route labels and evidence legend against canned inventory.

### 3.2 Remove observation and invalidate current edge

**Contract / acceptance:** Expiry/removal changes affected edge only; old relationships remain historical or explicitly stale, never current.

### 3.3 Preserve parallel links and port/VLAN identity

**Contract / acceptance:** Use typed edge identity including source, direction where meaningful, ports and VLAN; deterministic deduplication without losing distinct links.

**Issues:** [#30](https://github.com/YoungLionOrganization/LeoRadar/issues/30) — Preserve parallel topology links and their port/VLAN identities. Reproduce the reported condition on current source before implementation.

### 3.4 Parse structured multi-neighbor LLDP

**Contract / acceptance:** Accept validated structured records, multiple neighbors per interface and supported non-MAC chassis identifiers without guessing identity.

**Issues:** [#31](https://github.com/YoungLionOrganization/LeoRadar/issues/31) — Replace single-neighbor LLDP key-value parsing with structured discovery. Reproduce the reported condition on current source before implementation.

### 3.5 Qualify Windows/macOS route providers

**Contract / acceptance:** Reuse native route data where present, test actual gateway per selected interface in Intelligent Topology (not just LiveTopologyView); unavailable route yields neutral anchor.

**Issues:** [#32](https://github.com/YoungLionOrganization/LeoRadar/issues/32) — Add Windows and macOS default-route topology providers. Reproduce the reported condition on current source before implementation.

### 3.6 Separate AP association freshness from reachability

**Contract / acceptance:** Bind association to scoped MAC, timestamp and AP interface; stale/missed address cannot assert live connection.

**Issues:** [#29](https://github.com/YoungLionOrganization/LeoRadar/issues/29) — Separate AP association freshness from current scan reachability. Reproduce the reported condition on current source before implementation.

### 3.7 Validate imported controller topology

**Contract / acceptance:** Validate schema, timestamps, identities and port/VLAN fields for authorized local LLDP/CDP/FDB data; missing/ambiguous endpoints remain unresolved.

### 3.8 Support logical topology fallback

**Contract / acceptance:** Use dashed scope membership when no trustworthy link exists; distinguish router role from verified default route and support multiple routes.

### 3.9 Keep historical topology independent

**Contract / acceptance:** Replay never incorporates current routes, AP associations or present-day placements; historical edges require historical evidence.

## 4.0 Authorized network scope and interface routing

**Priority:** P0. **Ownership / inspection:** src/core/scanner.cpp; src/discovery/icmp_probe.cpp; src/platform/network_interface_discovery.cpp; src/application/scan_controller.cpp; tests/unit/test_scanner.cpp.

The selected authorized local network defines an immutable scope. Every active provider must respect actual egress/interface and address policy; no unrestricted scanning or automatic expansion.

### 4.1 Bind ICMP probes to selected interface

**Contract / acceptance:** Validate actual egress/source interface or fail closed if unsupported; isolated multi-interface/overlapping subnet fixtures ensure no out-of-scope probes.

**Issues:** [#4](https://github.com/YoungLionOrganization/LeoRadar/issues/4) — Bind ICMP probes to the selected network interface. Reproduce the reported condition on current source before implementation.

### 4.2 Validate normalized CIDR and request limits

**Contract / acceptance:** Preserve supported IPv4 /20–/30 rules, reject invalid, loopback/multicast/broadcast/unspecified targets before any network action; no silent scope enlargement.

### 4.3 Revalidate selected interface identity

**Contract / acceptance:** Use stable OS interface/address and route context rather than display name/index alone; handle VPN, disconnect and interface reappearance.

### 4.4 Define site/network identity

**Contract / acceptance:** Versioned locally chosen site ID plus verified interface/network evidence; ambiguous reused CIDRs cannot merge history or telemetry automatically.

### 4.5 Keep privilege boundaries explicit

**Contract / acceptance:** Normal discovery unprivileged where possible; active ARP capability only when enabled and supported; no blanket root execution or silent privilege escalation.

### 4.6 Design explicit scan profiles

**Contract / acceptance:** Quick/Full/Port/Custom show selected methods, scope, limits and expected impact; new methods require explicit authorization.

### 4.7 Evaluate single-address and bounded range input

**Contract / acceptance:** Post-stability design preserves local authorization, interface binding and request limits; never expand beyond user selection.

## 5.0 Discovery providers and protocol correctness

**Priority:** P0. **Ownership / inspection:** src/discovery/icmp_probe.cpp; src/discovery/active_arp_probe.cpp; src/discovery/local_service_discovery.cpp; src/platform/neighbor_table.cpp; src/application/discovery_service.cpp; tests/unit/test_local_service_discovery.cpp; tests/unit/test_scanner.cpp.

Providers produce bounded typed observations and explicit completion/error status. ICMP timeout or cached MAC is not proof of offline status.

### 5.1 Handle per-host Windows ICMP errors

**Contract / acceptance:** Classify supported destination-unreachable/no-response statuses per host; actual provider/system failure remains scan error; test platform fixtures.

**Issues:** [#18](https://github.com/YoungLionOrganization/LeoRadar/issues/18) — Handle Windows ICMP destination-unreachable statuses per host. Reproduce the reported condition on current source before implementation.

### 5.2 Bound neighbor collection cancellation

**Contract / acceptance:** Use cancellable deadlines and bounded reads, stop on generation change; prevent blocking collection from delaying close.

**Issues:** [#17](https://github.com/YoungLionOrganization/LeoRadar/issues/17) — Add bounded cancellation to neighbor-table collection. Reproduce the reported condition on current source before implementation.

### 5.3 Parse latency independently of locale

**Contract / acceptance:** Use structured/native measurements where available or controlled locale; handle localized output and sub-ms bounds, preserve unknown when unparseable.

**Issues:** [#43](https://github.com/YoungLionOrganization/LeoRadar/issues/43) — Make ping latency parsing independent of the system locale. Reproduce the reported condition on current source before implementation.

### 5.4 Validate scoped Linux active ARP

**Contract / acceptance:** Test request/reply validation, interface identity, authorized local scope and cancellation; unsupported platforms report unavailable; no invented liveness.

### 5.5 Improve DNS-SD record resolution

**Contract / acceptance:** Bound PTR→SRV→A/AAAA/TXT matching, TTL and follow-up within authorized interface; reject malformed data and unsolicited out-of-scope endpoints.

**Issues:** [#38](https://github.com/YoungLionOrganization/LeoRadar/issues/38) — Improve DNS-SD discovery beyond incidental additional A records. Reproduce the reported condition on current source before implementation.

### 5.6 Retain validated SSDP metadata

**Contract / acceptance:** Store bounded ST/USN and source/time as advertised hints; do not automatically fetch description URLs or follow unsafe network destinations.

**Issues:** [#39](https://github.com/YoungLionOrganization/LeoRadar/issues/39) — Add service metadata discovery for SSDP without unsafe URL fetching. Reproduce the reported condition on current source before implementation.

### 5.7 Complete or mark pending DNS enrichment

**Contract / acceptance:** Before history snapshot await bounded relevant enrichment or explicitly record pending/unavailable; late DNS cannot mutate different round.

**Issues:** [#9](https://github.com/YoungLionOrganization/LeoRadar/issues/9) — Finish or explicitly record pending DNS enrichment before persisting history. Reproduce the reported condition on current source before implementation.

### 5.8 Bound provider concurrency and output

**Contract / acceptance:** Keep existing DNS cap and pending ceiling, probe timeouts, cancellation and deduplication; stress malformed/noisy inputs with offline fixtures.

### 5.9 Define provider capability and completion model

**Contract / acceptance:** Track requested/supported/skipped/partial/failed/complete by provider, scope and timestamp; preserve results when optional method fails.

### 5.10 Qualify neighbor cache across platforms

**Contract / acceptance:** Read-only Linux/Windows/macOS adapters, bounded parsers, cached vs reachable distinction, unsupported state explicit.

## 6.0 IPv6, service inventory and expanded discovery

**Priority:** P1. **Ownership / inspection:** src/core/scanner.h; src/core/device.h; src/discovery; src/platform; plans/product-spec.md; tests/unit/test_scanner.cpp.

Advanced discovery is opt-in, authorized, rate-bounded and separately qualified. Do not advertise unimplemented protocol support or infer ports from ICMP.

### 6.1 Design sparse IPv6 discovery

**Contract / acceptance:** Use authorized neighbor/RA/service evidence and explicit known addresses; scope link-local zone IDs and avoid exhaustive /64 enumeration.

**Issues:** [#40](https://github.com/YoungLionOrganization/LeoRadar/issues/40) — Support IPv6 discovery without exhaustive address enumeration. Reproduce the reported condition on current source before implementation.

### 6.2 Add opt-in TCP service reachability

**Contract / acceptance:** Only explicitly approved local targets and bounded port scope; distinguish connect success, refusal, timeout and unavailable; service observations typed and timestamped.

**Issues:** [#41](https://github.com/YoungLionOrganization/LeoRadar/issues/41) — Add opt-in TCP service reachability and port inventory. Reproduce the reported condition on current source before implementation.

### 6.3 Design restricted UDP discovery

**Contract / acceptance:** Use approved protocol-specific local queries with limits; distinguish no reply from closed port, no broad arbitrary UDP payload or amplification.

### 6.4 Define service identity and device metadata

**Contract / acceptance:** Attach source, protocol, timestamp, observed fields and confidence; no unsupported service/version guess or vulnerability claim.

### 6.5 Evaluate read-only SNMPv3/controller integration

**Contract / acceptance:** Explicit operator-approved credentials and endpoints, secure secret handling, read-only telemetry; no default credential guessing, writes or remote administration.

### 6.6 Assess authorized path observations

**Contract / acceptance:** If approved, bounded route/path diagnostics distinguish hop response from physical topology; no automatic external probing.

### 6.7 Keep new protocol availability truthful

**Contract / acceptance:** Expose capability matrix and unavailable fields, preserve legacy IPv4 and low-impact Quick Scan; no placeholder metric as zero.

## 7.0 Device intelligence, OUI and security map

**Priority:** P0. **Ownership / inspection:** src/core/network_map.cpp; src/core/oui_database.cpp; src/ui/device_details_widget.cpp; tests/unit/test_network_map.cpp; tests/unit/test_oui_database.cpp.

Classification and security signals are evidence-based review hints, not a vulnerability scanner or automated verdict. User trust mark is not proof of safety.

### 7.1 Refresh live security baseline

**Contract / acceptance:** Advance baseline only on completed comparable rounds; preserve session-start comparison as separate explicit mode if useful.

**Issues:** [#11](https://github.com/YoungLionOrganization/LeoRadar/issues/11) — Refresh security baseline at each completed live round. Reproduce the reported condition on current source before implementation.

### 7.2 Maintain OUI database lifecycle

**Contract / acceptance:** Local verified IEEE data, MA-L/MA-M/MA-S longest-prefix lookup, version/freshness/coverage and import UI; no external MAC lookup by default.

**Issues:** [#44](https://github.com/YoungLionOrganization/LeoRadar/issues/44) — Add OUI database lifecycle, coverage diagnostics and longest-prefix matching. Reproduce the reported condition on current source before implementation.

### 7.3 Qualify device type classifier

**Contract / acceptance:** Hostname/vendor/service hints mapped to explicit unknown/low/medium confidence; test ambiguous labels and local-address evidence.

### 7.4 Qualify new-device and reassignment signals

**Contract / acceptance:** Use scoped identity and comparable baseline; distinguish DHCP move, reused address and conflicting evidence; no automatic threat label.

### 7.5 Scope local trust marks

**Contract / acceptance:** Bind marks to site/validated identity, expose user edit/removal and timestamp; never apply present-day marks retroactively to history.

### 7.6 Design explainable security review

**Contract / acceptance:** Every signal has source, freshness, reason and limitations; local user-controlled review, no automatic blocking, exploitation or remediation of devices.

### 7.7 Preserve intelligent thumbnails

**Contract / acceptance:** Use local licensed icon assets and consistent device identity across all map modes; classification changes update only relevant item.

## 8.0 Scan history, persistence and retention

**Priority:** P0. **Ownership / inspection:** src/core/scan_history.cpp; src/ui/pages/history_page.cpp; src/ui/mainwindow.cpp; tests/unit/test_scan_history.cpp.

History stores actual attempt scope, provider coverage, UTC time and immutable observations, with local privacy and transactional durability.

### 8.1 Compare partial history safely

**Contract / acceptance:** Only comparable complete coverage supports missing/removed conclusions; cancelled/failed scans show observations without false absence.

**Issues:** [#12](https://github.com/YoungLionOrganization/LeoRadar/issues/12) — Make partial scan history comparisons evidence-safe. Reproduce the reported condition on current source before implementation.

### 8.2 Namespace historical comparisons by network

**Contract / acceptance:** Use stable site/profile identity and route evidence; reused CIDR/index/display name cannot automatically match another site.

**Issues:** [#13](https://github.com/YoungLionOrganization/LeoRadar/issues/13) — Namespace history comparisons by actual network identity. Reproduce the reported condition on current source before implementation.

### 8.3 Prevent multi-instance lost writes

**Contract / acceptance:** Use scoped lock and read-merge-write or equivalent transaction; concurrent writers preserve both records, fail visibly on lock error.

**Issues:** [#19](https://github.com/YoungLionOrganization/LeoRadar/issues/19) — Make history writes safe across multiple application instances. Reproduce the reported condition on current source before implementation.

### 8.4 Move large history writes off GUI thread

**Contract / acceptance:** Use owned bounded writer queue and immutable snapshots; coalesce safely, atomic writes and shutdown flush with explicit failure.

**Issues:** [#20](https://github.com/YoungLionOrganization/LeoRadar/issues/20) — Move large scan history persistence off the GUI thread. Reproduce the reported condition on current source before implementation.

### 8.5 Configure retention and sampling

**Contract / acceptance:** Set bounded count/age/bytes and interval policy, preserve user choice, handle sustained monitoring without writing every round unnecessarily.

**Issues:** [#21](https://github.com/YoungLionOrganization/LeoRadar/issues/21) — Add configurable history retention and sampling for continuous monitoring. Reproduce the reported condition on current source before implementation.

### 8.6 Validate versioned history import

**Contract / acceptance:** Reject malformed, oversized, invalid MAC/address/time/coverage records, preserve valid old data and report migration errors.

### 8.7 Preserve privacy and backup semantics

**Contract / acceptance:** Owner-only permissions where supported, atomic recovery, export/delete by explicit user action; no cloud transfer by default.

### 8.8 Test disk failure and restart

**Contract / acceptance:** Inject permission, disk-full, partial write, invalid JSON and concurrent access; no success toast when persistence failed.

## 9.0 Network Time Machine

**Priority:** P1. **Ownership / inspection:** src/core/network_map.cpp; src/ui/pages/network_map_page.cpp; tests/unit/test_network_map.cpp; tests/ui/test_network_map_page.cpp.

Replay is read-only, historical and independent of live monitoring. Timeline playback is local and must never trigger network activity.

### 9.1 Preserve replay selection on retention eviction

**Contract / acceptance:** Pin selected immutable frame or show explicit expired state; do not silently jump to live when retention removes it.

**Issues:** [#14](https://github.com/YoungLionOrganization/LeoRadar/issues/14) — Preserve replay selection when live history retention evicts the current frame. Reproduce the reported condition on current source before implementation.

### 9.2 Use validated unique identities in comparisons

**Contract / acceptance:** Reuse 1.6 validator and 8.2 scope contract; unique MAC before IP fallback only where evidence permits.

### 9.3 Verify added/missing/changed filters

**Contract / acceptance:** Comparable complete scans only for absence; latency deltas require both values, address/hostname changes independently shown.

### 9.4 Qualify timeline and playback controls

**Contract / acceptance:** Stable history IDs, ordered UTC, seek/pause/speed/end behavior; live data continues separately and new entries don't reset selection.

### 9.5 Prevent current-data leakage in replay

**Contract / acceptance:** No present-day trust, physical location, current routes or telemetry in old frame; historical heatmap limited to selected timestamp.

### 9.6 Support historical export

**Contract / acceptance:** Export selected immutable frame with scope/coverage/time/legend; user approval and redaction controls, no live substitution.

## 10.0 Performance heatmap and measured network metrics

**Priority:** P1. **Ownership / inspection:** src/core/network_map.cpp; src/ui/pages/network_map_page.cpp; tests/unit/test_network_map.cpp; plans/product-spec.md.

Heatmap colors represent actual measured metrics and time windows. Unknown stays unknown; historical detection rate is not packet loss or throughput.

### 10.1 Collect statistically meaningful performance samples

**Contract / acceptance:** Opt-in bounded repeated measurements with sample count, window and method; define latency distribution, jitter and loss denominator; distinguish timeout from offline.

**Issues:** [#42](https://github.com/YoungLionOrganization/LeoRadar/issues/42) — Collect statistically valid performance metrics instead of single-ping heatmaps. Reproduce the reported condition on current source before implementation.

### 10.2 Qualify latency/reachability layers

**Contract / acceptance:** Use typed values and explicit unknown; consistent thresholds/legend and measurement age, no single sample presented as jitter.

### 10.3 Validate historical detection rate

**Contract / acceptance:** Use complete comparable scans and minimum sample rule, scoped denominator and timestamp; do not equate detection with uptime.

### 10.4 Evaluate traffic and bandwidth telemetry

**Contract / acceptance:** Only authorized interface/controller counters and actual interval deltas; distinguish local interface throughput from per-device traffic or link capacity.

### 10.5 Validate Wi-Fi signal/link-quality layers

**Contract / acceptance:** Use actual driver/controller telemetry with source and time; no inference of signal, physical distance or bandwidth from ping.

### 10.6 Expose measurement confidence

**Contract / acceptance:** Show units, sample count, age, missing providers and threshold rationale; color not sole indicator.

### 10.7 Benchmark layer computation

**Contract / acceptance:** Cache per scope/history revision, update changed devices only, invalidate on scope and replay changes; no stale color reuse.

## 11.0 Physical map, floor plans and site persistence

**Priority:** P0. **Ownership / inspection:** src/core/physical_map.cpp; src/ui/pages/network_map_page.cpp; tests/unit/test_network_map.cpp; tests/ui/test_network_map_page.cpp.

Manual floor plans are private site-scoped data with UUID floors, normalized coordinates and room labels. Manual positions are independent of live scans.

### 11.1 Scope floor plans to network/site profiles

**Contract / acceptance:** Use site-specific layout, placements and identity keys; safely migrate existing global layout with user review, never assign another site's map silently.

**Issues:** [#22](https://github.com/YoungLionOrganization/LeoRadar/issues/22) — Scope floor plans and placements to network/site profiles. Reproduce the reported condition on current source before implementation.

### 11.2 Make layout/image changes transactional

**Contract / acceptance:** Lock and stage metadata/image updates, explicit commit/recovery and orphan cleanup; preserve previous layout on failure or interruption.

**Issues:** [#23](https://github.com/YoungLionOrganization/LeoRadar/issues/23) — Make physical map persistence transactional across layout and image changes. Reproduce the reported condition on current source before implementation.

### 11.3 Enforce private floor/router configuration permissions

**Contract / acceptance:** Owner-only permissions or platform equivalent, safe temp creation and atomic replacement; test permissions and reject unsafe existing paths.

**Issues:** [#24](https://github.com/YoungLionOrganization/LeoRadar/issues/24) — Enforce private permissions for floor plans and router configuration. Reproduce the reported condition on current source before implementation.

### 11.4 Validate floor image import

**Contract / acceptance:** Bound bytes, decoded dimensions and supported raster format; copy to owned site storage, reject corrupt/symlink/outside paths.

### 11.5 Qualify manual drag and room annotation

**Contract / acceptance:** Stable device identity, floor selection, normalized position/room validation, delete/replace confirmation; preserve mouse grab and selection.

### 11.6 Define multi-floor navigation and export

**Contract / acceptance:** Independent floors with visible site context, image aspect and coordinate legend; export only explicit selection, private metadata redaction.

### 11.7 Keep manual and estimated locations distinct

**Contract / acceptance:** Manual coordinates override estimates without overwriting them; replay must not edit or display present-day positions as historical.

## 12.0 Automatic positioning and calibrated ranging

**Priority:** P1. **Ownership / inspection:** src/core/physical_location.cpp; src/core/physical_map.cpp; tools/location_collect.py; docs/location-collector.example.json; tests/unit/test_network_map.cpp.

Coordinates require real fresh calibrated ranges from distinct anchors, not ICMP RTT or uncalibrated RSSI. Estimate uncertainty must be visible.

### 12.1 Support multi-floor ranging feed

**Contract / acceptance:** Versioned per-site/per-floor/per-anchor timestamped records; concurrent collectors cannot overwrite unrelated floors; validate identity and freshness.

**Issues:** [#26](https://github.com/YoungLionOrganization/LeoRadar/issues/26) — Model multi-floor ranging feeds instead of one overwritten snapshot. Reproduce the reported condition on current source before implementation.

### 12.2 Add robust uncertainty and outlier handling

**Contract / acceptance:** Use measured calibration/error model, robust residual checks, reject degenerate geometry and show error region; compare synthetic known-location fixtures and actual calibrated results.

**Issues:** [#27](https://github.com/YoungLionOrganization/LeoRadar/issues/27) — Add robust ranging uncertainty and outlier handling. Reproduce the reported condition on current source before implementation.

### 12.3 Provide in-app anchor calibration

**Contract / acceptance:** Explicit floor dimensions, anchor positions, per-device calibration and sample coverage, validation preview and save; no coordinate if insufficient measurements.

**Issues:** [#28](https://github.com/YoungLionOrganization/LeoRadar/issues/28) — Add a usable in-app anchor calibration workflow. Reproduce the reported condition on current source before implementation.

### 12.4 Validate actual ranging input

**Contract / acceptance:** Bound feed size, units, timestamps, anchor IDs, distances and calibration; reject stale/invalid/collinear inputs and outside floor estimates.

### 12.5 Keep partial contours honest

**Contract / acceptance:** Draw only valid calibrated range contours with source/time and uncertainty; uncalibrated RSSI remains signal evidence, not position.

### 12.6 Qualify real hardware positioning

**Contract / acceptance:** Authorized AP/anchors in known floor geometry, compare against ground truth across devices/rooms and report residual/error distributions, failures and limits.

### 12.7 Evaluate multi-floor uncertainty

**Contract / acceptance:** Do not infer floor from strongest signal alone; present competing estimates or unknown when evidence insufficient.

## 13.0 Router, wireless and controller telemetry

**Priority:** P0. **Ownership / inspection:** src/ui/pages/network_map_page.cpp; src/core/physical_location.cpp; src/core/network_topology.cpp; tools/location_collect.py; tests/unit/test_network_map.cpp.

Read-only optional telemetry from explicitly configured authorized router/controller and local OS; no arbitrary commands, credentials or URL fetching. Every observation bound to current site and generation.

### 13.1 Invalidate router/Wi-Fi telemetry on network change

**Contract / acceptance:** Scope switch cancels old processes, clears associations/links and invalidates generation; configured target is site-bound and requires reapproval if context changes.

**Issues:** [#25](https://github.com/YoungLionOrganization/LeoRadar/issues/25) — Invalidate router and Wi-Fi telemetry across network changes. Reproduce the reported condition on current source before implementation.

### 13.2 Bound subprocess streaming output

**Contract / acceptance:** Enforce byte ceiling during read, deadlines and cancellation for QProcess/Python; discard over-limit results and terminate owned child safely.

**Issues:** [#33](https://github.com/YoungLionOrganization/LeoRadar/issues/33) — Prevent unbounded subprocess output buffering in telemetry collectors. Reproduce the reported condition on current source before implementation.

### 13.3 Qualify router SSH read-only access

**Contract / acceptance:** Explicit target, strict host key verification, fixed read-only command allowlist, safe argv, timeout and bounded output; no implicit credentials or shell injection.

### 13.4 Validate AP association parsers

**Contract / acceptance:** Test actual structured hostapd/ubus/iw/iwinfo fixtures, multiple APs and missing RSSI; record provider, interface and timestamp.

### 13.5 Qualify local Wi-Fi observations

**Contract / acceptance:** Only actual local driver-reported BSSID/station RSSI, scoped interface; never substitute gateway MAC or infer all peer locations.

### 13.6 Improve measurement status diagnostics

**Contract / acceptance:** Show missing/invalid feed, auth/host-key/connect errors, coverage and age without leaking private target metadata.

### 13.7 Define imported controller schema

**Contract / acceptance:** Versioned locally supplied LLDP/CDP/FDB/VLAN/association records with source and freshness; bound size and validate references before graph use.

## 14.0 Live Monitoring UX and Version 2 rendering

**Priority:** P1. **Ownership / inspection:** src/ui/pages/workspace_page.cpp; src/ui/widgets/live_topology_view.cpp; src/ui/widgets/live_device_list_view.cpp; src/ui/widgets/topology_visual_options.h; src/ui/widgets/topology_frame_pacer.h; tests/ui/test_live_topology_view.cpp; tests/ui/test_workspace_page.cpp.

Graph-centered Live Monitoring, consistent device-circle design and shared data. Classic, Radar Pulse, Neural Mesh and Aurora Depth are style choices; Orbit Flow is historical design direction, not an extra current enum. Decorative animation is not traffic evidence.

### 14.1 Document current visual choices

**Contract / acceptance:** Source declares Classic/RadarPulse/NeuralMesh/AuroraDepth, Automatic/CPU/OpenGL and toggles; no actual GPU performance claim.

**Baseline evidence only:** src/ui/widgets/topology_visual_options.h. No fresh execution is asserted.

### 14.2 Qualify graph-first workspace and fullscreen

**Contract / acceptance:** Compact toolbar, selected device inspector, zoom/pan/fit, Esc and visible exit; entering/exiting never changes session.

### 14.3 Preserve fixed shared device circle design

**Contract / acceptance:** Styles change backgrounds/links/animation only where intended; identical device identity, selection and status semantics.

### 14.4 Qualify Neural Mesh V2 visuals

**Contract / acceptance:** Check cached geometry, hex/grid and links/trails/particles where implemented; maintain legibility, stable layout and bounded animation; distinguish design proposal from source.

### 14.5 Qualify Classic, Radar Pulse and Aurora Depth

**Contract / acceptance:** Test each style against same inventory, filters, offline/missed state, selection and theme; no misleading traffic animation.

### 14.6 Expose independent animation settings

**Contract / acceptance:** Orbit, particles, glow, animated links, speed/intensity and adaptive toggles persist independently; reduced motion and no animation work while hidden.

### 14.7 Validate adaptive FPS policy

**Contract / acceptance:** Screen refresh is ceiling, not measured FPS; test hysteresis, manual 24–240 setting and fallback; measure actual cadence/frame time across monitors.

### 14.8 Qualify CPU/OpenGL and automatic renderer

**Contract / acceptance:** Optional OpenGLWidgets and runtime capability check, graceful CPU fallback, same evidence/state, no forced GPU dependency.

### 14.9 Evaluate future shader/bloom work

**Contract / acceptance:** Post-stability only if profiling justifies; optional backend, fallback and frame/memory budget; no promised support.

## 15.0 Incremental models, rendering and resource efficiency

**Priority:** P1. **Ownership / inspection:** src/ui/pages/devices_page.cpp; src/ui/pages/network_map_page.cpp; src/ui/widgets/live_topology_view.cpp; src/ui/widgets/live_device_list_view.cpp; tests/ui/test_devices_page.cpp; tests/ui/test_network_map_page.cpp.

Use bounded indexed domain/model updates and dirty rendering; preserve interaction state. Measure performance before choosing a more complex architecture.

### 15.1 Eliminate quadratic inventory/overview updates

**Contract / acceptance:** Index rows by scoped identity, aggregate delta metrics and batch proxy sorting; benchmark representative large inventories with correct counts.

**Issues:** [#45](https://github.com/YoungLionOrganization/LeoRadar/issues/45) — Avoid quadratic device list and overview updates on large networks. Reproduce the reported condition on current source before implementation.

### 15.2 Replace full map scene rebuilds

**Contract / acceptance:** Maintain indexed node/edge items and dirty assessments, precompute adjacency, update only changes; preserve zoom, pan, selection and mouse grab.

**Issues:** [#46](https://github.com/YoungLionOrganization/LeoRadar/issues/46) — Replace full graphics-scene rebuilds with incremental map updates. Reproduce the reported condition on current source before implementation.

### 15.3 Validate incremental live list and topology

**Contract / acceptance:** No full reset for ordinary updates; deterministic order, selection and filtering; test insertion/removal/move and burst observations.

### 15.4 Bound geometry/pixmap/cache lifetime

**Contract / acceptance:** Key caches by theme/style/DPI/identity/revision, cap bytes and invalidate changed entries; release inactive view resources.

### 15.5 Benchmark /20 and large synthetic networks

**Contract / acceptance:** Measure scan coordination separately from UI, event-loop latency, frame p50/p95, CPU/RSS and history I/O; no real unauthorized traffic required.

### 15.6 Adapt resource policy

**Contract / acceptance:** Evaluate eager/lazy/unload/cache and adaptive effect quality by device/load; no unnecessary continuous hidden rendering or data loss.

### 15.7 Control work scheduling and backpressure

**Contract / acceptance:** Coalesce observations and visual work without losing final state, bound queues and avoid synchronous filesystem or subprocess work on GUI thread.

## 16.0 Device table, settings, UI and localization

**Priority:** P1. **Ownership / inspection:** src/ui/device_filter_proxy_model.cpp; src/ui/mainwindow.cpp; src/ui/theme/theme_manager.cpp; src/ui/design_tokens.cpp; resources/styles; resources/i18n; tests/ui.

Native Qt Widgets with reusable shell, semantic tokens and actual functional controls. Preserve current theme/language behavior; no forced redesign or translated identity keys.

### 16.1 Use typed status and latency filters

**Contract / acceptance:** Use reachability and missed roles distinctly, numeric latency with explicit unknown ordering; localized labels do not affect sorting/filtering.

**Issues:** [#47](https://github.com/YoungLionOrganization/LeoRadar/issues/47) — Make device status and latency filters use typed data instead of display strings. Reproduce the reported condition on current source before implementation.

### 16.2 Repair and qualify settings layout

**Contract / acceptance:** Scrollable responsive groups, topology style/renderer/animation controls, reset and persisted preferences; narrow window/high DPI and keyboard interaction.

### 16.3 Verify theme switching

**Contract / acceptance:** Audit actual complete themes and system behavior; Dark/Light Gold and System where supported, consistent focus/contrast and safe fallback; do not expose unfinished choices.

### 16.4 Validate language catalog coverage

**Contract / acceptance:** Audit actual EN/AZ/DE/RU and Turkish fallback/source text; parity, placeholders and glyphs; system locale and live switching only if tested; stable machine keys.

### 16.5 Qualify device details and selection

**Contract / acceptance:** Typed metadata, methods, history, actual ports/services only if measured; synchronized selection and safe plain text rendering.

### 16.6 Improve overview and empty/error states

**Contract / acceptance:** Unknown distinct from zero, actual counters and measurement age, clear loading/partial/cancel/error; no fake open-port metric.

### 16.7 Qualify accessibility and responsive shell

**Contract / acceptance:** Keyboard focus, visible labels, high DPI, narrow/wide layout, contrast and reduced motion; test native desktop manually.

### 16.8 Preserve data export

**Contract / acceptance:** CSV formula neutralization and quoting, JSON schema/scope/time, bounded PNG viewport export; optional XML only approved after stability.

## 17.0 Desktop widgets and local aggregate status

**Priority:** P1. **Ownership / inspection:** src/core/desktop_status.cpp; desktop/widgets/leoradar-widget-status; desktop/widgets/leoradar-desktop-widget; desktop/widgets/plasma; desktop/widgets/gnome; desktop/widgets/tests/test_status.py; tests/unit/test_desktop_status.cpp.

Opt-in same-user private aggregate file, no IP/MAC/hostname/floor plan or independent scan. No listener or background service; shell integrations experimental.

### 17.1 Distinguish fresh heartbeat from scan age

**Contract / acceptance:** Separate publisher heartbeat and last complete measurement; stopped/failed/stale data visually marked and no live-looking old counts.

**Issues:** [#48](https://github.com/YoungLionOrganization/LeoRadar/issues/48) — Distinguish stale scan measurements from a fresh widget heartbeat. Reproduce the reported condition on current source before implementation.

### 17.2 Validate real shell compatibility

**Contract / acceptance:** Isolated KDE Plasma/GNOME sessions, panel sizing, theme, install/uninstall, missing helper and stale data; syntax checks alone insufficient.

**Issues:** [#49](https://github.com/YoungLionOrganization/LeoRadar/issues/49) — Validate desktop widget runtime compatibility in isolated shell sessions. Reproduce the reported condition on current source before implementation.

### 17.3 Validate private snapshot lifecycle

**Contract / acceptance:** Owner-only runtime directory/file, lock, atomic replacement, symlink/owner/mode checks; opt-out/shutdown remove only owned file.

### 17.4 Validate snapshot reader and schema

**Contract / acceptance:** Bound bytes, version, field ranges and timestamps; malformed/missing data returns unavailable, no indefinite stale fallback.

### 17.5 Qualify supported integration targets

**Contract / acceptance:** Plasma 6, GNOME target versions, Xfce Genmon, Conky and portable Tk individually; Cinnamon/MATE/LXQt portable is not native applet.

### 17.6 Keep widgets low-cost and read-only

**Contract / acceptance:** Bound polling and rendering, no network activity or separate scanner, disclose compositor-dependent behavior.

## 18.0 Privacy, safety and failure recovery

**Priority:** P0. **Ownership / inspection:** src/application; src/discovery; src/core/scan_history.cpp; src/ui/pages/network_map_page.cpp; tools/location_collect.py; docs/architecture.md.

Local-first authorized discovery, minimal privilege, explicit user scope. Avoid external data transfer, intrusive monitoring, arbitrary execution or automatic device enforcement.

### 18.1 Threat-model provider boundaries

**Contract / acceptance:** Review untrusted network packets, local files, process output and controller telemetry; bound parsing and reject invalid/oversized data.

### 18.2 Enforce authorization and least privilege

**Contract / acceptance:** No scan beyond approved scope, no automatic remote expansion, no hidden collection or credential guessing; capability-specific permission and visible stop.

### 18.3 Protect site and device data

**Contract / acceptance:** Private history, plans, router settings and trust marks; no automatic upload or unredacted logs; explicit export/deletion.

### 18.4 Validate path and process safety

**Contract / acceptance:** Canonical owned roots, safe argv, bounded output/time, cancel only owned processes; no arbitrary user data deletion.

### 18.5 Fault-inject persistence and process failures

**Contract / acceptance:** Simulate disk full, corrupt files, route changes, provider errors, app crash and concurrent writers; preserve old valid state.

### 18.6 Define local diagnostics and review

**Contract / acceptance:** Report source/time/scope, limitations and reproducible fixtures with redaction; no claim of verified vulnerability or compromise without evidence.

### 18.7 Preserve GPLv3 and dependency policy

**Contract / acceptance:** Keep license and third-party notices, actual redistributed runtime/source obligations and assets provenance; no license change without authorization.

## 19.0 Cross-platform build, tests and real-device QA

**Priority:** P0. **Ownership / inspection:** CMakeLists.txt; .github/workflows/ci.yml; .github/workflows/platform-build.yml; .github/workflows/linux-packages.yml; tests; tools/package_smoke.py; docs/testing.md.

C++20 / Qt 6.4 source floor, optional OpenGLWidgets. Arch/CachyOS primary hands-on verification; Windows/macOS distinct targets. Build success is not real network or renderer qualification.

### 19.1 Document build baseline

**Contract / acceptance:** CMakeLists.txt declares C++20, Qt 6.4 and optional OpenGLWidgets; no runtime claim.

**Baseline evidence only:** CMakeLists.txt. No fresh execution is asserted.

### 19.2 Record baseline CI run

**Contract / acceptance:** CI #893 succeeded on d6a41da39a4e3519a00d491760636d96f9273998 before this documentation work.

**Baseline evidence only:** https://github.com/YoungLionOrganization/LeoRadar/actions/runs/49031719952. No fresh execution is asserted.

### 19.3 Qualify Arch/CachyOS native workflow

**Contract / acceptance:** Clean configure/build/CTest, local PKGBUILD install/reinstall/remove, authorized local scan and cancellation, UI and actual desktop renderer.

### 19.4 Qualify six-platform and minimum Qt matrix

**Contract / acceptance:** Verify exact-source jobs and configured target/architecture, Qt 6.4 and 6.8 lanes, Debian package and native runtime dependencies.

### 19.5 Qualify Windows real network behavior

**Contract / acceptance:** Selected-interface, native ICMP/neighbor/route status, permissions, GUI, clean archive startup and cancellation on actual device.

### 19.6 Qualify macOS real network behavior

**Contract / acceptance:** Route/interface/neighbor, permission behavior, Intel/ARM as configured, UI and clean native launch; no unsupported platform claims.

### 19.7 Maintain deterministic offline regression suite

**Contract / acceptance:** Use injected providers and synthetic topology/history, parser/fault tests, no public/unauthorized network requests; exact issue reproduction.

### 19.8 Qualify sanitizers and fuzzing

**Contract / acceptance:** ASan/UBSan where supported, bounded protocol/history/telemetry parsers and cancellation stress; distinguish coverage gaps.

### 19.9 Measure manual acceptance and performance

**Contract / acceptance:** Record OS, revision, Qt, device, authorized test network category, commands, observed metrics and untested cases; redact identifiers.

## 20.0 Release integrity and distribution

**Priority:** P0. **Ownership / inspection:** releases/release.py; releases/release.json; releases/assets.json; releases/release-request.json; .github/workflows/build-artifacts.yml; .github/workflows/publish-release.yml; docs/release-checklist.md.

v0.1.0 is published 2026-12-05, early preview. Release request authorizes only exact candidate introducing/changing it, not later unrelated commits. Do not publish/tag or modify request without explicit owner authorization.

### 20.1 Document current release and authorization boundary

**Contract / acceptance:** GitHub v0.1.0 public release and release-checklist describe exact-candidate policy; no current artifact certification.

**Baseline evidence only:** https://github.com/YoungLionOrganization/LeoRadar/releases/tag/v0.1.0; docs/release-checklist.md. No fresh execution is asserted.

### 20.2 Recover partial draft publication

**Contract / acceptance:** Specify safe idempotent recovery for authorized exact draft and verified inventory, fail on mismatched tag/SHA/assets; never delete release automatically.

**Issues:** [#34](https://github.com/YoungLionOrganization/LeoRadar/issues/34) — Fix release publication recovery after partial draft upload. Reproduce the reported condition on current source before implementation.

### 20.3 Test release authorization and verification

**Contract / acceptance:** Offline regression tests for actor allowlist, exact SHA, request change, draft/digest, stale CI, duplicates and unauthorized publish; no live release mutation in tests.

**Issues:** [#35](https://github.com/YoungLionOrganization/LeoRadar/issues/35) — Test the release authorization and artifact verification pipeline. Reproduce the reported condition on current source before implementation.

### 20.4 Generate dependency inventory and SBOM

**Contract / acceptance:** Inventory actual staged runtime files and versions, licenses, transitive dependencies and corresponding source; bind SBOM to exact artifact digest.

**Issues:** [#36](https://github.com/YoungLionOrganization/LeoRadar/issues/36) — Produce a verified dependency inventory and SBOM for distributed binaries. Reproduce the reported condition on current source before implementation.

### 20.5 Sign independent release provenance

**Contract / acceptance:** Approved signing keys/attestation, independent verification and negative fixtures; manifest hash alone not authenticity, no invented credentials.

**Issues:** [#37](https://github.com/YoungLionOrganization/LeoRadar/issues/37) — Sign release artifacts and verify provenance independently of the manifest. Reproduce the reported condition on current source before implementation.

### 20.6 Bind candidate artifacts to exact source

**Contract / acceptance:** Successful exact push CI and artifact build, version/tag/allowlist, archive extraction smoke and manifest sizes/digests; later source changes require fresh run.

### 20.7 Qualify native package matrix

**Contract / acceptance:** DEB/RPM, Arch package and portable archives on clean supported clients; verify architecture, dependencies, desktop integration and uninstall.

### 20.8 Evaluate additional channels

**Contract / acceptance:** AppImage, DMG, Windows installer, APT/RPM/Pacman, Flatpak/Snap and Alpine only after actual builds, licensing/signing and clean install; no store publication.

### 20.9 Optimize shared package hosting

**Contract / acceptance:** Measure packages.younglion.xyz storage and repeated payloads; approved deduplication/cache/retention with strong integrity and rollback; no deleting current assets.

### 20.10 Require explicit publish and platform evidence

**Contract / acceptance:** Separate build, real-device QA, signing and publisher approval; verify protected environment, no release or feed activation from docs-only changes.

## 21.0 Version 2 and long-term product direction

**Priority:** P2. **Ownership / inspection:** plans/product-spec.md; plans/livemonitor.md; plans/roadmap.md; README.md.

Version 2 is a development direction, not an automatic v2.0.0 version bump. Stability and trustworthy evidence precede expanded analysis and visuals.

### 21.1 Define Version 2 exit criteria

**Contract / acceptance:** Resolve or justify deferral of critical scope, identity, persistence and publication defects; validate live performance, settings and graph UX on Arch.

### 21.2 Evolve intelligent device and topology insights

**Contract / acceptance:** Add only evidence-backed typed service/device/route relationships; transparent uncertainty and no guessed physical edges or automated threat claims.

### 21.3 Extend physical map and calibrated telemetry

**Contract / acceptance:** Site-scoped floors, anchor setup and confidence, validated hardware integration; no location claim from ordinary LAN scan.

### 21.4 Design optional local integration

**Contract / acceptance:** If approved, read-only bounded local status/export API or CLI; preserve standalone GUI and privacy, no mandatory cloud/listener or automation that scans without authorization.

### 21.5 Evaluate additional OS/device support

**Contract / acceptance:** Linux first, Windows/macOS qualification, optional other targets only with concrete native APIs and user need; no mobile/store support promise.

### 21.6 Define stable release milestones

**Contract / acceptance:** Preview stabilization then owner-approved Version 2 milestones and stable release; no automatic version numbering, release date or tag.

### 21.7 Keep long-term design decisions traceable

**Contract / acceptance:** Update product-spec/live-monitor/strategic roadmap when owner approves changes; separate design, implementation and verification.

## 22.0 Governance, evidence and agent workflow

**Priority:** P0. **Ownership / inspection:** AGENTS.md; ARCHITECTURE.md; ROADMAP.md; plans/roadmap.md; docs/testing.md; docs/release-checklist.md.

Permanent numbered requirements, exact line ranges and narrow verification. Root roadmap is execution ledger; plans/roadmap.md remains strategic and must not duplicate individual checkboxes.

### 22.1 Preserve owner engineering conventions

**Contract / acceptance:** English Atomic & Incremental Conventional Commits, modular lightweight C++/Qt, local privacy, no unrelated changes.

**Baseline evidence only:** AGENTS.md; plans/roadmap.md. No fresh execution is asserted.

### 22.2 Maintain stable references and parent state

**Contract / acceptance:** Select smallest leaf, read preamble/ancestors/dependencies, auto-sync exact ranges, reject duplicate/unknown/missing IDs and invalid parent statuses.

### 22.3 Map all open issues to stable briefs

**Contract / acceptance:** Audit current 46 issues and link each exactly to primary requirement; reproduce against current source before implementation; no automatic closure.

### 22.4 Separate baseline facts from verification

**Contract / acceptance:** Source, unit fixtures, build, real network/device, shell, release artifact and independent signature evidence distinct; record exact SHA, environment and actual outcome.

### 22.5 Maintain strategic and execution documents

**Contract / acceptance:** Root roadmap tracks brief state; plans/product-spec, livemonitor, strategic roadmap and docs/architecture retain own responsibilities and explicit unresolved choices.

### 22.6 Prioritize dependency order and safety

**Contract / acceptance:** P0 scope/identity/session before views, history before replay/security, telemetry before position, package tests before publication; P1/P2 cannot displace critical fixes.

### 22.7 Keep changes reviewable

**Contract / acceptance:** Expected main SHA and non-force updates for this owner-requested sequence, otherwise branch policy; report commits, tests, blockers and unsupported targets.
