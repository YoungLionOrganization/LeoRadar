# LeoRadar

**LeoRadar** is a cross-platform desktop application for discovering devices on your local IPv4 network. It is developed by YoungLionOrganization with C++20 and Qt 6.

> Current status: **v0.1.0**. This is an early public preview, not a production-grade security-monitoring product. See [installation instructions](docs/installation.md), [release notes](releases/notes/v0.1.0.md) and [release checklist](docs/release-checklist.md).

## Features

- Detect active, non-loopback IPv4 network adapters and let the user choose a supported Wi-Fi, Ethernet or virtual adapter. The initial scanner accepts `/20` through `/30` subnets.
- Start scanning the selected adapter's local IPv4 network with one click; the subnet is calculated automatically.
- Discover responding hosts using ICMP echo requests.
- Enrich discovered devices with MAC addresses from the operating system's existing IPv4 neighbor cache when available (Linux rtnetlink, Windows IP Helper, macOS route table).
- Resolve hostnames where reverse DNS is available. Optional mDNS/SSDP discovery queries the selected local IPv4 network, with bounded response collection; it does not fetch UPnP device-description URLs.
- Optional Linux active ARP fallback for hosts that do not answer ICMP (requires suitable CAP_NET_RAW privileges). A failure is reported without disabling the remaining ICMP scan.
- Resolve manufacturers from locally available IEEE MA-L OUI data; locally administered and multicast MACs are not assigned manufacturers. The database is not bundled.
- Run probes concurrently with a fixed-size worker pool (up to 32 workers) instead of queuing one task per address.
- Show truthful target-completion progress while the scan runs, including partial progress when cancelled.
- Stop active ping subprocesses promptly when a scan is cancelled.
- Validate CIDR targets, address classes, prefix lengths and timeout bounds before probing.
- Detect a missing `ping` runtime dependency before starting a scan on Linux/macOS; Windows uses its native ICMP API.
- Return structured scan reports that distinguish cancellation and execution errors from hosts that simply do not respond.
- Cancel an active scan.
- Modern dark Qt Widgets dashboard with a persistent sidebar, adapter selector, overview metrics, searchable device table and contextual device details.
- Overview, Devices, Network Map, Scanner, History and Settings navigation.
- Interactive logical network map with live device observations, address-group and status filters, search, zoom/pan, selection, device navigation, and viewport PNG export.

## Scan History

The History page stores the latest 50 completed, cancelled or failed scan attempts on the local device, under Qt's application-local data directory in `scan-history.json`. Records include the canonical CIDR, selected adapter (when applicable), scan parameters, UTC start time, duration, progress, errors and device observations at scan completion. Reverse-DNS callbacks received later may enrich the live inventory but do not change the saved snapshot.

Search by target, adapter or device identity; filter by completion state; inspect the selected snapshot; compare with the previous scan of the same target and adapter; export JSON or delete records with confirmation. The History page comparison uses IP addresses, not permanent device identity; the device inspector and Time Machine additionally match usable MAC addresses when available. a missing observation does not establish that a device disconnected. Timing differences can count as changes.

The file uses a versioned JSON schema and atomic replacement, with a 64 MiB size ceiling. An unreadable or unsupported file is not silently overwritten. History is local and not encrypted; device identifiers may be sensitive. The current version is intended for one running instance per user; concurrent writers are not coordinated.

## Network Map

The map prioritizes the canvas. Search and measured layers remain in the toolbar; status and address-group filters open on demand with an active-filter count and reset action. PNG export, view reset and map semantics are under the more-options menu. Device cards use two to four columns according to available width. Selecting a device opens a compact scrollable inspector; close it to recover canvas space.

Open **Network Map** and start a scan (or open the map after scanning). The displayed scope belongs to the last successfully started scan, not to subsequently edited target controls. Hosts are sorted by IPv4 address and grouped by address: scans larger than /24 are visually partitioned into /24 groups; smaller scans retain their actual requested prefix.

