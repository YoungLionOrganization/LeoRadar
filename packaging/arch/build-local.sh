#!/usr/bin/env bash
set -euo pipefail
root=$(git rev-parse --show-toplevel)
out=${1:-"$root/out/arch"}
mkdir -p "$out"
out=$(cd "$out" && pwd)
git -C "$root" archive --format=tar.gz --prefix=leoradar-source/ HEAD > "$out/leoradar-source.tar.gz"
checksum=$(sha256sum "$out/leoradar-source.tar.gz" | cut -d' ' -f1)
version=$(python3 -c 'import json,sys;print(json.load(open(sys.argv[1]))["tag"][1:].replace("-","_"))' "$root/releases/release.json")
sed -e "s/CHECKSUM_PLACEHOLDER/$checksum/" -e "s/^pkgver=.*/pkgver=$version/" "$root/packaging/arch/PKGBUILD" > "$out/PKGBUILD"
cd "$out"
makepkg --cleanbuild --syncdeps
