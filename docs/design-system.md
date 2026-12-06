# LeoRadar UI Design System

> Status: Approved product direction; implementation is incremental. A documented or planned element is not considered implemented until it exists and is tested in the application.

## Product character

LeoRadar is a focused desktop network-discovery tool: technical enough for administrators, approachable enough for home-network users. Its interface takes workflow inspiration from Angry IP Scanner (scan flexibility and dense results), Fing (clear overview and device identity), and Zenmap (repeatable analysis and technical detail). It must not copy their branding or layouts.

## Visual language

- YoungLion Dark Gold uses an obsidian canvas and warm layered surfaces. Light Gold uses a cream canvas and deeper gold for action contrast.
- Quiet layered surfaces, restrained borders, clear hierarchy; no excessive glow, gradients, neon or decorative clutter.
- Use consistent navigation icons, compact scan controls, restrained metric accents, and a clear scan-context card on Overview.
- Give inputs, tables, scrollbars, tooltips and disabled/focus/hover states the same visual treatment.
- Native Qt 6 Widgets behavior, keyboard focus, accessible labels and platform-aware sizing. Keep the shell usable from a 900 × 600 logical-pixel window upward; allow dense tables to scroll horizontally rather than forcing columns to clip.
- Status is never communicated by color alone: pair colors with text/icons.
- Use a consistent 4 px base spacing rhythm (most gaps 8–16 px), 8–14 px corner radii and thin low-contrast separators.
- Use the system UI font and establish hierarchy with heading size and weight. The shipped interface copy is Turkish; technical protocol and field names may remain conventional (IPv4, ICMP, MAC).

### Color tokens

| Role | Dark Gold | Light Gold |
|---|---|---|
| Canvas | #100E0C | #F9F4E8 |
| Sidebar | #191612 | #F1EADD |
| Surface | #211D17 | #FFFEFA |
| Raised surface | #2B251C | #FFFEFA |
| Border | #494033 | #DBD0BE |
| Primary action | #D4AF37 | #765313 |
| Keyboard focus | #F4D77E | #765313 |
| Primary text | #F9F4E8 | #252019 |
| Secondary text | #C9BCA8 | #625444 |
| Online status | #8CCBA4 | #286344 |

These are design tokens, not permission to hardcode unrelated colors in individual widgets. Centralize future refinements in the application style layer. Gold is reserved for primary actions, selected states and keyboard focus; status colors remain distinct.

## Application shell

The application UI uses Turkish consistently for navigation, page titles, actions, table headings and status messages. Keep protocol names and standard network terminology (IPv4, ICMP, MAC) unchanged where translating them would reduce clarity.

The target desktop window has five persistent regions:

1. **Sidebar:** LeoRadar mark/name and navigation: Overview, Devices, Network Map, Scanner, History, Settings and Workspace. Active page is visibly selected.
2. **Top bar:** Current page title/context, active network adapter selector, refresh-adapters action and primary scan controls when relevant.
3. **Main workspace:** One page at a time, with consistent page title, short explanation and aligned content grid.
4. **Context panel:** Device details on Devices; scan context on Scanner. It must not fabricate unavailable information.
5. **Status footer:** Scan lifecycle, progress/indeterminate activity, discovered count and concise warnings.

Navigation must be real. Unimplemented pages may show an explicit “In development” state, but must not display fake metrics or dead controls.

## Page specifications

### Overview
- Four compact KPI cards: Discovered devices, Online devices, Unknown devices, Open ports.
- Values come only from current/selected scan data. Unknown counts ARP-cache mappings without positive liveness evidence; Open ports remain unavailable until TCP discovery exists. Never use sample values.
- A prominent Quick Scan action and selected adapter context.
- Recent discoveries and last scan summary once persistence exists.
- Empty state explains how to select an adapter and begin the first scan.

### Devices
- Search across IP, hostname, MAC and vendor; combine it with the status filter without losing multi-column search.
- Status filters reflect only states the scanner can currently prove: All, Online and Unknown. Unknown is used for a MAC mapping without positive liveness evidence; do not expose Offline until reliable evidence is collected.
- Show separate empty states for a network with no discovered devices and a filter/search with no matching rows.
- The device table and details panel are user-resizable; preserve a useful table width at the minimum supported window size.
- Hide the details panel when there are no visible results, select the first visible device when appropriate, and provide a direct copy-IP action.
- Sortable table columns in this order: Status, IP Address, Hostname, MAC Address, Vendor, Latency, Open Ports, Services.
- Live rows update in place as discovery modules report new evidence.
- Missing/unqueried values display an em dash and are distinguishable from negative results.
- Selecting a row opens a right-hand details panel with Overview, Connectivity, Ports, Services and History sections. Sections whose data is not yet collected must say so explicitly.
- Column visibility is user-controlled through the **Sütunlar** menu, with a one-click reset to show all fields.
- CSV export writes the currently filtered rows and visible columns as UTF-8, using an atomic save; export is disabled when there are no visible results.
- Right-clicking a device row offers copy actions for its IP, hostname or complete row.
- Persisting column visibility and other view preferences across launches remains a later enhancement.