- Search by IP, hostname, MAC or vendor; filter by reachability and address group.
- Use the mouse wheel or zoom buttons, drag the canvas, fit the map or reset the view. With the canvas focused, N/P selects the next/previous visible device, Enter opens its details, +/- zooms and 0 fits the map. Enter in the search field selects the first match.
- Dashed lines indicate address-group membership only, never physical device links.
- Select a device for its metadata; copy its IP or open its row in Devices.
- Save the current visible viewport as a PNG. It may contain private network identifiers; share only when appropriate.
- A discovered address matching a local interface is labeled as this device. Unconfirmed reachability is **Unknown**, not Offline.

The standard map is a logical discovery map, not a physical topology or routing graph. Address grouping is not evidence of switches, links, actual subnet boundaries, gateway identity or internet connectivity. No synthetic devices or guessed gateway nodes are created.


### Intelligent Network Topology (experimental)

Choose **Intelligent network topology** in the map-mode selector. The graph separates
infrastructure nodes, devices with observed relationships, and devices with only
logical subnet membership. All device cards retain the normal thumbnails and inspector.

- Linux default gateways come from the kernel's IPv4 route table, restricted to the
  selected interface and subnet. A route edge describes the local host, not every
  device's gateway; policy routing and other route tables are not fully represented.
- Wi-Fi relationships come from actual local BSSID and authorized router station
  measurements. AP interface names are not silently merged with BSSID or gateway MACs.
- When `lldpcli` is installed and its running daemon is readable, LeoRadar reads
  local LLDP/CDP neighbor records without configuring the daemon. Ambiguous repeated
  key-value records are discarded. Unscanned neighbors can appear as separate
  infrastructure nodes. This is local-interface discovery, not a network-wide scan.
- Solid edges denote observed relationships (including logical local routing);
  dashed gray edges mean subnet membership, dashed amber edges mean switch FDB
  forwarding observations rather than guaranteed direct physical links. Dotted gray
  edges are stale imported observations. On large networks, select a device to
  reveal its edges instead of drawing all edges simultaneously.
- No present-day topology data is used in Time Machine: historic scans currently
  only contain logical address membership.

Optional trusted controller integrations can atomically write
`physical-map/topology.json` in the application data directory. Example schema
(illustrative only; use actual observed MACs and timestamp):

```json
{
  "schema": 1,
  "scope": "192.168.1.0/24",
  "measuredUtc": "<ISO-8601 UTC timestamp>",
  "links": [
    {
      "fromMac": "aa:bb:cc:11:22:33",
      "toMac": "aa:bb:cc:11:22:44",
      "type": "lldp",
      "port": "eth1",
      "vlan": 10
    }
  ]
}
```

Accepted types: `lldp`, `cdp`, `fdb`. Only unique scanned MACs in the current
scope are matched; VLAN and port are supplied metadata. Records over two minutes
old are stale and over one hour old are discarded. Direct SNMPv3 polling and
vendor-specific switch management APIs are not bundled. The application never
guesses management credentials or claims that a subnet or an ICMP response reveals
physical cabling. No additional mandatory dependency is introduced.

### Physical Location Map (experimental)

Select **Physical location** in the map-mode selector. Add named floors (up to 32),
then use the floor options menu to import a local PNG or JPEG floor plan, or SVG
when supported by the installed Qt image-format plugin. A blank grid is available
without an image. Imported plans are copied as PNG into application-local storage;
images are limited to 20 MiB input and rasterized/downscaled to at most 4096 pixels
per dimension. Drag a device card from the unplaced tray onto the current plan,
or drag an existing marker to a new position. Use the selected-device inspector
to give a room name or remove the placement. Selecting a different floor lets you
move a device to that floor. Floor deletion requires confirmation.

Positions are manual annotations stored as normalized coordinates, keyed by valid
MAC addresses, not DHCP addresses. A single local layout is shared across scans;
use it only for the physical site it describes. Devices without a usable MAC or
with ambiguous multiple-IP observations are shown in the tray and cannot be
persistently placed. The layout is stored in `physical-map/layout.json` under the
application data directory, alongside copied floor-plan images. Metadata updates
are atomic; invalid stored metadata is protected against overwrites.

