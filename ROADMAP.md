# LeoRadar — Granular Delivery Roadmap

Audit baseline: `d6a41da39a4e3519a00d491760636d96f9273998` (2026-12-13). [Architecture](ARCHITECTURE.md); [strategic roadmap](plans/roadmap.md); [product specification](plans/product-spec.md); [live monitoring design](plans/livemonitor.md). All 46 open issues are mapped. v0.1.0 is published preview; Version 2 is a development direction, not a release commitment.

## Rules for agents and maintainers

- Read [the shared architecture preamble](ARCHITECTURE.md#L1-L45) once per task/session, then only the selected leaf, relevant ancestors, prerequisites and source/tests at the same revision. Parent ranges cover only their own text.
- Permanent hierarchical IDs: add children without renumbering. `[x]` means only the narrow documented/configuration/historical fact explicitly named; it never certifies fresh runtime. `[ ]` means incomplete, unverified or planned, not necessarily absent code.
- Record exact SHA, source path, test/fixture, environment, command, expected/actual outcome and gaps before ticking implementation. Reproduce issue findings; do not close issues merely because mapped. Parent checked only when all children checked; reopen contradicted results.
- After architecture edits run `python3 tools/sync_roadmap_refs.py` then `python3 tools/sync_roadmap_refs.py --check`. Never guess stale ranges. Keep coupled changes together in English Atomic & Incremental Conventional Commits.
- Preserve authorized scope and data privacy, explicit provider completeness and evidence age. CI, isolated fixture, physical network, desktop shell, package and signing evidence are separate. No public release authorization is implied.

## Proposed delivery order

| Gate | Briefs | Exit condition |
| --- | --- | --- |
| Safety and identity | 4, 1, 2, 5, 18 | Correct actual interface/route, scoped identity, cancellable provider work and no false liveness/absence |
| Durable evidence | 8, 13, 3, 7, 11 | Site-scoped transactional data, stale telemetry invalidation, truthful topology and security |
| Experience and scale | 9, 10, 12, 14–17 | Accurate history, measured metrics, calibrated locations, responsive UI and stale-aware widgets |
| Build and release | 19, 20, 22 | Exact source/asset qualification, provenance, real-device and explicit publication gates |
| Version 2 expansion | 6, 21 and deferred future leaves | Owner-approved features after stability; no implied version/date |

Dependencies: 4 before all active methods; 1/2/5 before 8/7/9; 13 before automatic 12 and observed topology 3; 11 before 12; 8 before replay/heatmap; 15 supports all views; 19 before 20; 18/22 throughout. Prioritize critical issue findings inside groups regardless of group priority. Preserve strategic roadmap and existing release checklist.

## Verification plan

### 1. Inventory identity and observation reconciliation (P0)

- [ ] 1.0 Inventory identity and observation reconciliation — [Architecture L46–L50](ARCHITECTURE.md#L46-L50)
  - [ ] 1.1 Merge repeated observations into one scoped record — [Architecture L52–L54](ARCHITECTURE.md#L52-L54)
  - [ ] 1.2 Keep conflicting identifiers and histories separate — [Architecture L56–L58](ARCHITECTURE.md#L56-L58)
  - [ ] 1.3 Detect conflicting same-IP MAC evidence — [#16](https://github.com/YoungLionOrganization/LeoRadar/issues/16) — [Architecture L60–L64](ARCHITECTURE.md#L60-L64)
  - [ ] 1.4 Retain identity metadata across live rounds — [#6](https://github.com/YoungLionOrganization/LeoRadar/issues/6) — [Architecture L66–L70](ARCHITECTURE.md#L66-L70)
  - [ ] 1.5 Reconcile IP moves in retained inventory — [#7](https://github.com/YoungLionOrganization/LeoRadar/issues/7) — [Architecture L72–L76](ARCHITECTURE.md#L72-L76)
  - [ ] 1.6 Validate MAC identity uniformly — [#15](https://github.com/YoungLionOrganization/LeoRadar/issues/15) — [Architecture L78–L82](ARCHITECTURE.md#L78-L82)
  - [ ] 1.7 Define typed evidence and confidence — [Architecture L84–L86](ARCHITECTURE.md#L84-L86)
  - [ ] 1.8 Preserve inventory ownership — [Architecture L88–L90](ARCHITECTURE.md#L88-L90)
  - [x] 1.9 Document current inventory boundary — baseline: docs/architecture.md; src/core/device.h — [Architecture L92–L96](ARCHITECTURE.md#L92-L96)

### 2. Session lifecycle and continuous monitoring (P0)

- [ ] 2.0 Session lifecycle and continuous monitoring — [Architecture L98–L102](ARCHITECTURE.md#L98-L102)
  - [ ] 2.1 Replay a complete simulated interval — [Architecture L104–L106](ARCHITECTURE.md#L104-L106)
  - [ ] 2.2 Stop and restart with pending callbacks — [Architecture L108–L110](ARCHITECTURE.md#L108-L110)
  - [ ] 2.3 Do not refresh last-seen from stale cache — [#8](https://github.com/YoungLionOrganization/LeoRadar/issues/8) — [Architecture L112–L116](ARCHITECTURE.md#L112-L116)
  - [ ] 2.4 Require provider completeness for absence — [#10](https://github.com/YoungLionOrganization/LeoRadar/issues/10) — [Architecture L118–L122](ARCHITECTURE.md#L118-L122)
  - [ ] 2.5 Freeze and revalidate monitoring scope — [#5](https://github.com/YoungLionOrganization/LeoRadar/issues/5) — [Architecture L124–L128](ARCHITECTURE.md#L124-L128)
  - [ ] 2.6 Separate scan and retained snapshots — [Architecture L130–L132](ARCHITECTURE.md#L130-L132)
  - [ ] 2.7 Define monitoring state transitions — [Architecture L134–L136](ARCHITECTURE.md#L134-L136)
  - [ ] 2.8 Qualify interval and resource controls — [Architecture L138–L140](ARCHITECTURE.md#L138-L140)
  - [ ] 2.9 Retain view and selection state — [Architecture L142–L144](ARCHITECTURE.md#L142-L144)

### 3. Topology evidence and graph model (P0)

- [ ] 3.0 Topology evidence and graph model — [Architecture L146–L150](ARCHITECTURE.md#L146-L150)
  - [ ] 3.1 Compare fixture inventory with expected map labels — [Architecture L152–L154](ARCHITECTURE.md#L152-L154)
  - [ ] 3.2 Remove observation and invalidate current edge — [Architecture L156–L158](ARCHITECTURE.md#L156-L158)
  - [ ] 3.3 Preserve parallel links and port/VLAN identity — [#30](https://github.com/YoungLionOrganization/LeoRadar/issues/30) — [Architecture L160–L164](ARCHITECTURE.md#L160-L164)
  - [ ] 3.4 Parse structured multi-neighbor LLDP — [#31](https://github.com/YoungLionOrganization/LeoRadar/issues/31) — [Architecture L166–L170](ARCHITECTURE.md#L166-L170)
  - [ ] 3.5 Qualify Windows/macOS route providers — [#32](https://github.com/YoungLionOrganization/LeoRadar/issues/32) — [Architecture L172–L176](ARCHITECTURE.md#L172-L176)
  - [ ] 3.6 Separate AP association freshness from reachability — [#29](https://github.com/YoungLionOrganization/LeoRadar/issues/29) — [Architecture L178–L182](ARCHITECTURE.md#L178-L182)
  - [ ] 3.7 Validate imported controller topology — [Architecture L184–L186](ARCHITECTURE.md#L184-L186)
  - [ ] 3.8 Support logical topology fallback — [Architecture L188–L190](ARCHITECTURE.md#L188-L190)
  - [ ] 3.9 Keep historical topology independent — [Architecture L192–L194](ARCHITECTURE.md#L192-L194)

### 4. Authorized network scope and interface routing (P0)

- [ ] 4.0 Authorized network scope and interface routing — [Architecture L196–L200](ARCHITECTURE.md#L196-L200)
  - [ ] 4.1 Bind ICMP probes to selected interface — [#4](https://github.com/YoungLionOrganization/LeoRadar/issues/4) — [Architecture L202–L206](ARCHITECTURE.md#L202-L206)
  - [ ] 4.2 Validate normalized CIDR and request limits — [Architecture L208–L210](ARCHITECTURE.md#L208-L210)
  - [ ] 4.3 Revalidate selected interface identity — [Architecture L212–L214](ARCHITECTURE.md#L212-L214)
  - [ ] 4.4 Define site/network identity — [Architecture L216–L218](ARCHITECTURE.md#L216-L218)
  - [ ] 4.5 Keep privilege boundaries explicit — [Architecture L220–L222](ARCHITECTURE.md#L220-L222)
  - [ ] 4.6 Design explicit scan profiles — [Architecture L224–L226](ARCHITECTURE.md#L224-L226)
  - [ ] 4.7 Evaluate single-address and bounded range input — [Architecture L228–L230](ARCHITECTURE.md#L228-L230)

### 5. Discovery providers and protocol correctness (P0)

- [ ] 5.0 Discovery providers and protocol correctness — [Architecture L232–L236](ARCHITECTURE.md#L232-L236)
  - [ ] 5.1 Handle per-host Windows ICMP errors — [#18](https://github.com/YoungLionOrganization/LeoRadar/issues/18) — [Architecture L238–L242](ARCHITECTURE.md#L238-L242)
  - [ ] 5.2 Bound neighbor collection cancellation — [#17](https://github.com/YoungLionOrganization/LeoRadar/issues/17) — [Architecture L244–L248](ARCHITECTURE.md#L244-L248)
  - [ ] 5.3 Parse latency independently of locale — [#43](https://github.com/YoungLionOrganization/LeoRadar/issues/43) — [Architecture L250–L254](ARCHITECTURE.md#L250-L254)
  - [ ] 5.4 Validate scoped Linux active ARP — [Architecture L256–L258](ARCHITECTURE.md#L256-L258)
  - [ ] 5.5 Improve DNS-SD record resolution — [#38](https://github.com/YoungLionOrganization/LeoRadar/issues/38) — [Architecture L260–L264](ARCHITECTURE.md#L260-L264)
  - [ ] 5.6 Retain validated SSDP metadata — [#39](https://github.com/YoungLionOrganization/LeoRadar/issues/39) — [Architecture L266–L270](ARCHITECTURE.md#L266-L270)
  - [ ] 5.7 Complete or mark pending DNS enrichment — [#9](https://github.com/YoungLionOrganization/LeoRadar/issues/9) — [Architecture L272–L276](ARCHITECTURE.md#L272-L276)
  - [ ] 5.8 Bound provider concurrency and output — [Architecture L278–L280](ARCHITECTURE.md#L278-L280)
  - [ ] 5.9 Define provider capability and completion model — [Architecture L282–L284](ARCHITECTURE.md#L282-L284)
  - [ ] 5.10 Qualify neighbor cache across platforms — [Architecture L286–L288](ARCHITECTURE.md#L286-L288)

### 6. IPv6, service inventory and expanded discovery (P1)

- [ ] 6.0 IPv6, service inventory and expanded discovery — [Architecture L290–L294](ARCHITECTURE.md#L290-L294)
  - [ ] 6.1 Design sparse IPv6 discovery — [#40](https://github.com/YoungLionOrganization/LeoRadar/issues/40) — [Architecture L296–L300](ARCHITECTURE.md#L296-L300)
  - [ ] 6.2 Add opt-in TCP service reachability — [#41](https://github.com/YoungLionOrganization/LeoRadar/issues/41) — [Architecture L302–L306](ARCHITECTURE.md#L302-L306)
  - [ ] 6.3 Design restricted UDP discovery — [Architecture L308–L310](ARCHITECTURE.md#L308-L310)
  - [ ] 6.4 Define service identity and device metadata — [Architecture L312–L314](ARCHITECTURE.md#L312-L314)
  - [ ] 6.5 Evaluate read-only SNMPv3/controller integration — [Architecture L316–L318](ARCHITECTURE.md#L316-L318)
  - [ ] 6.6 Assess authorized path observations — [Architecture L320–L322](ARCHITECTURE.md#L320-L322)
  - [ ] 6.7 Keep new protocol availability truthful — [Architecture L324–L326](ARCHITECTURE.md#L324-L326)

### 7. Device intelligence, OUI and security map (P0)

- [ ] 7.0 Device intelligence, OUI and security map — [Architecture L328–L332](ARCHITECTURE.md#L328-L332)
  - [ ] 7.1 Refresh live security baseline — [#11](https://github.com/YoungLionOrganization/LeoRadar/issues/11) — [Architecture L334–L338](ARCHITECTURE.md#L334-L338)
  - [ ] 7.2 Maintain OUI database lifecycle — [#44](https://github.com/YoungLionOrganization/LeoRadar/issues/44) — [Architecture L340–L344](ARCHITECTURE.md#L340-L344)
  - [ ] 7.3 Qualify device type classifier — [Architecture L346–L348](ARCHITECTURE.md#L346-L348)
  - [ ] 7.4 Qualify new-device and reassignment signals — [Architecture L350–L352](ARCHITECTURE.md#L350-L352)
  - [ ] 7.5 Scope local trust marks — [Architecture L354–L356](ARCHITECTURE.md#L354-L356)
  - [ ] 7.6 Design explainable security review — [Architecture L358–L360](ARCHITECTURE.md#L358-L360)
  - [ ] 7.7 Preserve intelligent thumbnails — [Architecture L362–L364](ARCHITECTURE.md#L362-L364)

### 8. Scan history, persistence and retention (P0)

- [ ] 8.0 Scan history, persistence and retention — [Architecture L366–L370](ARCHITECTURE.md#L366-L370)
  - [ ] 8.1 Compare partial history safely — [#12](https://github.com/YoungLionOrganization/LeoRadar/issues/12) — [Architecture L372–L376](ARCHITECTURE.md#L372-L376)
  - [ ] 8.2 Namespace historical comparisons by network — [#13](https://github.com/YoungLionOrganization/LeoRadar/issues/13) — [Architecture L378–L382](ARCHITECTURE.md#L378-L382)
  - [ ] 8.3 Prevent multi-instance lost writes — [#19](https://github.com/YoungLionOrganization/LeoRadar/issues/19) — [Architecture L384–L388](ARCHITECTURE.md#L384-L388)
  - [ ] 8.4 Move large history writes off GUI thread — [#20](https://github.com/YoungLionOrganization/LeoRadar/issues/20) — [Architecture L390–L394](ARCHITECTURE.md#L390-L394)
  - [ ] 8.5 Configure retention and sampling — [#21](https://github.com/YoungLionOrganization/LeoRadar/issues/21) — [Architecture L396–L400](ARCHITECTURE.md#L396-L400)
  - [ ] 8.6 Validate versioned history import — [Architecture L402–L404](ARCHITECTURE.md#L402-L404)
  - [ ] 8.7 Preserve privacy and backup semantics — [Architecture L406–L408](ARCHITECTURE.md#L406-L408)
  - [ ] 8.8 Test disk failure and restart — [Architecture L410–L412](ARCHITECTURE.md#L410-L412)

### 9. Network Time Machine (P1)

- [ ] 9.0 Network Time Machine — [Architecture L414–L418](ARCHITECTURE.md#L414-L418)
  - [ ] 9.1 Preserve replay selection on retention eviction — [#14](https://github.com/YoungLionOrganization/LeoRadar/issues/14) — [Architecture L420–L424](ARCHITECTURE.md#L420-L424)
  - [ ] 9.2 Use validated unique identities in comparisons — [Architecture L426–L428](ARCHITECTURE.md#L426-L428)
  - [ ] 9.3 Verify added/missing/changed filters — [Architecture L430–L432](ARCHITECTURE.md#L430-L432)
  - [ ] 9.4 Qualify timeline and playback controls — [Architecture L434–L436](ARCHITECTURE.md#L434-L436)
  - [ ] 9.5 Prevent current-data leakage in replay — [Architecture L438–L440](ARCHITECTURE.md#L438-L440)
  - [ ] 9.6 Support historical export — [Architecture L442–L444](ARCHITECTURE.md#L442-L444)

### 10. Performance heatmap and measured network metrics (P1)

- [ ] 10.0 Performance heatmap and measured network metrics — [Architecture L446–L450](ARCHITECTURE.md#L446-L450)
  - [ ] 10.1 Collect statistically meaningful performance samples — [#42](https://github.com/YoungLionOrganization/LeoRadar/issues/42) — [Architecture L452–L456](ARCHITECTURE.md#L452-L456)
  - [ ] 10.2 Qualify latency/reachability layers — [Architecture L458–L460](ARCHITECTURE.md#L458-L460)
  - [ ] 10.3 Validate historical detection rate — [Architecture L462–L464](ARCHITECTURE.md#L462-L464)
  - [ ] 10.4 Evaluate traffic and bandwidth telemetry — [Architecture L466–L468](ARCHITECTURE.md#L466-L468)
  - [ ] 10.5 Validate Wi-Fi signal/link-quality layers — [Architecture L470–L472](ARCHITECTURE.md#L470-L472)
  - [ ] 10.6 Expose measurement confidence — [Architecture L474–L476](ARCHITECTURE.md#L474-L476)
  - [ ] 10.7 Benchmark layer computation — [Architecture L478–L480](ARCHITECTURE.md#L478-L480)

### 11. Physical map, floor plans and site persistence (P0)

- [ ] 11.0 Physical map, floor plans and site persistence — [Architecture L482–L486](ARCHITECTURE.md#L482-L486)
  - [ ] 11.1 Scope floor plans to network/site profiles — [#22](https://github.com/YoungLionOrganization/LeoRadar/issues/22) — [Architecture L488–L492](ARCHITECTURE.md#L488-L492)
  - [ ] 11.2 Make layout/image changes transactional — [#23](https://github.com/YoungLionOrganization/LeoRadar/issues/23) — [Architecture L494–L498](ARCHITECTURE.md#L494-L498)
  - [ ] 11.3 Enforce private floor/router configuration permissions — [#24](https://github.com/YoungLionOrganization/LeoRadar/issues/24) — [Architecture L500–L504](ARCHITECTURE.md#L500-L504)
  - [ ] 11.4 Validate floor image import — [Architecture L506–L508](ARCHITECTURE.md#L506-L508)
  - [ ] 11.5 Qualify manual drag and room annotation — [Architecture L510–L512](ARCHITECTURE.md#L510-L512)
  - [ ] 11.6 Define multi-floor navigation and export — [Architecture L514–L516](ARCHITECTURE.md#L514-L516)
  - [ ] 11.7 Keep manual and estimated locations distinct — [Architecture L518–L520](ARCHITECTURE.md#L518-L520)

### 12. Automatic positioning and calibrated ranging (P1)

- [ ] 12.0 Automatic positioning and calibrated ranging — [Architecture L522–L526](ARCHITECTURE.md#L522-L526)
  - [ ] 12.1 Support multi-floor ranging feed — [#26](https://github.com/YoungLionOrganization/LeoRadar/issues/26) — [Architecture L528–L532](ARCHITECTURE.md#L528-L532)
  - [ ] 12.2 Add robust uncertainty and outlier handling — [#27](https://github.com/YoungLionOrganization/LeoRadar/issues/27) — [Architecture L534–L538](ARCHITECTURE.md#L534-L538)
  - [ ] 12.3 Provide in-app anchor calibration — [#28](https://github.com/YoungLionOrganization/LeoRadar/issues/28) — [Architecture L540–L544](ARCHITECTURE.md#L540-L544)
  - [ ] 12.4 Validate actual ranging input — [Architecture L546–L548](ARCHITECTURE.md#L546-L548)
  - [ ] 12.5 Keep partial contours honest — [Architecture L550–L552](ARCHITECTURE.md#L550-L552)
  - [ ] 12.6 Qualify real hardware positioning — [Architecture L554–L556](ARCHITECTURE.md#L554-L556)
  - [ ] 12.7 Evaluate multi-floor uncertainty — [Architecture L558–L560](ARCHITECTURE.md#L558-L560)

### 13. Router, wireless and controller telemetry (P0)

- [ ] 13.0 Router, wireless and controller telemetry — [Architecture L562–L566](ARCHITECTURE.md#L562-L566)
  - [ ] 13.1 Invalidate router/Wi-Fi telemetry on network change — [#25](https://github.com/YoungLionOrganization/LeoRadar/issues/25) — [Architecture L568–L572](ARCHITECTURE.md#L568-L572)
  - [ ] 13.2 Bound subprocess streaming output — [#33](https://github.com/YoungLionOrganization/LeoRadar/issues/33) — [Architecture L574–L578](ARCHITECTURE.md#L574-L578)
  - [ ] 13.3 Qualify router SSH read-only access — [Architecture L580–L582](ARCHITECTURE.md#L580-L582)
  - [ ] 13.4 Validate AP association parsers — [Architecture L584–L586](ARCHITECTURE.md#L584-L586)
  - [ ] 13.5 Qualify local Wi-Fi observations — [Architecture L588–L590](ARCHITECTURE.md#L588-L590)
  - [ ] 13.6 Improve measurement status diagnostics — [Architecture L592–L594](ARCHITECTURE.md#L592-L594)
  - [ ] 13.7 Define imported controller schema — [Architecture L596–L598](ARCHITECTURE.md#L596-L598)

### 14. Live Monitoring UX and Version 2 rendering (P1)

- [ ] 14.0 Live Monitoring UX and Version 2 rendering — [Architecture L600–L604](ARCHITECTURE.md#L600-L604)
  - [x] 14.1 Document current visual choices — baseline: src/ui/widgets/topology_visual_options.h — [Architecture L606–L610](ARCHITECTURE.md#L606-L610)
  - [ ] 14.2 Qualify graph-first workspace and fullscreen — [Architecture L612–L614](ARCHITECTURE.md#L612-L614)
  - [ ] 14.3 Preserve fixed shared device circle design — [Architecture L616–L618](ARCHITECTURE.md#L616-L618)
  - [ ] 14.4 Qualify Neural Mesh V2 visuals — [Architecture L620–L622](ARCHITECTURE.md#L620-L622)
  - [ ] 14.5 Qualify Classic, Radar Pulse and Aurora Depth — [Architecture L624–L626](ARCHITECTURE.md#L624-L626)
  - [ ] 14.6 Expose independent animation settings — [Architecture L628–L630](ARCHITECTURE.md#L628-L630)
  - [ ] 14.7 Validate adaptive FPS policy — [Architecture L632–L634](ARCHITECTURE.md#L632-L634)
  - [ ] 14.8 Qualify CPU/OpenGL and automatic renderer — [Architecture L636–L638](ARCHITECTURE.md#L636-L638)
  - [ ] 14.9 Evaluate future shader/bloom work — [Architecture L640–L642](ARCHITECTURE.md#L640-L642)

### 15. Incremental models, rendering and resource efficiency (P1)

- [ ] 15.0 Incremental models, rendering and resource efficiency — [Architecture L644–L648](ARCHITECTURE.md#L644-L648)
  - [ ] 15.1 Eliminate quadratic inventory/overview updates — [#45](https://github.com/YoungLionOrganization/LeoRadar/issues/45) — [Architecture L650–L654](ARCHITECTURE.md#L650-L654)
  - [ ] 15.2 Replace full map scene rebuilds — [#46](https://github.com/YoungLionOrganization/LeoRadar/issues/46) — [Architecture L656–L660](ARCHITECTURE.md#L656-L660)
  - [ ] 15.3 Validate incremental live list and topology — [Architecture L662–L664](ARCHITECTURE.md#L662-L664)
  - [ ] 15.4 Bound geometry/pixmap/cache lifetime — [Architecture L666–L668](ARCHITECTURE.md#L666-L668)
  - [ ] 15.5 Benchmark /20 and large synthetic networks — [Architecture L670–L672](ARCHITECTURE.md#L670-L672)
  - [ ] 15.6 Adapt resource policy — [Architecture L674–L676](ARCHITECTURE.md#L674-L676)
  - [ ] 15.7 Control work scheduling and backpressure — [Architecture L678–L680](ARCHITECTURE.md#L678-L680)

### 16. Device table, settings, UI and localization (P1)

- [ ] 16.0 Device table, settings, UI and localization — [Architecture L682–L686](ARCHITECTURE.md#L682-L686)
  - [ ] 16.1 Use typed status and latency filters — [#47](https://github.com/YoungLionOrganization/LeoRadar/issues/47) — [Architecture L688–L692](ARCHITECTURE.md#L688-L692)
  - [ ] 16.2 Repair and qualify settings layout — [Architecture L694–L696](ARCHITECTURE.md#L694-L696)
  - [ ] 16.3 Verify theme switching — [Architecture L698–L700](ARCHITECTURE.md#L698-L700)
  - [ ] 16.4 Validate language catalog coverage — [Architecture L702–L704](ARCHITECTURE.md#L702-L704)
  - [ ] 16.5 Qualify device details and selection — [Architecture L706–L708](ARCHITECTURE.md#L706-L708)
  - [ ] 16.6 Improve overview and empty/error states — [Architecture L710–L712](ARCHITECTURE.md#L710-L712)
  - [ ] 16.7 Qualify accessibility and responsive shell — [Architecture L714–L716](ARCHITECTURE.md#L714-L716)
  - [ ] 16.8 Preserve data export — [Architecture L718–L720](ARCHITECTURE.md#L718-L720)

### 17. Desktop widgets and local aggregate status (P1)

- [ ] 17.0 Desktop widgets and local aggregate status — [Architecture L722–L726](ARCHITECTURE.md#L722-L726)
  - [ ] 17.1 Distinguish fresh heartbeat from scan age — [#48](https://github.com/YoungLionOrganization/LeoRadar/issues/48) — [Architecture L728–L732](ARCHITECTURE.md#L728-L732)
  - [ ] 17.2 Validate real shell compatibility — [#49](https://github.com/YoungLionOrganization/LeoRadar/issues/49) — [Architecture L734–L738](ARCHITECTURE.md#L734-L738)
  - [ ] 17.3 Validate private snapshot lifecycle — [Architecture L740–L742](ARCHITECTURE.md#L740-L742)
  - [ ] 17.4 Validate snapshot reader and schema — [Architecture L744–L746](ARCHITECTURE.md#L744-L746)
  - [ ] 17.5 Qualify supported integration targets — [Architecture L748–L750](ARCHITECTURE.md#L748-L750)
  - [ ] 17.6 Keep widgets low-cost and read-only — [Architecture L752–L754](ARCHITECTURE.md#L752-L754)

### 18. Privacy, safety and failure recovery (P0)

- [ ] 18.0 Privacy, safety and failure recovery — [Architecture L756–L760](ARCHITECTURE.md#L756-L760)
  - [ ] 18.1 Threat-model provider boundaries — [Architecture L762–L764](ARCHITECTURE.md#L762-L764)
  - [ ] 18.2 Enforce authorization and least privilege — [Architecture L766–L768](ARCHITECTURE.md#L766-L768)
  - [ ] 18.3 Protect site and device data — [Architecture L770–L772](ARCHITECTURE.md#L770-L772)
  - [ ] 18.4 Validate path and process safety — [Architecture L774–L776](ARCHITECTURE.md#L774-L776)
  - [ ] 18.5 Fault-inject persistence and process failures — [Architecture L778–L780](ARCHITECTURE.md#L778-L780)
  - [ ] 18.6 Define local diagnostics and review — [Architecture L782–L784](ARCHITECTURE.md#L782-L784)
  - [ ] 18.7 Preserve GPLv3 and dependency policy — [Architecture L786–L788](ARCHITECTURE.md#L786-L788)

### 19. Cross-platform build, tests and real-device QA (P0)

- [ ] 19.0 Cross-platform build, tests and real-device QA — [Architecture L790–L794](ARCHITECTURE.md#L790-L794)
  - [x] 19.1 Document build baseline — baseline: CMakeLists.txt — [Architecture L796–L800](ARCHITECTURE.md#L796-L800)
  - [x] 19.2 Record baseline CI run — baseline: https://github.com/YoungLionOrganization/LeoRadar/actions/runs/49031719952 — [Architecture L802–L806](ARCHITECTURE.md#L802-L806)
  - [ ] 19.3 Qualify Arch/CachyOS native workflow — [Architecture L808–L810](ARCHITECTURE.md#L808-L810)
  - [ ] 19.4 Qualify six-platform and minimum Qt matrix — [Architecture L812–L814](ARCHITECTURE.md#L812-L814)
  - [ ] 19.5 Qualify Windows real network behavior — [Architecture L816–L818](ARCHITECTURE.md#L816-L818)
  - [ ] 19.6 Qualify macOS real network behavior — [Architecture L820–L822](ARCHITECTURE.md#L820-L822)
  - [ ] 19.7 Maintain deterministic offline regression suite — [Architecture L824–L826](ARCHITECTURE.md#L824-L826)
  - [ ] 19.8 Qualify sanitizers and fuzzing — [Architecture L828–L830](ARCHITECTURE.md#L828-L830)
  - [ ] 19.9 Measure manual acceptance and performance — [Architecture L832–L834](ARCHITECTURE.md#L832-L834)

### 20. Release integrity and distribution (P0)

- [ ] 20.0 Release integrity and distribution — [Architecture L836–L840](ARCHITECTURE.md#L836-L840)
  - [x] 20.1 Document current release and authorization boundary — baseline: https://github.com/YoungLionOrganization/LeoRadar/releases/tag/v0.1.0; docs/release-checklist.md — [Architecture L842–L846](ARCHITECTURE.md#L842-L846)
  - [ ] 20.2 Recover partial draft publication — [#34](https://github.com/YoungLionOrganization/LeoRadar/issues/34) — [Architecture L848–L852](ARCHITECTURE.md#L848-L852)
  - [ ] 20.3 Test release authorization and verification — [#35](https://github.com/YoungLionOrganization/LeoRadar/issues/35) — [Architecture L854–L858](ARCHITECTURE.md#L854-L858)
  - [ ] 20.4 Generate dependency inventory and SBOM — [#36](https://github.com/YoungLionOrganization/LeoRadar/issues/36) — [Architecture L860–L864](ARCHITECTURE.md#L860-L864)
  - [ ] 20.5 Sign independent release provenance — [#37](https://github.com/YoungLionOrganization/LeoRadar/issues/37) — [Architecture L866–L870](ARCHITECTURE.md#L866-L870)
  - [ ] 20.6 Bind candidate artifacts to exact source — [Architecture L872–L874](ARCHITECTURE.md#L872-L874)
  - [ ] 20.7 Qualify native package matrix — [Architecture L876–L878](ARCHITECTURE.md#L876-L878)
  - [ ] 20.8 Evaluate additional channels — [Architecture L880–L882](ARCHITECTURE.md#L880-L882)
  - [ ] 20.9 Optimize shared package hosting — [Architecture L884–L886](ARCHITECTURE.md#L884-L886)
  - [ ] 20.10 Require explicit publish and platform evidence — [Architecture L888–L890](ARCHITECTURE.md#L888-L890)

### 21. Version 2 and long-term product direction (P2)

- [ ] 21.0 Version 2 and long-term product direction — [Architecture L892–L896](ARCHITECTURE.md#L892-L896)
  - [ ] 21.1 Define Version 2 exit criteria — [Architecture L898–L900](ARCHITECTURE.md#L898-L900)
  - [ ] 21.2 Evolve intelligent device and topology insights — [Architecture L902–L904](ARCHITECTURE.md#L902-L904)
  - [ ] 21.3 Extend physical map and calibrated telemetry — [Architecture L906–L908](ARCHITECTURE.md#L906-L908)
  - [ ] 21.4 Design optional local integration — [Architecture L910–L912](ARCHITECTURE.md#L910-L912)
  - [ ] 21.5 Evaluate additional OS/device support — [Architecture L914–L916](ARCHITECTURE.md#L914-L916)
  - [ ] 21.6 Define stable release milestones — [Architecture L918–L920](ARCHITECTURE.md#L918-L920)
  - [ ] 21.7 Keep long-term design decisions traceable — [Architecture L922–L924](ARCHITECTURE.md#L922-L924)

### 22. Governance, evidence and agent workflow (P0)

- [ ] 22.0 Governance, evidence and agent workflow — [Architecture L926–L930](ARCHITECTURE.md#L926-L930)
  - [x] 22.1 Preserve owner engineering conventions — baseline: AGENTS.md; plans/roadmap.md — [Architecture L932–L936](ARCHITECTURE.md#L932-L936)
  - [ ] 22.2 Maintain stable references and parent state — [Architecture L938–L940](ARCHITECTURE.md#L938-L940)
  - [ ] 22.3 Map all open issues to stable briefs — [Architecture L942–L944](ARCHITECTURE.md#L942-L944)
  - [ ] 22.4 Separate baseline facts from verification — [Architecture L946–L948](ARCHITECTURE.md#L946-L948)
  - [ ] 22.5 Maintain strategic and execution documents — [Architecture L950–L952](ARCHITECTURE.md#L950-L952)
  - [ ] 22.6 Prioritize dependency order and safety — [Architecture L954–L956](ARCHITECTURE.md#L954-L956)
  - [ ] 22.7 Keep changes reviewable — [Architecture L958–L960](ARCHITECTURE.md#L958-L960)

## Open issue coverage

Snapshot: 2026-12-13; 46 open issues, not pull requests. No issues created, closed or relabeled.

| Issue | Primary brief |
| --- | --- |
| [#16](https://github.com/YoungLionOrganization/LeoRadar/issues/16) | 1.3 |
| [#6](https://github.com/YoungLionOrganization/LeoRadar/issues/6) | 1.4 |
| [#7](https://github.com/YoungLionOrganization/LeoRadar/issues/7) | 1.5 |
| [#15](https://github.com/YoungLionOrganization/LeoRadar/issues/15) | 1.6 |
| [#8](https://github.com/YoungLionOrganization/LeoRadar/issues/8) | 2.3 |
| [#10](https://github.com/YoungLionOrganization/LeoRadar/issues/10) | 2.4 |
| [#5](https://github.com/YoungLionOrganization/LeoRadar/issues/5) | 2.5 |
| [#30](https://github.com/YoungLionOrganization/LeoRadar/issues/30) | 3.3 |
| [#31](https://github.com/YoungLionOrganization/LeoRadar/issues/31) | 3.4 |
| [#32](https://github.com/YoungLionOrganization/LeoRadar/issues/32) | 3.5 |
| [#29](https://github.com/YoungLionOrganization/LeoRadar/issues/29) | 3.6 |
| [#4](https://github.com/YoungLionOrganization/LeoRadar/issues/4) | 4.1 |
| [#18](https://github.com/YoungLionOrganization/LeoRadar/issues/18) | 5.1 |
| [#17](https://github.com/YoungLionOrganization/LeoRadar/issues/17) | 5.2 |
| [#43](https://github.com/YoungLionOrganization/LeoRadar/issues/43) | 5.3 |
| [#38](https://github.com/YoungLionOrganization/LeoRadar/issues/38) | 5.5 |
| [#39](https://github.com/YoungLionOrganization/LeoRadar/issues/39) | 5.6 |
| [#9](https://github.com/YoungLionOrganization/LeoRadar/issues/9) | 5.7 |
| [#40](https://github.com/YoungLionOrganization/LeoRadar/issues/40) | 6.1 |
| [#41](https://github.com/YoungLionOrganization/LeoRadar/issues/41) | 6.2 |
| [#11](https://github.com/YoungLionOrganization/LeoRadar/issues/11) | 7.1 |
| [#44](https://github.com/YoungLionOrganization/LeoRadar/issues/44) | 7.2 |
| [#12](https://github.com/YoungLionOrganization/LeoRadar/issues/12) | 8.1 |
| [#13](https://github.com/YoungLionOrganization/LeoRadar/issues/13) | 8.2 |
| [#19](https://github.com/YoungLionOrganization/LeoRadar/issues/19) | 8.3 |
| [#20](https://github.com/YoungLionOrganization/LeoRadar/issues/20) | 8.4 |
| [#21](https://github.com/YoungLionOrganization/LeoRadar/issues/21) | 8.5 |
| [#14](https://github.com/YoungLionOrganization/LeoRadar/issues/14) | 9.1 |
| [#42](https://github.com/YoungLionOrganization/LeoRadar/issues/42) | 10.1 |
| [#22](https://github.com/YoungLionOrganization/LeoRadar/issues/22) | 11.1 |
| [#23](https://github.com/YoungLionOrganization/LeoRadar/issues/23) | 11.2 |
| [#24](https://github.com/YoungLionOrganization/LeoRadar/issues/24) | 11.3 |
| [#26](https://github.com/YoungLionOrganization/LeoRadar/issues/26) | 12.1 |
| [#27](https://github.com/YoungLionOrganization/LeoRadar/issues/27) | 12.2 |
| [#28](https://github.com/YoungLionOrganization/LeoRadar/issues/28) | 12.3 |
| [#25](https://github.com/YoungLionOrganization/LeoRadar/issues/25) | 13.1 |
| [#33](https://github.com/YoungLionOrganization/LeoRadar/issues/33) | 13.2 |
| [#45](https://github.com/YoungLionOrganization/LeoRadar/issues/45) | 15.1 |
| [#46](https://github.com/YoungLionOrganization/LeoRadar/issues/46) | 15.2 |
| [#47](https://github.com/YoungLionOrganization/LeoRadar/issues/47) | 16.1 |
| [#48](https://github.com/YoungLionOrganization/LeoRadar/issues/48) | 17.1 |
| [#49](https://github.com/YoungLionOrganization/LeoRadar/issues/49) | 17.2 |
| [#34](https://github.com/YoungLionOrganization/LeoRadar/issues/34) | 20.2 |
| [#35](https://github.com/YoungLionOrganization/LeoRadar/issues/35) | 20.3 |
| [#36](https://github.com/YoungLionOrganization/LeoRadar/issues/36) | 20.4 |
| [#37](https://github.com/YoungLionOrganization/LeoRadar/issues/37) | 20.5 |

## Evidence maintenance

Record completed evidence beside the brief or a linked verification report. Keep plans/roadmap.md strategic and do not duplicate the granular checklist there. Reconcile new issue IDs without renumbering. Preserve existing release request and version metadata; no release or tag changes from documentation.
