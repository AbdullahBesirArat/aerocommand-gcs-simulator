import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root
    required property TelemetryViewModel telemetry
    readonly property bool stale: telemetry.telemetryState === "Stale"
    property double packetTime: 0
    property double packetAge: -1
    property double lastSequence: 0
    property double lastValidCount: 0
    property double lastAircraft: 0
    property real packetRate: 0

    Connections {
        target: root.telemetry
        function onSnapshotApplied() {
            if (!root.telemetry.hasTelemetry || root.lastValidCount === root.telemetry.validPackets)
                return;
            root.lastValidCount = root.telemetry.validPackets;
            const age = root.telemetry.packetAgeMs();
            root.packetAge = age;
            if (age < 0)
                return;
            const receivedAt = Date.now() - age;
            const delta = (root.telemetry.sequence - root.lastSequence + 4294967296) % 4294967296;
            if (root.packetTime > 0 && receivedAt > root.packetTime && delta > 0 && delta < 2147483648 && root.lastAircraft === root.telemetry.aircraftId)
                root.packetRate = 1000 * delta / (receivedAt - root.packetTime);
            else
                root.packetRate = 0;
            root.lastAircraft = root.telemetry.aircraftId;
            root.lastSequence = root.telemetry.sequence;
            root.packetTime = receivedAt;
        }
    }
    Timer {
        interval: 100
        running: root.telemetry.hasTelemetry
        repeat: true
        onTriggered: root.packetAge = root.telemetry.packetAgeMs()
    }

    color: Theme.surface
    radius: Theme.radius
    border.color: Theme.border

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.compactSpacing
        spacing: 4

        RowLayout {
            Layout.fillWidth: true
            Text {
                Layout.fillWidth: true
                text: "TELEMETRY"
                color: Theme.muted
                font.family: Theme.fontFamily
                font.pixelSize: Theme.labelSize
                font.bold: true
            }
            Text {
                text: root.stale ? "◷ LAST KNOWN" : root.telemetry.hasTelemetry ? "● LIVE" : "○ WAITING"
                color: root.stale ? Theme.stale : root.telemetry.hasTelemetry ? Theme.live : Theme.waiting
                font.family: Theme.fontFamily
                font.pixelSize: Theme.labelSize
                font.bold: true
            }
        }

        ArtificialHorizon {
            objectName: "attitudeInstrument"
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.minimumHeight: 128
            Layout.preferredHeight: 220
            compact: true
            pitch: root.telemetry.pitch
            roll: root.telemetry.roll
            hasData: root.telemetry.hasTelemetry
            opacity: root.stale ? 0.55 : 1
        }
        GridLayout {
            columns: 2
            Layout.fillWidth: true
            columnSpacing: 4
            rowSpacing: 4
            opacity: root.stale ? 0.55 : 1

            Altimeter {
                objectName: "altitudeInstrument"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 58
                compact: true
                altitude: root.telemetry.altitude
                hasData: root.telemetry.hasTelemetry
            }
            AirspeedIndicator {
                objectName: "speedInstrument"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 58
                compact: true
                groundSpeed: root.telemetry.groundSpeed
                hasData: root.telemetry.hasTelemetry
            }
            VerticalSpeedIndicator {
                objectName: "verticalSpeedInstrument"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 58
                compact: true
                verticalSpeed: root.telemetry.verticalSpeed
                hasData: root.telemetry.hasTelemetry
            }
            HeadingIndicator {
                objectName: "headingInstrument"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 58
                compact: true
                heading: root.telemetry.heading
                hasData: root.telemetry.hasTelemetry
            }
            BatteryIndicator {
                objectName: "batteryInstrument"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 58
                compact: true
                battery: root.telemetry.battery
                hasData: root.telemetry.hasTelemetry
            }
            GpsIndicator {
                objectName: "gpsInstrument"
                Layout.fillWidth: true
                Layout.preferredWidth: 1
                Layout.preferredHeight: 58
                compact: true
                satellites: root.telemetry.gpsSatellites
                hasData: root.telemetry.hasTelemetry
            }
        }
        Rectangle {
            Layout.fillWidth: true
            implicitHeight: linkStats.implicitHeight + 14
            color: Theme.panel
            border.color: Theme.border
            radius: Theme.radius

            ColumnLayout {
                id: linkStats
                anchors.fill: parent
                anchors.margins: 7
                spacing: 2
                Text {
                    Layout.fillWidth: true
                    elide: Text.ElideRight
                    text: "LINK  " + root.telemetry.validPackets + " valid / " + root.telemetry.invalidPackets + " invalid"
                    color: Theme.text
                    font.family: Theme.monoFamily
                    font.pixelSize: Theme.labelSize
                }
                Text {
                    Layout.fillWidth: true
                    text: root.packetAge >= 0 ? "Last packet " + Math.round(root.packetAge) + " ms ago"
                        : "No packet timestamp"
                    color: Theme.muted
                    font.family: Theme.monoFamily
                    font.pixelSize: Theme.labelSize
                }
                Text {
                    Layout.fillWidth: true
                    text: (root.packetRate > 0 ? root.packetRate.toFixed(1) : "—") + " packets/s · computed"
                    color: Theme.muted
                    font.family: Theme.monoFamily
                    font.pixelSize: Theme.labelSize
                }
            }
        }
        Text {
            Layout.fillWidth: true
            elide: Text.ElideRight
            text: "SYNTHETIC LAT/LON  " + (root.telemetry.hasTelemetry ?
                root.telemetry.latitude.toFixed(4) + "° / " + root.telemetry.longitude.toFixed(4) + "°" : "—")
            opacity: root.stale ? 0.55 : 1
            color: Theme.synthetic
            font.family: Theme.monoFamily
            font.pixelSize: Theme.labelSize
        }
    }
}
