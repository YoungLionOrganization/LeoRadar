# Live Monitoring implementation strategy

> Status: Approved implementation plan — design and architecture strategy.
> Scope: Workspace-based live monitoring, the first router-centered topology view, and an extensible presentation layer.
> This document is the execution reference for this workstream. It does not claim that planned components already exist.
> Implementation status: the session controller, Workspace controls, router-centered topology, alternate device-list view, cross-platform default-route discovery and incremental list updates are implemented on `feature/live-monitoring-workspace`. Automated platform validation is recorded in CI; manual visual acceptance remains a separate handoff check.
> Implementation branch: `feature/live-monitoring-workspace` (the `main` branch remains untouched).

## 1. Purpose and ownership

This workstream implements the product and presentation direction defined in [livemonitor.md](livemonitor.md). It focuses on the live-monitoring experience and its architecture, not on the separate stability workstream.

- **This workstream:** Workspace UX, live-monitoring orchestration boundaries, shared live presentation data, topology/list views, interaction, styling, and feature-specific tests.
- **Stability workstream:** scanner correctness, reliability defects, lifecycle bugs, cross-platform stabilization, and unrelated hardening. Those changes belong to the other contributor.
- Do not silently absorb stability tasks into this plan. If implementation exposes a blocking defect, document the finding and coordinate with its owner before changing shared scanner/core behavior.

Before each implementation phase, re-read the feature branch and recent commits: the repository may change while the two workstreams proceed. Never overwrite or revert another contributor's work.

## 1.1 Current implementation checkpoint

The feature branch now contains the following implementation:

- `LiveMonitoringController` owns the frozen scan request, session state, interval/countdown, successful-cycle count and history preference. `MainWindow` remains the composition point for the existing scan pipeline.
- `WorkspacePage` owns start/stop, interval and history controls, session state/metrics, view switching and the selected-device inspector. The global shell retains only its generic scan/stop toolbar.
- `LiveTopologyView` provides the gateway-centered logical monitoring visualization, stable node placement, selection, zoom/pan, filtering and optional shared-clock animation.
- `LiveDeviceListView` presents the same canonical inventory snapshot. Its table model updates rows incrementally and preserves selection rather than resetting the entire model on every snapshot.
- Default IPv4 routes are read from the native OS route table on Linux, Windows and macOS. Unknown and multiple gateways remain explicit; no router is fabricated.
- Controller, Workspace, topology, selection, filtering and incremental-list behavior have focused tests.

The remaining acceptance boundary is a manual visual/interaction pass on a real desktop session. CI builds and automated UI tests do not replace that check. Do not merge this feature branch into `main` until the owner reviews that handoff and approves integration.

## 2. Repository findings that shape the design

The plan is based on the current source tree and the following implementation facts:

- `MainWindow` currently creates a global live-monitor control panel above the page stack. It owns the live interval timer, elapsed/status clock, enabled/first-cycle/history flags, cycle count, last-complete timestamp and frozen scan request. It also starts the next scan, freezes each cycle, updates the inventory, writes history and updates the live status. This is too much feature orchestration for the main window.
- The ordinary scan lifecycle already has a useful boundary in `ScanController`; asynchronous hostname enrichment is handled by `DiscoveryService`.
- `DeviceInventoryService` already owns the canonical `DeviceRegistry` and exposes validated merge, snapshot, lookup and publication operations. Live views must consume this inventory rather than create another device registry.
- `LiveScanCycle` already isolates observations for one monitoring cycle and deliberately refuses to infer absence from cancelled, failed or incomplete scans. Keep and reuse this domain behavior; do not reimplement it in a widget.
- `NetworkTopology` and `TopologyGraph` already represent evidence-typed links (route, Wi-Fi association, LLDP, CDP, switch FDB, logical membership and stale evidence). The model deliberately avoids inventing physical links.
- `NetworkMapPage` is already a substantial Graphics View-based map workspace with filtering, history/replay, performance layers, device selection, physical map/location features and export. It should be studied and reused where its abstractions fit; do not replace it wholesale or duplicate its existing capabilities.
- `MainWindow` already wires DevicesPage and NetworkMapPage selection/navigation together. Preserve this cross-page behavior.
- The project has centralized theme tokens and shared QSS modules in `resources/styles/shared/`; new widgets must use those instead of hardcoded one-off palettes.
- CMake explicitly lists production and test sources. Any new source/header and test target must be registered deliberately.
- Existing test coverage includes live-cycle domain tests, NetworkTopology/NetworkMap model tests, and NetworkMapPage UI tests. Extend these tests and add focused tests for new behavior rather than creating a parallel test framework.

