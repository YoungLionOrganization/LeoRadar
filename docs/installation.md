# Installing LeoRadar Alpha

Extract the ZIP matching your operating system and processor architecture. The source archive is provided separately.

- **Linux:** install your distribution's Qt 6 Widgets/Network runtime (Qt 6.8 or newer recommended for the official Qt 6.8.3 build), platform plugins, and iputils. The ZIP is not an AppImage. Its binary is built on Ubuntu 24.04 and may not run on older distributions with incompatible glibc. On Arch/CachyOS install `qt6-base iputils`; on Ubuntu 24.04 install `libqt6widgets6 libqt6network6 qt6-qpa-plugins iputils-ping` and use a compatible Qt build; building from source is recommended if the distro Qt is older. Run `bin/leoradar` from the extracted directory.
- **Windows:** extract the complete archive and run `bin/leoradar.exe`. Install the official Microsoft Visual C++ redistributable matching the architecture if required. Do not separate the executable from its Qt DLLs/plugins.
- **macOS:** extract and open `leoradar.app`. Alpha builds are not notarized or Developer ID signed; use only trusted builds and verify the published digest. If macOS blocks the app, consult its normal security prompts rather than disabling system-wide protections.

Optional Linux measurement tools: `iw`, `openssh`, `lldpd` (running readable daemon). Only configure SSH access for equipment you are authorized to manage. No automatic coordinates are promised without calibrated measurements.

The application stores network history, floor plans and settings locally. Delete history in the application; uninstalling binaries does not automatically remove local data. The exact Qt release used by the build workflow is 6.8.3; upstream Qt source archives and licensing information are at https://download.qt.io/archive/qt/6.8/6.8.3/ and https://www.qt.io/licensing/. Distribution of bundled Qt binaries must include applicable third-party notices and corresponding source arrangements before public publication.

See the README for building from source. Native installers and package repositories are planned separately.