Ordinary LAN scans do not provide physical coordinates. The map does not infer
rooms from IP addresses, latency, or hostname. A manually placed mobile device may
have moved since the user last annotated it. Time Machine shows historical device
observations but does not apply current physical annotations to old snapshots.
**Automatic location:** while the live physical view is open, LeoRadar refreshes
local Wi-Fi peer RSSI on Linux using read-only `iw dev <interface> station dump`
when the command and driver permit it. A managed Wi-Fi client generally sees
only its AP, not the other wireless clients. RSSI is shown only for matching
MACs; a single signal is never converted to a coordinate.

For automatic coordinates, a trusted local hardware/controller adapter can
atomically publish `physical-map/ranging.json` alongside `layout.json`.
LeoRadar reads it every five seconds. The feed describes one floor, its actual
width and height in meters, known anchor coordinates and simultaneous per-MAC
range observations. At least three distinct, non-collinear anchors are required.
Calibrated RSSI can also be supplied per observation instead of a range; no
default path-loss calibration is assumed. Out-of-bounds estimates, stale data
(older than 30 seconds), duplicate anchor observations and inconsistent ranges
(RMS residual above 3 m) are rejected. The residual is a fit diagnostic, not
a guaranteed position error. Manual placements override estimates and estimates
are not written into the persistent layout or replay history.

Example feed schema (illustrative synthetic test data only; replace the UUID,
timestamp, geometry and measurements with real provider data):

```json
{
  "schema": 1,
  "floor": "<existing floor UUID from layout.json>",
  "measuredUtc": "<current ISO-8601 UTC timestamp>",
  "widthMeters": 10,
  "heightMeters": 10,
  "anchors": [
    {"id":"a","xMeters":0,"yMeters":0},
    {"id":"b","xMeters":10,"yMeters":0},
    {"id":"c","xMeters":0,"yMeters":10}
  ],
  "observations": [
    {"mac":"aa:bb:cc:11:22:33","anchor":"a","distanceMeters":5},
    {"mac":"aa:bb:cc:11:22:33","anchor":"b","distanceMeters":8.06225775},
    {"mac":"aa:bb:cc:11:22:33","anchor":"c","distanceMeters":6.70820393}
  ]
}
```

Alternatively, a calibrated RSSI observation has `rssiDbm`,
`referenceDbmAt1m` and `pathLossExponent` rather than `distanceMeters`.
These values must come from an actual measurement and calibration. Wi-Fi RTT, BLE, UWB and GPS drivers are not bundled.
Windows and macOS can consume the same local ranging feed; the direct `iw`
collector is Linux-only. No measurements or floor plans are uploaded.

#### Automatic router measurements and partial locations

In the live Physical location view, open the floor options menu and select
**Router measurement source**. Enter an authorized Linux/OpenWrt SSH address
(`user@host`) for a router that exposes `iw` station information. Establish
key-based SSH access and verify the server host key first. LeoRadar polls the
AP interfaces with a fixed read-only command. It supports `hostapd get_clients` via `ubus`, `iw station dump`, and the OpenWrt `iwinfo assoclist` RPC fallback for interfaces identified as APs. The selected access-point interface and available RSSI are displayed, even if coordinates cannot be calculated. It never requests passwords,
accepts unknown host keys, changes router settings or automatically logs in to
discovered devices. Leave the address empty to disable polling. Use **Measurement status** to see discovered devices, valid MACs, matched measurements, coordinate counts, missing measurement files and local/router query failures. Local Linux Wi-Fi link queries also identify the actual BSSID of the local host and its signal, not the gateway's assumed MAC. A single AP
provides client association and RSSI, not a precise location or proof of room.

For several authorized APs, copy
[`docs/location-collector.example.json`](docs/location-collector.example.json),
configure actual floor dimensions, anchor coordinates, SSH targets/interfaces
(or omit SSH for a local AP), and run:

```bash
python3 tools/location_collect.py --config anchors.json --output /path/to/physical-map/ranging.json
```

Use the application's data directory containing `layout.json`. Add
`--once` for a diagnostic sample. The script collects simultaneously from
explicitly configured anchors, refreshes every five seconds and writes atomically.
It does not invent calibration; raw RSSI is useful even without calibration,
but coordinates need three independent valid ranges. To enable RSSI ranging,
add measured per-device calibration values under each anchor's `calibration`
object, keyed by lowercase MAC address. Multiple APs that only report their own
associated stations may not see the same device simultaneously; in that case,
coordinates remain unavailable even if three APs are installed.