### Network Map
- Show discovered nodes and a clearly identified gateway only when gateway data is known.
- Device selection is synchronized with Devices.
- Describe discovered relationships only; never imply physical topology without evidence.
- Implement after the common device model and selection behavior are stable.

### Workspace

- Live-session start/stop, scan interval and history preference belong inside Workspace rather than a separate global live-monitor panel.
- Show the active session state, frozen scan scope/interface, completed-cycle count and last successful completion time.
- Offer topology and compact device-list presentations of the same live inventory; switching views must not reset the session or selection.
- The topology center must identify a verified gateway or clearly say that only a neutral scope anchor is available. Logical monitoring spokes must never be presented as proven physical links.
- Device reachability must use honest text labels as well as palette differences. A single missed probe is not an offline verdict.
- Keep animation optional and restrained. Preserve pan/zoom and selection through ordinary inventory updates.

### Scanner
- Select an active IPv4 adapter (Wi-Fi, Ethernet, VPN/virtual adapters where usable).
- The target field follows the selected adapter by default and supports a manual IPv4 CIDR override (/20–/30).
- The response timeout is adjustable from 100 to 10,000 ms (default 1,000 ms); the UI explains the speed/coverage trade-off.
- The “Etkin adaptörün ağını kullan” action restores the selected adapter's detected network.
- One-click Quick Scan is implemented. A formal profile model plus Full, Port and Custom profiles remain future work. Each profile must disclose enabled methods, target and expected impact before it is exposed.
- Start/Stop, honest progress, elapsed time, discovered count, warnings and cancellation.
- No root/admin requirement for basic scanning where the platform allows it.

### History
- List completed, partial, cancelled and failed scans with time, target, profile and result count.
- Reopen a snapshot and compare scans only after local persistence is implemented.
- Retention and deletion remain user-controlled.

### Settings
- Default adapter/profile, timeout and bounded concurrency.
- Appearance offers Dark Gold by default, Light Gold and System. Export defaults and history retention are planned.
- Advanced permissions, dependencies, privacy and About information.
- Every setting must affect behavior; do not ship decorative controls.

## Interaction and responsive behavior

- Primary action is visually strongest; secondary actions are quiet.
- Buttons, fields and table rows have hover, pressed, disabled and keyboard-focus states.
- Search and status filtering are composable and update the visible/total result count immediately.
- During a scan, the primary action clearly changes state and the stop action remains available.
- Tooltips explain technical terms briefly.
- Long IP/hostname/MAC values must elide safely and remain copyable.
- Empty, loading, scanning, stopped, partial, failed and no-results states are designed explicitly.
- At narrower widths, the details panel may collapse below the table; navigation remains usable.
- Minimum supported window size must be validated rather than guessed.

## Data integrity and accessibility

- No placeholder/demo network values in production.
- Distinguish “not queried”, “not found”, “filtered” and “unreachable”.
- Use text labels with status colors and maintain WCAG AA contrast targets where practical.
- Respect OS font scaling and keyboard navigation (F5 refreshes adapters, Ctrl+F focuses device search, Ctrl+Enter starts Quick Scan).
- Use native Qt standard icons where possible instead of glyphs that may render inconsistently across fonts.
- Before the first scan, metric values are unavailable (—), not misleading zeroes; after a scan, show measured values only.
- UI updates happen only on the GUI thread; discovery work never blocks it.

## Implementation gates

A page is complete only when:
1. It is connected to real application/domain data.
2. Loading, empty, error and normal states are handled.
3. Interactive controls work and are keyboard reachable.
4. Relevant unit/UI tests pass.
5. Linux CI builds it; other platform builds remain green.
6. Documentation and screenshots match the shipped interface.


## Current implementation

- Both themes share the four QSS modules under `resources/styles/shared/` and the embedded control glyphs in `resources/leoradar.qrc`.
- `DesignTokens::styleSheet()` resolves semantic placeholders such as `@SURFACE@` and `@FOCUS@` for the selected palette. Keep global palette changes in the token table and group selectors by module.
- `ThemeManager` applies the stylesheet at application scope and stores the appearance choice separately from the resolved palette. System follows Qt’s platform color scheme, with the native window palette as a fallback.
- `ui-design-token-tests` checks theme resource loading, primary disabled styling and preference persistence. The UI model tests cover numeric IPv4 sorting, status filtering and case-insensitive search.
- The device details panel uses five explicit tabs: Overview, Connectivity, Ports, Services and History. Unimplemented discovery areas display a truthful not-yet-scanned state instead of fabricated values.

#### Map workspace refinement

