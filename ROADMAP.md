# LeoRadar · roadmap

## Proposed delivery order

Use the linked checks to identify gaps first. If the current implementation already passes, record the evidence and skip the change. These proposals carry no release commitment.

1. Resolve conflicting observations with traceable identity rules. [Checks 1.1 and 1.2](ARCHITECTURE.md#L15-L27)
2. Validate session cancellation on Arch Linux before extending live views. [Checks 2.1 and 2.2](ARCHITECTURE.md#L29-L41)
3. Label inferred topology separately and record remaining platform gaps. [Checks 3.1 and 3.2](ARCHITECTURE.md#L43-L55)

## Verification plan

Baseline `ee9d13889d`. Read the [architecture preamble](ARCHITECTURE.md#system-boundary) and [agent rules](AGENTS.md). These proposed checks track evidence separately from feature delivery. Existing release plans and policies retain their priority.

Start with 1.1. Use its baseline for downstream comparisons. Within each group establish the normal case before the edge case. Record revision, environment, path, input and observed result beside each completed leaf. Keep partial work open and add child IDs without renumbering. Recheck parents after every change.

- [ ] 1.0 Inventory identity — [contract](ARCHITECTURE.md#L15-L19)
  - [ ] 1.1 Merge repeated observations of the same fixture and count one device. [Evidence criteria](ARCHITECTURE.md#L21-L23)
  - [ ] 1.2 Present conflicting identifiers and verify unrelated history stays separate. [Evidence criteria](ARCHITECTURE.md#L25-L27)

- [ ] 2.0 Session lifecycle — [contract](ARCHITECTURE.md#L29-L33)
  - [ ] 2.1 Replay a complete simulated interval and compare the displayed session totals. [Evidence criteria](ARCHITECTURE.md#L35-L37)
  - [ ] 2.2 Stop and restart with pending callbacks and verify stale results are ignored. [Evidence criteria](ARCHITECTURE.md#L39-L41)

- [ ] 3.0 Topology evidence — [contract](ARCHITECTURE.md#L43-L47)
  - [ ] 3.1 Compare a canned inventory with its expected map labels. [Evidence criteria](ARCHITECTURE.md#L49-L51)
  - [ ] 3.2 Remove an observation and ensure the view no longer presents it as current. [Evidence criteria](ARCHITECTURE.md#L53-L55)