The physical map shows the strongest observed reference name and RSSI when
coordinates cannot be solved. Select a device with one or more calibrated
ranges to see distance contours on the floor plan instead of a fabricated
point. The contours are not confidence boundaries or proof of a room.
The coordinate solver refines its initial least-squares result against actual
range residuals. The residual threshold and geometry checks remain in force.

### Intelligent Device & Security Map

All map modes now show a small theme-aware device thumbnail (generic when the type
is unknown). Choose **Device & security** from the map-mode selector to show estimated
device types and review signals instead of performance values. Classification is based
on hostname patterns and available manufacturer hints, not verified device identity.
The inspector explains the available evidence and confidence. Generic vendor names
alone do not establish a device type; conflicting classification hints yield unknown. The classifier ignores DNS suffixes, recognizes mobile model families (including OPPO A/Reno/Find, TECNO Spark/Camon/Pova, Redmi, Xiaomi Pad and Galaxy Tab), and uses local interface addresses as low-confidence computer hints for otherwise unidentified live hosts. The gateway hostname is a router hint, not verified routing topology.

The live security view compares observations with the latest complete prior scan of
the same CIDR and interface index, captured before the current scan. Historical
views compare with an earlier comparable complete snapshot. New observations, a
different known MAC at an existing IP, and a MAC observed at multiple IPs are review
signals, not vulnerabilities or proof of an IP conflict. DHCP, virtual interfaces,
randomized MAC addresses and shared MACs can explain these changes.

Users can mark/unmark a device with a valid MAC as trusted in the live security
inspector. Marks are saved locally in application settings by MAC and are not an
authentication mechanism, whitelist, firewall policy or proof of security. Historical
views do not apply present-day trust marks. Unknown devices are not automatically
dangerous. No new probes are launched by this mode. When hostname resolution is enabled for a scan, reverse DNS also enriches ARP-only observations; DNS answers do not mark a device online. Responses arriving after a scan snapshot has been saved update the live inventory only.

mDNS, SSDP, DHCP lease evidence, service-change detection, SNMP and verified
simultaneous IP conflicts require additional discovery/telemetry sources; they
are not fabricated from current inventory records.

### Network Time Machine

Open **History** in the map toolbar to reveal the timeline below the map. Close it to return to the live map. The timeline replays the latest 50 locally saved scan attempts, from oldest
to newest, followed by a separate live position. Drag the slider, use previous/next,
or play the saved snapshots in order (1.2 seconds per frame). Return to **Live map**
to see the active inventory. Playback does not schedule new scans or access the network.

Historical views retain their original CIDR and device observations, even when the live
inventory changes. Select observed, newly observed, no longer observed, or changed devices.
The summary reports observed device count, additions, disappearances, changes and count delta.
A comparison uses the closest earlier successful complete scan of the same CIDR and adapter
(interface index and saved adapter label). Incomplete attempts remain viewable without
change classifications. Unique MAC addresses take precedence over IP matching; if a MAC
is unavailable, a matching IP is a heuristic, not proof of identity. Conflicting known
MAC addresses at the same IP are treated as different observations. Hostname, IP,
reachability and absolute latency changes of at least 1 ms are tracked; smaller latency
differences are not independently classified. Missing observations do not prove disconnection.

The performance heatmap can show historical values; the detection-rate calculation excludes
future snapshots. Missing devices have no current measurement. The device details panel
shows historical values and changes without opening the live device page. Physical
link changes cannot be derived from address grouping. IP/MAC reuse and randomized MACs
can affect identity matching. History deletion updates the timeline and returns to live
if the selected record is removed.

### Network Performance Heatmap

Choose a performance layer in the map toolbar. The default is Standard map; the legend is only visible for active performance layers. Switching layers preserves
the selected host, current search and viewport. Each visible device shows the selected metric
as a color-coded border and numeric/text label; green, amber, red and gray are explained in the legend.