These facts imply a **targeted extraction and composition**, not a new application architecture.

## 3. Architectural decision

### 3.1 Keep the existing application layers

Retain the current separation:

- `core/`: value types and deterministic domain rules; no QWidget dependencies.
- `application/`: use-case orchestration, session lifecycle and coordination with existing scan/discovery services.
- `ui/pages/`: page composition and user interaction.
- `ui/widgets/` (or a focused subdirectory): reusable presentation components.
- `resources/styles/shared/`: shared visual styling and theme-token integration.

Do not create empty directories or speculative plugin frameworks. Add a new source boundary only when it owns a real responsibility.

### 3.2 Extract live orchestration from MainWindow

Introduce a focused application-level `LiveMonitoringController` (final name may follow repository naming conventions).

It should own only live-session orchestration state, such as:

- stopped / starting / scanning / waiting / stopping / error state;
- the frozen `ScanRequest` and session configuration;
- interval scheduling and next-cycle countdown;
- completed-cycle count and last successful completion time;
- whether history recording is enabled for the session;
- explicit start/stop and cycle-completion transitions.

It should **not** implement network probing, duplicate `ScanController`, own a second device registry, or directly manipulate widgets.

Use signals/slots or a narrow injected interface to request a scan and receive its result. The existing scan pipeline remains the source of scan reports and observations. Keep one authoritative scan lifecycle; do not let a timer start overlapping scans.

The controller should be independently testable with injected clock/scheduling and scan-request callbacks where practical. Avoid sleeping in tests and avoid tests that depend on a real network.

`MainWindow` remains the composition root: it constructs and connects services/pages, forwards user actions, and coordinates the existing scan pipeline. It should no longer contain the live timer state machine or render live-monitor status text itself.

### 3.3 Use one canonical live data source

- `DeviceInventoryService` remains the canonical current inventory.
- `LiveScanCycle` remains the per-cycle evidence accumulator and absence guard.
- Session metadata belongs to the live-monitoring application controller/model, not to each view.
- The topology graph is a derived projection built from the current inventory plus explicitly available route/association/neighbor evidence.
- List and topology presentations read the same snapshot/session state. Switching views must not restart scans, clear inventory, reset cycle counters, or lose selection.
- Keep live session data separate from historical replay snapshots. History remains a recorded snapshot, not the mutable source for the active session.

Do not add a second `QAbstractItemModel` or inventory abstraction unless a concrete view requirement demonstrates that the existing value/snapshot API is insufficient. If a Qt item model is needed for a list, make it a presentation adapter over the canonical inventory, not a second owner of device data.

### 3.4 Workspace page and view composition

Move live-monitor controls out of the global shell and into a dedicated **Workspace** page.

The Workspace should contain:

1. A compact live-session header: current state, selected interface/scope, start/stop, interval and history preference.
2. A view switcher for the supported live presentations.
3. A presentation area that hosts the selected view.
4. A compact selection/details inspector when a device is selected.
5. Honest empty, starting, scanning, waiting, stopped, partial/error and no-device states.

The first supported view is the router-centered topology visualization. A list/compact inventory view is the next presentation and provides a practical alternative for users who prefer rows over a graph.

Do not add multiple navigation destinations for each visualization. They are views of one Workspace session. Keep the existing Network Map page and its historical/physical mapping features intact; decide the exact navigation relationship during implementation after inspecting the latest navigation and page contracts. Do not rename or repurpose Network Map in a way that removes its current features.

### 3.5 Router-centered topology: separate layout intent from evidence

The initial visualization has a router-centered composition: a known router/gateway is the visual anchor and discovered devices are arranged around it, like a sun. Device-to-router paths may use restrained animation while monitoring is active; a path becomes inactive/broken when the corresponding device is no longer considered currently reachable according to the evidence policy.

There is an important semantic boundary:

- A visual hub-and-spoke layout is a **monitoring visualization**, not proof that every device has a direct physical link to the router.
- Do not insert fabricated router-to-device edges into `TopologyGraph` as if they were observed physical links.
- Keep verified topology evidence (route, Wi-Fi association, LLDP/CDP/FDB, stale, logical) typed and visible in details/legend.
- If a device is only known to belong to the scanned scope, render the hub relationship as a clearly labeled logical monitoring association, not a physical connection.
- Use a router/gateway only when it is resolved from the selected interface's usable default route or other explicitly supported evidence. If it is unknown, show an honest “Gateway not detected” state and use a neutral scope anchor only if the UI clearly labels it as such.
- Multiple usable routes/interfaces must not be collapsed into a made-up single router. Respect the frozen session interface and scope.
- Keep offline/unknown/stale states distinct. A single missed probe, missing cache entry, cancelled scan or partial cycle must not mark a device offline. Reuse the current evidence rules and display uncertainty honestly.
- Offline devices may be hidden or shown according to the agreed control, but their last-known status must not be rewritten as a current observation.

### 3.6 Reuse Graphics View without coupling the domain to it

The current Network Map already uses Qt Graphics View. Reuse its proven interaction and rendering patterns where possible, but keep the new live topology presentation independent from domain discovery logic.

A suitable initial presentation boundary is a small topology view component plus a scene/item implementation, fed by a value snapshot/graph. It should not own timers that trigger scans or perform network I/O.

- Maintain stable item identity by device identity/address and update existing items incrementally.
- Do not clear and rebuild the entire scene for each observation.
- Keep layout deterministic and stable during ordinary updates; only reposition on meaningful graph changes, explicit relayout or scope changes.
- Preserve zoom, pan and selection when data changes.
- Keep edge and node visuals separate from the data model.
- Use lightweight custom graphics items and bounded animations; avoid one animation/timer per device when a shared animation clock or scene-level update is sufficient.
- Pause or reduce animation when the page is hidden, the session is stopped, or the user enables reduced motion.
- Make animation decorative and optional; it must not be the only indication of state.
- Use a legend and accessible text/details so status is not conveyed by color alone.

Do not choose `BspTreeIndex`, `NoIndex`, viewport update mode, OpenGL viewport or a custom renderer by assumption. Benchmark realistic scene sizes and update patterns first. Qt documents that BSP indexing suits mostly static scenes, while `NoIndex` can suit continuously moving/animated scenes; the best choice depends on actual interaction and mutation costs.

## 4. Proposed component responsibilities

Names are illustrative; follow existing naming style and avoid creating a class if an existing one already owns the responsibility.

| Component | Responsibility | Must not own |
|---|---|---|
| `LiveMonitoringController` (`application/`) | Session state, interval, scan request/stop coordination, cycle metadata | Probing, QWidget, duplicate inventory |
| `DeviceInventoryService` (existing) | Canonical validated current device inventory | View-specific layout |
| `LiveScanCycle` (existing core) | Current-cycle evidence and safe missed-device calculation | Timers, UI |
| `NetworkTopology` (existing core) | Evidence-based topology graph construction | Scene coordinates, animation |
| `WorkspacePage` (`ui/pages/`) | Live session shell and view selection | Network probing, device registry |
| `LiveTopologyView` (new UI component if needed) | Router-centered graph presentation and interaction | Session scheduling, network I/O |
| `LiveDeviceListView` (new UI component if needed) | Compact alternate presentation of the same inventory | Independent data ownership |
| `TopologyScene/Node/Edge` (new only if needed) | Incremental graphics rendering and hit testing | Domain evidence decisions |
| `MainWindow` (existing) | Application composition and existing scan-pipeline integration | Live-session state machine |

Potential source placement (not a requirement to create every file):

```text
src/
  application/
    live_monitoring_controller.h
    live_monitoring_controller.cpp
  ui/
    pages/
      workspace_page.h
      workspace_page.cpp
    widgets/
      live_monitoring/
        live_topology_view.h
        live_topology_view.cpp
        live_device_list_view.h
        live_device_list_view.cpp
        topology_scene.h
        topology_scene.cpp
```

Keep the first implementation smaller if a single focused view class is sufficient. Split scene, node and edge types only when that separation improves ownership, testing or reuse.

## 5. Implementation sequence

### Phase A — Reconcile and map current contracts

Before editing code:

