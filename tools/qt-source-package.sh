#!/usr/bin/env bash
set -euo pipefail
prefix="$1"
mkdir -p qt-source qt-licenses dist
base=https://download.qt.io/archive/qt/6.8/6.8.3/submodules
cat > qt-source/SHA256SUMS <<'SUMS'
56001b905601bb9023d399f3ba780d7fa940f3e4861e496a7c490331f49e0b80  qtbase-everywhere-src-6.8.3.tar.xz
35eb516460f00f264eb504baa253432384351cf23fb9980a5857190e8deef438  qtsvg-everywhere-src-6.8.3.tar.xz
c3c61d79c3d8fe316a20b3617c64673ce5b5519b2e45535f49bee313152fa531  qttranslations-everywhere-src-6.8.3.tar.xz
SUMS
for module in qtbase qtsvg qttranslations; do
    file="$module-everywhere-src-6.8.3.tar.xz"
    curl --fail --location --retry 3 --max-time 180 "$base/$file" -o "qt-source/$file"
done
(cd qt-source && sha256sum -c SHA256SUMS)
for module in qtbase qtsvg qttranslations; do
    file="$module-everywhere-src-6.8.3.tar.xz"
    mkdir -p "qt-licenses/$module"
    tar -xJf "qt-source/$file" -C "qt-licenses/$module" --strip-components=2 --wildcards '*/LICENSES/*'
    test -n "$(find "qt-licenses/$module" -type f -print -quit)"
done
cp docs/third-party-notices.md qt-source/
tar -cf "dist/$prefix-qt-runtime-source.tar" -C qt-source .