- **Latency (ICMP):** latest observed round-trip time from the current scan. Green ≤20 ms,
  amber >20–100 ms, red >100 ms; no latency sample is gray. These are indicative LAN thresholds,
  not service-level guarantees.
- **Reachability:** green for observed reachable devices, gray for unknown. Unknown is not offline.
- **Historical IP detection rate:** reachable observations divided by the number of matching,
  successfully completed saved scans (minimum two). Matches the exact CIDR and interface index;
  cancelled, failed and incomplete scans are excluded. Green ≥90%, amber ≥60%, red <60%.
  The rate is per IP, not per physical device, and is not uptime or packet loss. DHCP reassignment,
  adapter index changes, different probing options and custom targets can affect comparability.
  Deleting history immediately updates the metric.
- **Packet loss, traffic, bandwidth, Wi-Fi signal and link quality:** hidden from the layer selector and unavailable
  until dedicated measurement sources exist. No fabricated telemetry is displayed. Repeated
  probes, authorized interface/managed-device counters and radio telemetry are needed.
  Address-membership lines remain unchanged: they are not verified physical links.

The heatmap is a passive visualization of current scan observations and local saved history;
switching layers does not start additional probes or transmit history. Only devices in the
current filtered map are displayed. It does not locate devices geographically.


## Scope and safety

LeoRadar is intended for networks you own or are explicitly authorized to assess. Only scan networks for which you have permission.

The initial scanner automatically uses the selected adapter's IPv4 subnet. Supported prefixes are currently `/20` through `/30`, with a maximum of 4,094 host addresses. The scanner requires the platform `ping` utility (iputils on Linux); a missing dependency is reported before a scan starts. ICMP filtering can cause devices to be missed; a missing result does not prove that a device is offline. The current ARP integration reads mappings already present in the OS neighbor cache after ICMP probes; it is not yet an independent raw-ARP probe. Optional TCP checks and independent ARP discovery remain future work.

## Technology

- C++20
- Qt 6 (Widgets, Network, Concurrent, SVG)
- CMake 3.21+
- CTest

## Build

Install a C++ compiler, CMake, Ninja or Make, the Qt 6 development packages for Widgets, Network, Concurrent, and SVG, plus the platform ping utility. Linux builds use iputils.

### Linux (CachyOS / Arch Linux)

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base qt6-svg iputils vulkan-headers

git clone https://github.com/YoungLionOrganization/LeoRadar.git
cd LeoRadar
bash build.sh
```

### Ubuntu / Debian

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-svg-dev iputils-ping
git clone https://github.com/YoungLionOrganization/LeoRadar.git
cd LeoRadar
bash build.sh
```

### Update, build and run an existing checkout

```bash
git pull --ff-only origin main && bash build.sh
```

The script configures CMake even if `build/CMakeCache.txt` is missing, builds with two parallel jobs by default, runs tests, then launches the application. It preserves an existing build generator and never deletes the build directory. To configure/build/test without starting the UI:

```bash
bash build.sh --no-run
```

If your existing cache refers to an old source directory or incompatible toolchain, use a separate build directory: `LEORADAR_BUILD_DIR="$PWD/build-clean" bash build.sh` (in fish, use `env LEORADAR_BUILD_DIR="$PWD/build-clean" bash build.sh`). For manual builds, always configure first:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON &&
cmake --build build --parallel 2 &&
ctest --test-dir build --output-on-failure --no-tests=error &&
./build/leoradar
```

## Project layout

```text
src/
  app/          application entry point
  application/ scan and discovery services
  core/         scanner, inventory, OUI, history and map models
  discovery/    ICMP, active ARP and local service probes
  platform/     network interfaces and neighbor tables
  ui/           Qt Widgets shell, pages, controls and themes