- Re-fetch the current `main` tree and inspect commits since the last review.
- Re-read `plans/livemonitor.md`, `docs/architecture.md`, `docs/design-system.md` and this plan.
- Inspect current MainWindow live-monitor code, NetworkMapPage, NetworkTopology, DeviceInventoryService, LiveScanCycle, navigation, translations and CMake registration.
- Identify changes made by the stability contributor. Do not reset, overwrite or duplicate them.
- Write down the exact signals/value contracts between scan completion, observations, inventory publication and Workspace rendering.

### Phase B — Extract session orchestration

- Add and test the application controller.
- Move timer/state/countdown/session configuration out of MainWindow.
- Keep the existing ScanController and DiscoveryService pipeline.
- Ensure start/stop, failure, cancellation, interface loss, invalid target and window shutdown transitions are explicit.
- Preserve current history behavior and the rule that only valid completed cycles count as completed.
- Keep the current global live panel until Workspace is ready; avoid an intermediate broken UI.

### Phase C — Introduce Workspace

- Add the Workspace page and navigation entry through existing navigation abstractions.
- Move session controls into the page.
- Connect Workspace actions to the application controller through signals/slots.
- Ensure navigation between Workspace, Devices and Network Map does not stop or restart the live session.
- Preserve device selection synchronization and navigation to device details.
- Remove the old global live panel only after the new Workspace controls cover its behavior.

### Phase D — Build the router-centered view

- Reuse `NetworkTopology` and its evidence semantics; extend the core model only for a demonstrated missing data contract.
- Resolve gateway identity from the frozen selected-interface route context; represent unknown/multiple gateways honestly.
- Build a stable radial/hub-and-spoke layout as a presentation projection, not as fabricated physical topology.
- Add incremental node/edge updates, selection, hover/focus details, zoom/pan and fit-to-view.
- Add connection state transitions and optional restrained animation.
- Add show/hide controls for offline/unknown devices with clear status semantics.
- Keep the existing Network Map features and physical-map/replay behavior unaffected.

### Phase E — Add the alternate list view and shared interactions

- Render the same inventory/session snapshot as a compact list.
- Keep selection synchronized between list and topology.
- Preserve search/filter state where it is meaningful across views.
- Switching views must not trigger a scan, reset history, or alter evidence.
- Add a truthful details inspector for the selected device and evidence.

### Phase F — Visual refinement and accessibility

- Apply existing design tokens and QSS modules; no ad-hoc color literals for theme roles.
- Follow the Dark Gold / Light Gold palette and spacing/typography rules.
- Provide keyboard navigation, visible focus, accessible names, readable status labels and non-color state cues.
- Respect font scaling and minimum window size.
- Support reduced/disabled animation and avoid motion that obscures state.
- Provide deliberate loading, empty, no-gateway, no-device, stopped and error states.
- Ensure all user-facing strings use the translation system and update correctly when language changes.

### Phase G — Integration and handoff

- Reconcile with the stability contributor's latest changes before final integration.
- Run focused new tests, existing live-cycle/topology/map UI tests, then the repository's full configured build and CTest suite when the shared branch is ready.
- Do not claim platform validation that was not actually performed.
- Update architecture/design documentation only for architecture or UX decisions that have actually shipped.
- Record any deferred behavior explicitly; do not ship dead controls or fabricated data.

## 6. Testing strategy

Add deterministic tests at each boundary:

**Application controller**
- start/stop transitions and invalid duplicate starts;
- frozen session scope/interface/configuration;
- interval scheduling and countdown state;
- completed, partial, failed and cancelled cycles;
- interface disappearance and controller shutdown;
- no overlapping scan requests;
- history preference and completed-cycle metadata;
- timer behavior tested without wall-clock sleeps where practical.

**Domain/topology**
- known, unknown and multiple gateway routes;
- selected-interface/scope filtering;
- typed evidence remains typed;
- logical monitoring spokes never become physical evidence;
- stale and missing evidence remain distinguishable;
- incomplete/cancelled scans do not establish absence.

**Workspace and views**
- view switching preserves session state and inventory;
- navigation away/back does not restart monitoring;
- selection synchronization with Devices and Network Map;
- incremental updates preserve item identity, zoom, pan and selection;
- device add/update/disconnect/reconnect transitions;
- no-gateway, empty, hidden-offline and error states;
- keyboard accessibility and translation refresh.

