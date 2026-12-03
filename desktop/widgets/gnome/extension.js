import Gio from 'gi://Gio';
import GLib from 'gi://GLib';
import St from 'gi://St';
import Clutter from 'gi://Clutter';
import {Extension, gettext as _} from 'resource:///org/gnome/shell/extensions/extension.js';
import * as Main from 'resource:///org/gnome/shell/ui/main.js';
import * as PanelMenu from 'resource:///org/gnome/shell/ui/panelMenu.js';
import * as PopupMenu from 'resource:///org/gnome/shell/ui/popupMenu.js';

export default class LeoRadarMonitor extends Extension {
    enable() {
        this._generation = (this._generation ?? 0) + 1;
        this._indicator = new PanelMenu.Button(0.0, 'LeoRadar', false);
        this._label = new St.Label({text: 'LR —', y_align: Clutter.ActorAlign.CENTER});
        this._indicator.add_child(this._label);
        this._summary = new PopupMenu.PopupMenuItem(_('No live data'), {reactive: false});
        this._detail = new PopupMenu.PopupMenuItem('—', {reactive: false});
        this._indicator.menu.addMenuItem(this._summary);
        this._indicator.menu.addMenuItem(this._detail);
        Main.panel.addToStatusArea(this.uuid, this._indicator);
        this._refresh();
        this._timer = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, 3, () => {
            this._refresh();
            return GLib.SOURCE_CONTINUE;
        });
    }

    _render(s) {
        if (!this._indicator) return;
        this._label.text = s ? 'LR ' + s.reachable + '/' + s.devices : 'LR —';
        this._summary.label.text = s ? (s.scanning ? _('Scanning') : s.monitoring ? _('Monitoring') : _('Idle'))
            + ' · ' + _('Not seen: %s').format(s.missed) : _('No live data');
        this._detail.label.text = s ? _('Average latency: %s').format(s.averageLatencyMs === null ? '—' : s.averageLatencyMs.toFixed(1) + ' ms')
            + ' · ' + _('Rounds: %s').format(s.rounds) : _('Enable widget sharing in LeoRadar');
    }

    _refresh() {
        if (this._process) return;
        const helper = GLib.find_program_in_path('leoradar-widget-status') ??
            GLib.build_filenamev([GLib.get_home_dir(), '.local', 'bin', 'leoradar-widget-status']);
        const generation = this._generation;
        try {
            const process = Gio.Subprocess.new([helper, '--format', 'json'],
                Gio.SubprocessFlags.STDOUT_PIPE | Gio.SubprocessFlags.STDERR_SILENCE);
            this._process = process;
            this._deadline = GLib.timeout_add_seconds(GLib.PRIORITY_DEFAULT, 2, () => {
                this._deadline = 0;
                process.force_exit();
                return GLib.SOURCE_REMOVE;
            });
            process.communicate_utf8_async(null, null, (source, result) => {
                if (generation !== this._generation || !this._indicator) return;
                if (this._deadline) { GLib.Source.remove(this._deadline); this._deadline = 0; }
                this._process = null;
                try {
                    const [ok, stdout] = source.communicate_utf8_finish(result);
                    this._render(ok && source.get_successful() ? JSON.parse(stdout) : null);
                } catch (_) { this._render(null); }
            });
        } catch (_) { this._process = null; this._render(null); }
    }

    disable() {
        this._generation++;
        if (this._timer) { GLib.Source.remove(this._timer); this._timer = 0; }
        if (this._deadline) { GLib.Source.remove(this._deadline); this._deadline = 0; }
        if (this._process) { this._process.force_exit(); this._process = null; }
        this._indicator?.destroy();
        this._indicator = null;
    }
}