resources/      themes, icons and four translation catalogs
packaging/      Linux desktop metadata and native package recipes
releases/       metadata, asset allowlist, notes and publication gates
tests/          unit and Qt UI regression tests
tools/          location collection and package smoke checks
docs/           architecture, testing and installation
```

## UI design

The approved visual direction, page specifications, interaction rules and implementation gates are documented in [`docs/design-system.md`](docs/design-system.md). The executable UI work plan is tracked in [`roadmap.md`](roadmap.md).

## Roadmap

Implemented in v0.1.0: local IPv4 discovery, bounded scan profiles, native Windows ICMP, neighbor caches, opt-in Linux ARP and local service probes, local OUI lookup, live inventory, CSV/JSON/PNG exports, scan history, device history and six map modes. Source/build and runtime archive workflows exist; publication remains gated on artifact validation.

Next: real-hardware acceptance tests, full port/service inventory, IPv6, management APIs, native installers, signed package repositories, and stable release quality. See [roadmap.md](roadmap.md) for the original product specification and [release checklist](docs/release-checklist.md) for the actual verification gates.

## License

LeoRadar is licensed under the **GNU General Public License v3.0 only (GPL-3.0-only)**. See [LICENSE](LICENSE) for the complete license text.

Linux release ZIPs are checked for the expected x86-64 or AArch64 ELF executable before the artifact is uploaded. The normal Qt and application tests run separately.

### Optional Vulkan headers

Qt may report `Could NOT find WrapVulkanHeaders` at configure time. LeoRadar's QWidget map does not require Vulkan, and configuration can succeed without those headers. On Arch-based development systems, install `vulkan-headers` if Vulkan headers are desired; do not disable compiler diagnostics or make Vulkan a required runtime dependency just to suppress this optional Qt message.

### Local manufacturer data

On Linux, LeoRadar checks distribution-provided `oui.txt` files (including `/usr/share/hwdata/oui.txt` and `/usr/share/ieee-data/oui.txt`). On any platform, a lawfully obtained IEEE MA-L `oui.csv` or `oui.txt` can be placed in Qt's application-local data directory and loaded on restart. No manufacturer database is redistributed here. Prefix owners may differ from the actual product manufacturer; randomized MACs remain unknown.

## Live monitoring

Use **Start live monitoring** in the global control strip. It repeats the chosen scanner configuration without overlap, waiting the selected 1–300 seconds after each scan finishes (default 5 seconds). The target and scan configuration remain locked during monitoring. Stop either with the live button or the global Stop action; a fatal scan error or selected interface/subnet change also stops monitoring. Results update the device table, overview and live maps without clearing the list between rounds. A complete round that does not observe a previously recorded device retains its identity with unknown reachability and no old latency value; this is not proof that it disconnected. Cancelled/failed/incomplete rounds do not mark absent devices. The last observation timestamp is when discovery evidence was collected, including cached neighbor data, not necessarily the device's last actual activity. The optional history checkbox records each round using only that round's observations; the existing 50-record retention limit applies. Monitoring runs only while the application is open, and never starts automatically on launch.

## Desktop widgets (experimental)

Opt-in monitoring summaries for native Plasma 6 and GNOME panel widgets, Xfce Generic Monitor, Conky and a portable window. See [desktop widget installation](docs/desktop-widgets.md). Widgets do not scan independently or expose device identifiers.

The live monitoring workspace supports immediate Turkish, English, Azerbaijani, German and Russian updates, with responsive controls and embedded [YoungLionAssets icons](docs/younglion-assets.md). Source builds require Qt SVG in addition to Qt Base.

Motion effects include short page/view transitions, button feedback and decorative live radar/device highlights. Settings → Reduce motion disables these effects without changing network monitoring.

Choose Classic, Radar Pulse, Neural Mesh or Aurora Depth under Settings → Topology visualization or the live topology toolbar. Motion, orbital movement, particles, glow, link animation, speed and FPS are configurable. Optional experimental OpenGL viewport acceleration is available when Qt OpenGLWidgets is installed; CPU rendering remains the safe default.

Topology FPS now defaults to **Automatic (display and load)**; the visualization dialog displays the current screen refresh rate and animation target. Radar Pulse includes a wider sweep, bright link cores, orbit tracks and expanding waves; all modes use higher-contrast palette-relative colors.

Neural Mesh now features curved logical spokes, a decorative hexagonal lattice, segmented hub rings and traveling light trails. Topology reuses stable path geometry and node styling to reduce unnecessary work during monitoring and animation.
