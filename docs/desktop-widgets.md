# Desktop widgets (Linux, experimental)

Enable **Settings → Share summary with desktop widgets** in LeoRadar, then start live monitoring. Sharing defaults to off. Widgets read an atomic aggregate snapshot in the private XDG runtime directory every two to three seconds; no IP, MAC, hostname or floor plan is shared. The reader rejects nonprivate, malformed, oversized, symlinked and stale (older than eight seconds) files. Closing the application or disabling sharing removes the owned file. Widgets do not initiate scans and do not keep LeoRadar running.

Install Python 3, then run as your desktop user, without sudo:
```bash
bash desktop/widgets/install.sh plasma
```
Native packages also ship the sources at /usr/share/leoradar/widgets/install.sh and the executable helpers in the binary directory. Shell extensions are not automatically enabled.

| Desktop | Install argument | Integration |
|---|---|---|
| KDE Plasma 6 | plasma | Native panel/desktop plasmoid |
| GNOME Shell 45–50 (target versions) | gnome | Native top-panel indicator and popup |
| Xfce | xfce | Generic Monitor panel plugin |
| Cinnamon, MATE, LXQt and others | portable | Independent optional Tk window |
| Conky-capable session | conky | Conky display |

Plasma: install kpackagetool6 and the Plasma5Support QML module from your distribution; Add Widgets → LeoRadar Monitor. The helper must be on the Plasma session PATH. For a per-user installation, ensure ~/.local/bin is on PATH in that session.
GNOME: after installing, run `gnome-extensions enable leoradar@younglion.xyz`; log out/in if needed.
Xfce: install xfce4-genmon-plugin, add Generic Monitor and set command to `leoradar-widget-status --format genmon` (or its absolute path), period 3 seconds.
Conky: install conky, run `conky -c ~/.config/leoradar/leoradar.conf`. Ensure the helper is on PATH.
Portable: install Tkinter (e.g. tk on Arch or python3-tk on Debian), run `~/.local/bin/leoradar-desktop-widget`. Positioning/always-on-top on Wayland is compositor-dependent; this is not a native Cinnamon desklet or MATE panel applet.

Diagnose with `leoradar-widget-status --format json`. Null means no fresh valid data. Run both programs in the same user session and verify sharing. Uninstall via `bash desktop/widgets/uninstall.sh plasma` (replace argument as appropriate); use helpers to remove per-user helper scripts after removing integrations.

These are experimental integrations. Automated tests cover snapshot/reader validation; real shell sessions and compositor behavior still require acceptance testing.
