# LeoRadar · architecture

Inspected [ee9d13889d](https://github.com/YoungLionOrganization/LeoRadar/commit/ee9d13889d274e2993d4d286a75365b0c2f4e5ce) on main. Read [agent rules](AGENTS.md) before editing. Use the IDs in the [roadmap](ROADMAP.md#verification-plan) to select the relevant section.

## System boundary

Application controllers own session lifecycle and inventory. Qt Widgets consumes the resulting device model. Platform-specific evidence stays behind adapters. Arch Linux is the current verification target.

**Local references** — [plans/roadmap.md](plans/roadmap.md), [plans/product-spec.md](plans/product-spec.md), [plans/livemonitor.md](plans/livemonitor.md), [docs/architecture.md](docs/architecture.md).

**Verification entry point** — Use offline unit fixtures in tests/unit on Arch Linux. Report other OS results separately.

Each section identifies the implementation or distribution surface and the behavior to preserve. The two checks are acceptance criteria. They do not certify the baseline.

## 1. Inventory identity

[src/application](src/application) · [tests/unit/test_device_inventory_service.cpp](tests/unit/test_device_inventory_service.cpp)

DeviceInventoryService reconciles observations before views display them.

### 1.1 Baseline

Merge repeated observations of the same fixture and count one device.

### 1.2 Boundary case

Present conflicting identifiers and verify unrelated history stays separate.

## 2. Session lifecycle

[src/application](src/application) · [tests/unit/test_live_monitoring_controller.cpp](tests/unit/test_live_monitoring_controller.cpp)

LiveMonitoringController keeps session parameters stable while work completes asynchronously.

### 2.1 Baseline

Replay a complete simulated interval and compare the displayed session totals.

### 2.2 Boundary case

Stop and restart with pending callbacks and verify stale results are ignored.

## 3. Topology evidence

[src/core](src/core) · [tests/unit/test_network_map.cpp](tests/unit/test_network_map.cpp)

The network map must preserve the distinction between inferred relationships and observed evidence.

### 3.1 Baseline

Compare a canned inventory with its expected map labels.

### 3.2 Boundary case

Remove an observation and ensure the view no longer presents it as current.
