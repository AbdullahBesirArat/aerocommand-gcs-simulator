pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root
    required property TelemetryViewModel telemetry
    property string previousState: ""
    property string previousPhase: ""

    Component.onCompleted: {
        previousState = telemetry.telemetryState;
        previousPhase = telemetry.hasTelemetry ? telemetry.flightMode : "";
    }
    color: Theme.surface
    radius: Theme.radius
    border.color: Theme.border

    function logEvent(message: string): void {
        events.insert(0, {
            timestamp: telemetry.hasTelemetry ? "T+" + telemetry.simulationTime.toFixed(1) + " s" : "T+—",
            message: message
        });
        if (events.count > 50)
            events.remove(50);
    }
    function recordSnapshot(): void {
        const state = telemetry.telemetryState;
        const phase = telemetry.hasTelemetry ? telemetry.flightMode : "";
        if (state !== previousState)
            logEvent("Telemetry · " + state);
        if (phase !== previousPhase && phase.length > 0)
            logEvent("Flight phase · " + phase);
        previousState = state;
        previousPhase = phase;
    }

    Connections {
        target: root.telemetry
        function onSnapshotApplied(): void { root.recordSnapshot(); }
    }
    ListModel { id: events }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.compactSpacing
        spacing: 6
        Text {
            text: "EVENT TIMELINE"
            color: Theme.muted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.bold: true
        }
        RowLayout {
            Layout.fillWidth: true
            spacing: 4
            Repeater {
                model: ["Idle", "Climb", "Cruise", "GentleTurn", "Descent", "Landed"]
                delegate: Rectangle {
                    id: phase
                    required property string modelData
                    readonly property bool current: root.telemetry.hasTelemetry && root.telemetry.flightMode === modelData
                    Layout.fillWidth: true
                    Layout.preferredWidth: 100
                    Layout.minimumWidth: phaseLabel.implicitWidth + 8
                    Layout.preferredHeight: 27
                    radius: Theme.radius
                    color: Theme.surfaceRaised
                    border.color: current ? (root.telemetry.telemetryState === "Live" ? Theme.live : Theme.stale) : Theme.border
                    Text {
                        id: phaseLabel
                        anchors.centerIn: parent
                        text: phase.modelData === "GentleTurn" ? "Gentle Turn" : phase.modelData
                        color: phase.current ? phase.border.color : Theme.muted
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.labelSize
                    }
                }
            }
        }
        Item {
            id: logViewport
            Layout.fillWidth: true
            Layout.fillHeight: true
            ListView {
                id: log
                readonly property int rowHeight: 22
                width: logViewport.width
                height: Math.floor(logViewport.height / rowHeight) * rowHeight
                snapMode: ListView.SnapToItem
                clip: true
                model: events
                boundsBehavior: Flickable.StopAtBounds
                delegate: RowLayout {
                    id: eventRow
                    required property string timestamp
                    required property string message
                    width: log.width
                    height: log.rowHeight
                    spacing: Theme.spacing
                    Text {
                        Layout.preferredWidth: 100
                        text: eventRow.timestamp
                        color: Theme.muted
                        font.family: Theme.monoFamily
                        font.pixelSize: Theme.labelSize
                    }
                    Text {
                        Layout.fillWidth: true
                        text: eventRow.message
                        elide: Text.ElideRight
                        color: Theme.text
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.labelSize
                    }
                }
            }
        }
    }
}
