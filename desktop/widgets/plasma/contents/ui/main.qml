import QtQuick
import QtQuick.Layouts
import org.kde.plasma.plasmoid
import org.kde.plasma.components as PC
import org.kde.plasma.plasma5support as P5S
import org.kde.kirigami as Kirigami

PlasmoidItem {
    id: root
    property var status: null
    property string command: "leoradar-widget-status --format json"
    property string stateText: !status ? i18n("No live data") : status.scanning ? i18n("Scanning") : status.monitoring ? i18n("Monitoring") : i18n("Idle")
    toolTipMainText: "LeoRadar"
    toolTipSubText: stateText
    P5S.DataSource {
        id: reader
        engine: "executable"
        connectedSources: [root.command]
        interval: 3000
        onNewData: function(sourceName, data) {
            try {
                const parsed = JSON.parse(data["stdout"] || "null")
                root.status = parsed && parsed.schema === 1 ? parsed : null
            } catch (e) {
                root.status = null
            }
        }
    }
    Timer {
        interval: 1000
        repeat: true
        running: true
        onTriggered: {
            if (root.status && Date.now() - root.status.updatedMs > 8000)
                root.status = null
        }
    }
    compactRepresentation: MouseArea {
        Layout.minimumWidth: compact.implicitWidth + 8
        Layout.minimumHeight: compact.implicitHeight
        onClicked: root.expanded = !root.expanded
        PC.Label {
            id: compact
            anchors.centerIn: parent
            text: root.status ? "LR " + root.status.reachable + "/" + root.status.devices : "LR —"
            color: root.status && root.status.monitoring ? Kirigami.Theme.positiveTextColor : Kirigami.Theme.textColor
        }
    }
    fullRepresentation: ColumnLayout {
        Layout.minimumWidth: 210
        Layout.minimumHeight: 175
        spacing: 6
        PC.Label { text: "LeoRadar"; font.bold: true; color: "#D4AF37" }
        PC.Label { text: root.stateText; wrapMode: Text.WordWrap; Layout.fillWidth: true }
        PC.Label { text: root.status ? i18n("Reachable: %1 / %2", root.status.reachable, root.status.devices) : i18n("Open LeoRadar and enable widget sharing"); wrapMode: Text.WordWrap; Layout.fillWidth: true }
        PC.ProgressBar { Layout.fillWidth: true; from: 0; to: Math.max(1, root.status ? root.status.devices : 1); value: root.status ? root.status.reachable : 0 }
        PC.Label { text: root.status ? i18n("Not seen: %1 · Unknown: %2", root.status.missed, root.status.unknown) : "—" }
        PC.Label { text: root.status && root.status.averageLatencyMs !== null ? i18n("Average latency: %1 ms", root.status.averageLatencyMs.toFixed(1)) : i18n("Average latency: —") }
        PC.Label { text: root.status ? i18n("Rounds: %1", root.status.rounds) : "—" }
        PC.Label { visible: !!root.status && root.status.nextSeconds >= 0; text: root.status ? i18n("Next scan: %1 s", root.status.nextSeconds) : "" }
        Item { Layout.fillHeight: true }
    }
}
