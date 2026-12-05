# Third-party runtime notices

The Windows and macOS release archives contain dynamically linked Qt 6.8.3
libraries and plugins from the official Qt binary distribution. Qt is copyright
The Qt Company Ltd. and other contributors. Qt Core, GUI, Widgets, Network,
SVG and translations are distributed under their applicable open-source terms;
see the original license texts in the accompanying qt-licenses directory and
the upstream per-component copyright notices. The project itself is GPL-3.0-only.

The matching release asset named `leoradar-<tag>-qt-runtime-source.tar` contains
the unmodified official QtBase, QtSvg and QtTranslations 6.8.3 source archives,
including bundled third-party sources, copyright notices and build metadata.
The source archive checksums are verified against the official Qt download site.
The LeoRadar source archive contains its build and deployment scripts.

Upstream resources:
- https://download.qt.io/archive/qt/6.8/6.8.3/submodules/
- https://doc.qt.io/qt-6.8/licensing.html
- https://doc.qt.io/qt-6.8/licenses-used-in-qt.html
- https://www.qt.io/development/open-source-lgpl-obligations

The Windows packages rely on the separately installed Microsoft Visual C++
redistributable if needed; the deployment excludes the optional software OpenGL
renderer and system D3D compiler. Linux packages use distribution Qt packages.
Users may rebuild LeoRadar and Qt from source and replace the dynamically
linked libraries subject to their applicable licenses. This document is an
inventory aid, not a substitute for reviewing the actual redistributable files.
