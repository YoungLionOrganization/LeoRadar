# LeoRadar UI Design System

> Status: Approved product direction; implementation is incremental. A documented or planned element is not considered implemented until it exists and is tested in the application.

## Product character

LeoRadar is a focused desktop network-discovery tool: technical enough for administrators, approachable enough for home-network users. Its interface takes workflow inspiration from Angry IP Scanner (scan flexibility and dense results), Fing (clear overview and device identity), and Zenmap (repeatable analysis and technical detail). It must not copy their branding or layouts.

## Visual language

- Dark charcoal foundation with restrained antique-gold and champagne-gold action accents.
- Quiet layered surfaces, restrained borders, clear hierarchy; no excessive glow, gradients, neon or decorative clutter.
- Use consistent navigation icons, compact scan controls, restrained metric accents, and a clear scan-context card on Overview.
- Give inputs, tables, scrollbars, tooltips and disabled/focus/hover states the same visual treatment.
- Native Qt 6 Widgets behavior, keyboard focus, accessible labels and platform-aware sizing. Keep the shell usable from a 900 × 600 logical-pixel window upward; allow dense tables to scroll horizontally rather than forcing columns to clip.
- Status is never communicated by color alone: pair colors with text/icons.
- Use a consistent 4 px base spacing rhythm (most gaps 8–16 px), 8–14 px corner radii and thin low-contrast separators.
- Prefer Inter when installed, with Noto Sans and system sans-serif fallbacks. The shipped interface copy is Turkish; technical protocol and field names may remain conventional (IPv4, ICMP, MAC).

### Color tokens

| Token | Value | Purpose |
|---|---|---|
| Background | #0B0C0A | Main application canvas |
| Sidebar | #11110D | Navigation rail |
| Surface | #1D1A12 | Cards and metric cards |
| Surface elevated | #252014 | Hover, popup and tooltip surfaces |
| Border | #3B321F | Separators and outlines |
| Primary | #A87922 | Main actions and active navigation |
| Accent | #F0C96A | Active scan and focus accent |
| Text primary | #E9E1CF | Main text |
| Text secondary | #D0C4A6 | Supporting text |
| Success | #79B98B | Online/success |
| Warning | #E0B653 | Partial/uncertain |
| Error | #E18478 | Failure/error |

These are design tokens, not permission to hardcode unrelated colors in individual widgets. Centralize future refinements in the application style layer. Gold is reserved for primary actions, selected states and keyboard focus; status colors remain distinct.

## Application shell

The application UI uses Turkish consistently for navigation, page titles, actions, table headings and status messages. Keep protocol names and standard network terminology (IPv4, ICMP, MAC) unchanged where translating them would reduce clarity.

The target desktop window has five persistent regions:

1. **Sidebar:** LeoRadar mark/name and navigation: Overview, Devices, Network Map, Scanner, History, Settings. Active page is visibly selected.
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
- Theme (Dark Gold is the initial supported theme), export defaults and history retention.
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

- The Dark Gold Qt Widgets theme is split into focused QSS modules under `resources/styles/dark/` (`base.qss`, `navigation.qss`, `controls.qss`, `data-views.qss`) and embedded by `resources/leoradar.qrc`. `DesignTokens::styleSheet()` loads them in a deterministic order and resolves shared palette/typography/spacing tokens once.
- `src/ui/theme/ThemeManager` applies the stylesheet at `QApplication` scope, persists the theme ID with `QSettings`, and falls back to the only implemented theme (Dark Gold) for unknown IDs. The main window no longer owns a separate stylesheet. A theme picker is deliberately postponed until another complete theme is available.
- `DesignTokens::styleSheet()` loads the embedded resource and resolves the centralized `@COLOR_XX@`, `@PX_XX@` and `@FONT_FAMILY@` placeholders from `src/ui/design_tokens.cpp`.
- Global theme values belong in the token map and the relevant QSS module together. Keep selectors grouped by responsibility; do not add page-specific styles to the global base module. Avoid introducing raw palette, font-family or scale values in page-specific widgets.
- `ui-design-token-tests` verifies that the resource loads and all known token families are resolved. The UI model test target separately covers numeric IPv4 sorting, status filtering and case-insensitive search.
- The device details panel uses five explicit tabs: Overview, Connectivity, Ports, Services and History. Unimplemented discovery areas display a truthful not-yet-scanned state instead of fabricated values.
