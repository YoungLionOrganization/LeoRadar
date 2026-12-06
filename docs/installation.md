# Installing LeoRadar

Extract the ZIP matching your operating system and processor architecture. The source archive is provided separately.

- **Linux:** install your distribution's Qt 6 Widgets/Network runtime (Qt 6.8 or newer recommended for the official Qt 6.8.3 build), platform plugins, and iputils. The ZIP is not an AppImage. Its binary is built on Ubuntu 24.04 and may not run on older distributions with incompatible glibc. On Arch/CachyOS install `qt6-base qt6-svg iputils`; on Ubuntu 24.04 install `libqt6widgets6 libqt6network6 libqt6svg6 qt6-qpa-plugins iputils-ping` and use a compatible Qt build; building from source is recommended if the distro Qt is older. Run `bin/leoradar` from the extracted directory.
- **Windows:** extract the complete archive and run `bin/leoradar.exe`. Install the official Microsoft Visual C++ redistributable matching the architecture if required. Do not separate the executable from its Qt DLLs/plugins.
- **macOS:** extract and open `leoradar.app`. v0.1.0 builds are not notarized or Developer ID signed; use only trusted builds and verify the published digest. If macOS blocks the app, consult its normal security prompts rather than disabling system-wide protections.

Optional Linux measurement tools: `iw`, `openssh`, `lldpd` (running readable daemon). Only configure SSH access for equipment you are authorized to manage. No automatic coordinates are promised without calibrated measurements.

The application stores network history, floor plans and settings locally. Delete history in the application; uninstalling binaries does not automatically remove local data. The exact Qt release used by the build workflow is 6.8.3; upstream Qt source archives and licensing information are at https://download.qt.io/archive/qt/6.8/6.8.3/ and https://www.qt.io/licensing/. The corresponding Qt runtime source archive is a separate release asset; the Windows and macOS ZIPs include original license texts and third-party notices.

See the README for building from source. Native installers and package repositories are planned separately.

## Native Linux packages

The release candidate builds DEB packages using Debian 13 and RPM packages using Fedora 43 for x86-64 and ARM64. Install with `sudo apt install ./leoradar-*.deb` or `sudo dnf install ./leoradar-*.rpm` on the matching supported distribution. The packages use distribution Qt libraries, not bundled Qt. The archive is built and tested separately. For Debian 13/Fedora 43 prefer the native package over a generic Linux ZIP. On Arch/CachyOS, from a reviewed checkout, run `bash packaging/arch/build-local.sh` as a normal user and install the resulting `.pkg.tar.zst` with `sudo pacman -U`. These packages are not yet published to YoungLion package repositories or AUR; do not assume repository signing credentials are configured.

## Optional desktop widgets

Linux packages include widget files and status helper. See [desktop-widgets.md](desktop-widgets.md) for installation and compatibility.

YoungLionAssets icons use Qt SVG; source builds require the distribution Qt SVG development module (`qt6-svg-dev` on Debian, `qt6-qtsvg-devel` on Fedora, `qt6-svg` on Arch). Their MIT notice is installed alongside the LeoRadar license.

## Build or update from a checkout (Linux/macOS)

Install CMake, a C++ compiler, Ninja (optional), Qt Base and Qt SVG development packages. From the repository root, use `bash build.sh` for configure/build/test/run, or `bash build.sh --no-run` for CI. To update: `git pull --ff-only origin main && bash build.sh`. The script fails immediately on a configure/build/test failure and does not remove existing build files. If a cache is incompatible, use a new directory with `env LEORADAR_BUILD_DIR="$PWD/build-clean" bash build.sh`.

### Qt development diagnostics

The filter proxy uses beginFilterChange/endFilterChange on Qt 6.10 and later and the compatible legacy API on Qt 6.4–6.9. On CachyOS/Arch, `sudo pacman -S --needed vulkan-headers` resolves the optional Qt WrapVulkanHeaders discovery message. These are development headers, not a required LeoRadar runtime dependency. The OpenGL viewport does not use Vulkan; do not suppress missing dependency diagnostics globally.
