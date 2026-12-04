import QtQuick
import QtQuick.Controls
import QtQuick.Layouts

ApplicationWindow {
    id: root
    required property var monitor
    visible: true
    width: 960
    height: 640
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
        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: 16

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#172530"
                radius: 8
                Label {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 12
                    text: "Filtered waveform"
                    color: "#8fa5b8"
                }
                Canvas {
                    id: waveformCanvas
                    anchors.fill: parent
                    anchors.margins: 16
                    anchors.topMargin: 42
                    property var values: root.monitor.waveform
                    onValuesChanged: requestPaint()
                    onPaint: {
                        const context = getContext("2d")
                        context.clearRect(0, 0, width, height)
                        if (!values || values.length < 2)
                            return
                        let maximum = 0.000001
                        for (let index = 0; index < values.length; ++index)
                            maximum = Math.max(maximum, Math.abs(values[index]))
                        context.strokeStyle = "#66d9a6"
                        context.lineWidth = 2
                        context.beginPath()
                        for (let index = 0; index < values.length; ++index) {
                            const x = index * width / (values.length - 1)
                            const y = height / 2 - values[index] * height * 0.45 / maximum
                            if (index === 0)
                                context.moveTo(x, y)
                            else
                                context.lineTo(x, y)
                        }
                        context.stroke()
                    }
                }
            }

            Rectangle {
                Layout.fillWidth: true
                Layout.fillHeight: true
                color: "#172530"
                radius: 8
                Label {
                    anchors.left: parent.left
                    anchors.top: parent.top
                    anchors.margins: 12
                    text: "Frequency spectrum (0–252 Hz)"
                    color: "#8fa5b8"
                }
                Canvas {
                    id: spectrumCanvas
                    anchors.fill: parent
                    anchors.margins: 16
                    anchors.topMargin: 42
                    property var values: root.monitor.spectrum
                    onValuesChanged: requestPaint()
                    onPaint: {
                        const context = getContext("2d")
                        context.clearRect(0, 0, width, height)
                        if (!values || values.length === 0)
                            return
                        let maximum = 0.000001
                        for (let index = 0; index < values.length; ++index)
                            maximum = Math.max(maximum, values[index])
                        const barWidth = width / values.length
                        context.fillStyle = "#6ea8fe"
                        for (let index = 0; index < values.length; ++index) {
                            const barHeight = values[index] * height * 0.9 / maximum
                            context.fillRect(index * barWidth, height - barHeight,
                                             Math.max(1, barWidth - 1), barHeight)
                        }
                    }
                }
            }
        }
        Label { text: "Read-only simulated equipment telemetry"; color: "#718596" }
    }
}
