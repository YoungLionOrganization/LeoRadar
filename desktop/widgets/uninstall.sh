#!/usr/bin/env bash
set -euo pipefail
if [[ $EUID -eq 0 ]]; then exit 1; fi
case "${1:-}" in
  plasma) kpackagetool6 --type Plasma/Applet --remove xyz.younglion.leoradar ;;
  gnome)
    gnome-extensions disable leoradar@younglion.xyz || true
    d="${XDG_DATA_HOME:-$HOME/.local/share}/gnome-shell/extensions/leoradar@younglion.xyz"
    rm -f -- "$d/metadata.json" "$d/extension.js"
    rmdir -- "$d" 2>/dev/null || true ;;
  conky) rm -f -- "${XDG_CONFIG_HOME:-$HOME/.config}/leoradar/leoradar.conf" ;;
  helpers) rm -f -- "$HOME/.local/bin/leoradar-widget-status" "$HOME/.local/bin/leoradar-desktop-widget" ;;
  xfce) echo "Remove Generic Monitor from your panel." ;;
  *) echo "Usage: $0 {plasma|gnome|conky|xfce|helpers}" >&2; exit 2 ;;
esac