Default to the canvas with one primary scan action, inline search and measured layer selector. Advanced filters and historical playback are disclosed on demand; closed history returns to live. Active filters remain visibly counted. Secondary export/reset/help actions belong in the overflow menu. Keep the legend conditional on active measurements; hide unimplemented layers. Compact cards show identity, status and metric, with a scrollable selection inspector for full details. Reflow into two to four columns based on map width; preserve selection and zoom on ordinary observation updates.

## Live monitoring workspace

The session toolbar keeps target selection and start/stop together, with a separate visible session status, round count and completion time. At narrower widths, configuration and view controls wrap into separate layout rows based on actual translated size hints. The device summary wraps rather than eliding; list mode hides topology-only animation/fit controls. The inspector scrolls long device metadata. YoungLionAssets icons are embedded as DPI-aware SVG-derived pixmaps; see [asset provenance](younglion-assets.md).

## Motion system

Page and workspace view switches use short paint-only slide/fade transitions with a bounded outgoing snapshot; button presses receive a short highlight. Live topology uses a decorative rotating radar sweep, a breathing ring, transient device discovery/reachability halos and moving connection dashes. Effects are not packet measurements. Detailed edge/node motion is limited to 160 nodes; larger graphs retain only the 10 FPS central radar. Hidden or stopped views stop their timer. Settings → Reduce motion disables transitions, interaction effects and topology motion.

The live session shows a slim animated progress track. The scan fraction uses actual completed/total targets, indeterminate motion is used only before a total is available, and waiting mode uses the configured interval and controller countdown. The exact counts remain visible as text. Overview metric changes, completed rounds and newly opened inspectors receive coalesced short feedback; repeated inventory updates do not restart an effect on every event.

## Topology visualization modes

The Live Monitoring visualization dialog is available from the view toolbar or Settings. Classic is the initial preference; Radar Pulse adds rings and sweep, Neural Mesh uses curved logical spokes and a decorative grid, Aurora Depth adds layered gradients and wave bands. All share the same device circles, icons, labels and selection state. Reachability is encoded by both border style and the status dot; no decorative effect represents actual traffic or cabling. The orbit, particles, glow, animated links, speed (25–200%), intensity (0–100%), adaptive budget and FPS limit (30/60/120/144) are stored locally. Classic, reduced motion, hidden or stopped views do not run continuous animations. Detailed effects are limited to 160 nodes in adaptive mode, with an absolute 320-node cap otherwise; larger networks use a 10 FPS background. FPS is a timer target, not a guarantee. Optional OpenGL viewport support uses Qt's OpenGLWidgets module when present, with a context probe and CPU fallback when initialization fails. Automatic stays on CPU until real desktop testing establishes a safe default; explicit OpenGL is experimental and does not yet include custom GLSL/bloom shaders. Build with `-DLEORADAR_OPENGL_VIEWPORT=OFF` for CPU-only builds.

### Adaptive frame pacing and enhanced Radar Pulse

FPS defaults to Automatic (display and load). The display refresh rate is rechecked once per second while animating, including when the window moves between monitors; manual limits cannot exceed the display ceiling (240 FPS absolute maximum). A conservative 60 FPS start rises after three low-load samples and drops after two overloaded samples using scene-update time, paint submission time and timer cadence. These are CPU-side measurements, not GPU utilization or presented frames; the dialog labels the value as an animation target. Large graphs remain capped at 10 FPS. Explicit manual limits can disable load adaptation, but retain screen and graph ceilings. The legacy 60 FPS default migrates to Automatic unless saved again under the new policy. Integer timer intervals round upward to avoid overshooting the limit.

All styles use a brighter palette-relative canvas, higher-contrast node outlines and readable labels. Radar Pulse extends its sweep to the populated device orbits (bounded at 660 scene units), adds concentric ticks, orbit tracks, a bright leading beam, two expanding waves and luminous link cores. Effects honor intensity, glow, animation and reduced-motion controls; static outlines remain legible even with effects disabled. Layout radius is not physical distance, and animated paths are not measured traffic.

### Neural Mesh — second visualization iteration

Neural Mesh uses a bounded decorative hexagonal lattice, a segmented hub ring and two smooth cubic bends per logical device spoke. Each spoke has one actual endpoint pair; the background lattice is not topology evidence. Reachable spokes use a continuous bright core, with short luminous traveling trails and optional particles. Unverified spokes remain dashed and have no traveling effects. Shared device interiors and all settings are preserved. The renderer caches 33 path samples per link and uses the stable local path and an item rotation for orbit motion. Rich secondary trails are limited to 48 devices and an animation target of at least 45 FPS; the existing large-graph limits remain in force. Repeated snapshots reuse unchanged labels, icon classifications and styling; hub icons, orbit radii and link paths are reused. No new shader or GPU performance claim is made. Motion and glow switches still control their respective effects.

Icon rasterizations are shared through Qt's bounded QPixmapCache instead of decoding identical SVGs per device. The frame pacer uses the slower of timer and paint cadence to account for coalesced updates. Neural Mesh omits its decorative lattice at low zoom where it would alias, and avoids redundant dash updates on continuous spokes.
