# LeoRadar

**LeoRadar** is a cross-platform desktop application for discovering devices on your local IPv4 network. It is developed by YoungLionOrganization with C++20 and Qt 6.

> Current status: early development. The first milestone provides interface detection, manual CIDR input, concurrent ICMP ping discovery, live incremental device results, and automated CIDR unit tests.

## Features

- Detect active local IPv4 interfaces and suggest their network range.
- Scan an automatically detected network or a manually entered IPv4 CIDR.
- Discover responding hosts using ICMP echo requests.
- Resolve hostnames where reverse DNS is available.
- Run probes concurrently with a bounded worker pool.
- Cancel an active scan.
- Modern dark Qt Widgets interface.

## Scope and safety

LeoRadar is intended for networks you own or are explicitly authorized to assess. Only scan networks for which you have permission.

The initial scanner accepts IPv4 prefixes from `/20` through `/30` and limits a scan to 4,094 host addresses. ICMP filtering can cause devices to be missed; a missing result does not prove that a device is offline. Later milestones will add ARP-based discovery and optional TCP service checks.

## Technology

- C++20
- Qt 6 (Widgets, Network, Concurrent)
- CMake 3.21+
- CTest

## Build

Install a C++ compiler, CMake, Ninja or Make, and the Qt 6 development packages for Widgets, Network, and Concurrent.

### Linux (CachyOS / Arch Linux)

```bash
sudo pacman -S --needed base-devel cmake ninja qt6-base iputils

git clone https://github.com/YoungLionOrganization/LeoRadar.git
cd LeoRadar
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/leoradar
```

### Ubuntu / Debian

```bash
sudo apt install build-essential cmake ninja-build qt6-base-dev iputils-ping
git clone https://github.com/YoungLionOrganization/LeoRadar.git
cd LeoRadar
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
./build/leoradar
```

### Run tests

```bash
ctest --test-dir build --output-on-failure
```

## Project layout

```text
src/
  main.cpp
  mainwindow.h
  mainwindow.cpp
  scanner.h
  scanner.cpp
CMakeLists.txt
LICENSE
```

## Roadmap

- [x] Qt 6 application skeleton and dark desktop UI
- [x] Automatic IPv4 interface detection
- [x] Manual IPv4 CIDR input and bounded concurrent ping scan
- [x] Scan cancellation and hostname display
- [ ] ARP discovery for hosts that do not answer ICMP
- [ ] TCP port checks with user-selectable port profiles
- [ ] MAC address and vendor identification
- [ ] Export results to CSV and JSON
- [ ] Packaging for Linux, Windows, and macOS
- [ ] Automated IPv4 CIDR scanner unit tests (CI verification pending)
- [ ] Discovery integration tests

## License

LeoRadar is licensed under the **GNU General Public License v3.0 only (GPL-3.0-only)**. See [LICENSE](LICENSE) for the complete license text.
