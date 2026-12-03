#!/usr/bin/env bash
set -euo pipefail
if [[ $EUID -eq 0 ]]; then echo "Run as your normal desktop user, not root." >&2; exit 1; fi
here=$(cd -- "$(dirname -- "$0")" && pwd)
data="${XDG_DATA_HOME:-$HOME/.local/share}"
case "${1:-}" in plasma|gnome|xfce|conky|portable) ;; *) echo "Usage: $0 {plasma|gnome|xfce|conky|portable}" >&2; exit 2;; esac
mkdir -p "$HOME/.local/bin"
install -m 755 "$here/leoradar-widget-status" "$here/leoradar-desktop-widget" "$HOME/.local/bin/"
case "$1" in
  plasma)
    command -v kpackagetool6 >/dev/null || { echo "Install KDE Plasma 6 / kpackage tools." >&2; exit 1; }
    if kpackagetool6 --type Plasma/Applet --show xyz.younglion.leoradar >/dev/null 2>&1; then
      kpackagetool6 --type Plasma/Applet --upgrade "$here/plasma"
    else
      kpackagetool6 --type Plasma/Applet --install "$here/plasma"
    fi
    echo "Add LeoRadar Monitor from Plasma's Add Widgets menu."
    echo "Ensure ~/.local/bin is in the Plasma session PATH."
    ;;
  gnome)
    dest="$data/gnome-shell/extensions/leoradar@younglion.xyz"
    mkdir -p "$dest"
    install -m 644 "$here/gnome/metadata.json" "$here/gnome/extension.js" "$dest/"
    echo "Log out/in if needed; run: gnome-extensions enable leoradar@younglion.xyz"
    ;;
  conky)
    dest="${XDG_CONFIG_HOME:-$HOME/.config}/leoradar"
    mkdir -p "$dest"
    install -m 644 "$here/conky/leoradar.conf" "$dest/"
    echo "Run: conky -c \"$dest/leoradar.conf\""
    ;;
  xfce) echo "Add Generic Monitor to your panel. Command: $HOME/.local/bin/leoradar-widget-status --format genmon ; period: 3 seconds." ;;
  portable) echo "Run: $HOME/.local/bin/leoradar-desktop-widget" ;;
esac
