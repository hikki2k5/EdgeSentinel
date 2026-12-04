import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    required property var monitor
    visible: true
    width: 720
    height: 420
    title: "EdgeSentinel Monitor"
    color: "#101820"

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 28
        spacing: 18

        Label {
            text: root.monitor.connected ? (root.monitor.stale ? "CONNECTED · STALE" : "CONNECTED") : "DISCONNECTED"
            color: root.monitor.connected && !root.monitor.stale ? "#66d9a6" : "#ffb454"
            font.pixelSize: 18
        }
        Label {
            text: root.monitor.stale ? "UNKNOWN" : root.monitor.equipment
            color: text === "NORMAL" ? "#66d9a6" : text === "WARNING" ? "#ff6b6b" : "#aab7c4"
            font.pixelSize: 54
            font.bold: true
        }
        GridLayout {
            columns: 2
            columnSpacing: 32
            rowSpacing: 12
            Label { text: "RMS"; color: "#8fa5b8" }
            Label { text: root.monitor.rms.toFixed(4); color: "white" }
            Label { text: "Peak"; color: "#8fa5b8" }
            Label { text: root.monitor.peak.toFixed(4); color: "white" }
            Label { text: "Queue"; color: "#8fa5b8" }
            Label { text: root.monitor.queueDepth + " / " + root.monitor.queueCapacity; color: "white" }
            Label { text: "Average latency"; color: "#8fa5b8" }
            Label { text: root.monitor.latencyUs + " µs"; color: "white" }
        }
        Item { Layout.fillHeight: true }
        Label { text: "Read-only simulated equipment telemetry"; color: "#718596" }
    }
}
