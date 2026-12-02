pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Controls.Basic

Window {
    id: root
    required property TelemetryViewModel telemetry
    required property NavigationViewModel navigation
    required property MissionViewModel mission
    property MissionEditorViewModel editor: null
    property MissionDocumentViewModel documents: null
    property bool onlineMapEnabled: false
    property bool quick3dAvailable: false
    property bool no3d: false
    property string initialCameraMode: "CHASE"
    readonly property string observedTelemetryState: telemetry.telemetryState
    readonly property double observedAltitude: telemetry.altitude
    readonly property double observedSequence: telemetry.sequence
    readonly property double observedSimulationTime: telemetry.simulationTime
    readonly property bool editing: editor !== null && editor.editingEnabled
    readonly property string clockText: telemetry.hasTelemetry ? "T+" + telemetry.simulationTime.toFixed(1) + " s" : "T+—"
    readonly property string packetText: telemetry.validPackets + " / " + telemetry.invalidPackets

    width: 1280
    height: 720
    property alias cameraInsetMode: centerCanvas.cameraInsetMode
    property real syntheticGroundExtent: 0
    minimumWidth: 1280
    minimumHeight: 720
    visible: true
    title: "AeroCommand — Navigation Cockpit"
    color: Theme.background

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.compactSpacing
        spacing: Theme.compactSpacing

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 48
            radius: Theme.radius
            color: Theme.surfaceRaised
            border.color: Theme.border
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                spacing: Theme.spacing
                Text {
                    text: "AEROCOMMAND · GCS"
                    color: Theme.text
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.titleSize
                    font.weight: Font.DemiBold
                }
                Rectangle {
                    implicitWidth: provenance.implicitWidth + 20
                    implicitHeight: 28
                    radius: Theme.chipRadius
                    color: Theme.background
                    border.color: Theme.synthetic
                    Text {
                        id: provenance
                        anchors.centerIn: parent
                        text: "SIMULATION ONLY"
                        color: Theme.synthetic
                        font.family: Theme.fontFamily
                        font.pixelSize: Theme.labelSize
                        font.bold: true
                    }
                }
                StatusBadge {
                    objectName: "telemetryStateIndicator"
                    telemetryState: root.telemetry.telemetryState
                }
                Item { Layout.fillWidth: true }
                Text {
                    text: root.clockText + "   SEQ " + (root.telemetry.hasTelemetry ? root.telemetry.sequence : "—")
                        + "   PKTS " + root.packetText
                    color: Theme.text
                    font.family: Theme.monoFamily
                    font.pixelSize: Theme.bodySize
                }
                Button {
                    objectName: "editMissionButton"
                    visible: root.editor !== null
                    text: root.editing ? "CLOSE EDITOR" : "EDIT MISSION"
                    font.family: Theme.fontFamily
                    font.pixelSize: Theme.labelSize
                    palette.button: Theme.background
                    palette.buttonText: Theme.text
                    onClicked: if (root.editor) root.editor.setEditingEnabled(!root.editing)
                }
            }
        }

        Text {
            objectName: "telemetryError"
            text: root.telemetry.error
            textFormat: Text.PlainText
            visible: text.length > 0
            color: Theme.danger
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            Layout.fillWidth: true
            Layout.preferredHeight: 18
            elide: Text.ElideRight
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: true
            spacing: Theme.compactSpacing
            CenterCanvas {
                id: centerCanvas
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 480
                Layout.minimumHeight: 300
                Layout.preferredWidth: 620
                telemetry: root.telemetry
                navigation: root.navigation
                mission: root.mission
                quick3dAvailable: root.quick3dAvailable
                no3d: root.no3d
                initialCameraMode: root.initialCameraMode
            }
            NavigationMap {
                terrainExtent: root.syntheticGroundExtent
                objectName: "navigationMap"
                Layout.fillWidth: true
                Layout.fillHeight: true
                Layout.minimumWidth: 440
                Layout.preferredWidth: 440
                navigation: root.navigation
                mission: root.mission
                editor: root.editor
                telemetryState: root.telemetry.telemetryState
                onlineEnabled: root.onlineMapEnabled
            }
            TelemetryPane {
                Layout.preferredWidth: root.width < 1500 ? 300 : 360
                Layout.minimumWidth: 300
                Layout.fillHeight: true
                telemetry: root.telemetry
            }
        }

        RowLayout {
            Layout.fillWidth: true
            Layout.fillHeight: false
            Layout.preferredHeight: Math.min(220, 168 + Math.max(0, root.height - 720) * 52 / 360)
            spacing: Theme.compactSpacing
            Item {
                Layout.preferredWidth: root.width * 0.4
                Layout.fillHeight: true
                MissionSummary {
                    anchors.fill: parent
                    visible: !root.editing
                    mission: root.mission
                    editor: root.editor
                }
                Loader {
                    anchors.fill: parent
                    active: root.editing
                    visible: active
                    sourceComponent: MissionEditorPanel {
                        mission: root.mission
                        editor: root.editor
                        documents: root.documents
                    }
                }
            }
            EventTimeline {
                Layout.fillWidth: true
                Layout.fillHeight: true
                telemetry: root.telemetry
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.preferredHeight: 22
            verticalAlignment: Text.AlignVCenter
            text: "Synthetic telemetry · localhost UDP · unauthenticated · not flight-certified"
            color: Theme.muted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
        }
    }
}