**Rendering/performance**
- test representative device counts and burst updates;
- measure update latency and frame/render behavior on a real Qt build;
- verify bounded memory and no per-observation full-scene rebuild;
- validate behavior with animations disabled and the page hidden.

Use the existing Qt Test/CTest conventions and offscreen UI tests where applicable. A screenshot/manual acceptance pass is still required for the visual quality and real interaction of the Graphics View scene.

## 7. Performance and implementation quality rules

- Prefer incremental updates and coalesced UI refreshes over one repaint per observation.
- Never perform network I/O, blocking waits or expensive topology discovery inside paint/event handlers.
- Keep all QWidget, QGraphicsScene and Qt item-model mutations on the GUI thread. Background results must cross into the GUI thread through queued delivery/value snapshots.
- Bound animation frequency and update work; animation must not compete with scanning or freeze the UI.
- Keep device identity and scene-item identity stable across DHCP/IP changes where a reliable identity is available; fall back safely when it is not.
- Avoid raw owning pointers and unclear QObject lifetimes; use Qt parent ownership or explicit RAII consistently.
- Keep domain code independent from Qt Widgets and presentation classes.
- Avoid overengineering: no generic visualization plugin API, global event bus, new persistence layer or second inventory unless a concrete requirement proves it necessary.
- Keep warnings enabled and fix warnings introduced by this work.
- Keep source files focused; do not let MainWindow become the feature implementation again.

## 8. Collaboration and change boundaries

The stability contributor may modify overlapping files such as MainWindow, scan orchestration, inventory, scanner or tests.

- Always inspect the latest branch before each implementation phase and before pushing changes.
- Prefer a dedicated feature branch for this workstream if concurrent development is active. Integrate through small commits/PRs rather than racing direct edits to `main`.
- Agree on ownership of shared files before editing them. In particular, coordinate MainWindow and scan-completion integration.
- Do not revert, force-push over, or rewrite the other contributor's commits.
- If a stability change alters an interface, adapt to the new interface and update this plan only when the architecture decision genuinely changes.
- Keep changes scoped to Workspace/live presentation. Report unrelated stability defects to the owner instead of fixing them opportunistically.

## 9. Definition of done

This workstream is complete when:

- Live monitoring is controlled from Workspace, not from a global shell panel.
- The application-level session controller owns live-session orchestration; MainWindow is reduced to composition/integration.
- The existing scan and inventory pipeline remains authoritative.
- Router-centered topology is the first visualization, with honest gateway/evidence semantics.
- At least one alternate view consumes the same live session/inventory without resetting it.
- View switching and navigation preserve session state, selection and viewport state where appropriate.
- Topology updates are incremental, stable and responsive.
- Offline/unknown/stale states are evidence-based and never inferred from a single missed response.
- Existing Network Map, history/replay, physical-map and device-detail behavior remains intact.
- Themes, translations, accessibility and reduced-motion behavior are integrated.
- Focused tests and relevant existing tests pass; actual build/test results are recorded truthfully.
- Documentation describes the shipped architecture and does not confuse planned work with implemented behavior.

## 10. Technical references

Use official Qt documentation as implementation guidance, while keeping the project's declared Qt 6.4 minimum in mind and verifying API availability against the actual build target:

- [Qt Graphics View Framework](https://doc.qt.io/qt-6/graphicsview.html) — scene/view/item separation.
- [QGraphicsScene](https://doc.qt.io/qt-6/qgraphicsscene.html) — scene ownership, indexing and dynamic-scene trade-offs. BSP indexing is generally better for mostly static scenes; `NoIndex` may be better when items move frequently. Benchmark rather than guessing.
- [QGraphicsView](https://doc.qt.io/qt-6/qgraphicsview.html) — viewport update strategies and rendering behavior.
- [QAbstractItemModel](https://doc.qt.io/qt-6/qabstractitemmodel.html) — model/view integration and GUI-thread constraints.
- [Qt Model/View Programming](https://doc.qt.io/qt-6/model-view-programming.html) — keeping data ownership separate from multiple presentations.
- [Qt Signals & Slots](https://doc.qt.io/qt-6/signalsandslots.html) — queued delivery and decoupled component communication.

The project documents remain authoritative for LeoRadar-specific product decisions. Qt documentation informs implementation details; it does not override the product's evidence, privacy, scope or architecture constraints.
