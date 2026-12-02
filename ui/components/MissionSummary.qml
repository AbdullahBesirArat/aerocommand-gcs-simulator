pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

Rectangle {
    id: root
    required property MissionViewModel mission
    property MissionEditorViewModel editor: null
    objectName: "missionSummary"
    color: Theme.surface
    border.color: Theme.border
    radius: Theme.radius

    readonly property int rowHeight: 22
    component TableRow: Row {
        id: tableRow
        required property list<string> cells
        property color ink: Theme.text
        Repeater {
            model: tableRow.cells
            Text {
                required property int index
                required property string modelData
                width: tableRow.width / 4
                height: tableRow.height
                text: modelData
                color: tableRow.ink
                leftPadding: 4
                rightPadding: 4
                horizontalAlignment: index === 0 ? Text.AlignLeft : Text.AlignRight
                verticalAlignment: Text.AlignVCenter
                font.family: Theme.monoFamily
                font.pixelSize: Theme.labelSize
                elide: Text.ElideRight
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.margins: Theme.compactSpacing
        spacing: 4
        Text {
            text: "MISSION"
            color: Theme.muted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.bold: true
        }
        Text {
            objectName: "missionNameLabel"
            text: root.mission.hasMission ? root.mission.missionName : "No mission loaded"
            textFormat: Text.PlainText
            color: Theme.text
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        Text {
            objectName: "missionDistanceLabel"
            text: root.mission.waypointCount + " WP · " + (root.mission.totalDistanceMeters / 1000).toFixed(2) + " km total"
            color: Theme.muted
            font.family: Theme.monoFamily
            font.pixelSize: Theme.labelSize
            elide: Text.ElideRight
            Layout.fillWidth: true
        }
        TableRow {
            Layout.fillWidth: true
            Layout.rightMargin: 12
            Layout.preferredHeight: root.rowHeight
            cells: ["WP", "ALT (m)", "LEG (km)", "CUM (km)"]
            ink: Theme.muted
        }
        Item {
            id: listSpace
            Layout.fillWidth: true
            Layout.fillHeight: true
            ListView {
                id: waypoints
                objectName: "missionWaypointList"
                width: listSpace.width
                height: Math.max(0, Math.floor(listSpace.height / root.rowHeight) * root.rowHeight)
                snapMode: ListView.SnapToItem
                clip: true
                model: root.mission
                boundsBehavior: Flickable.StopAtBounds
                ScrollBar.vertical: ScrollBar {
                    policy: waypoints.contentHeight > waypoints.height ? ScrollBar.AlwaysOn : ScrollBar.AlwaysOff
                }
                delegate: Rectangle {
                    id: waypoint
                    required property int index
                    required property real cumulativeDistanceMeters
                    required property int sequence
                    required property real waypointId
                    required property real altitude
                    required property real segmentDistanceMeters
                    readonly property bool selected: root.editor !== null && root.editor.selectedWaypointId === waypointId
                    width: waypoints.width - 12
                    height: root.rowHeight
                    color: selected ? Theme.surfaceRaised : index % 2 ? Theme.panel : Theme.surface
                    TableRow {
                        anchors.fill: parent
                        ink: waypoint.selected ? Theme.accent : Theme.text
                        cells: [String(waypoint.sequence), waypoint.altitude.toFixed(0),
                            waypoint.sequence === 1 ? "—" : (waypoint.segmentDistanceMeters / 1000).toFixed(2),
                            (waypoint.cumulativeDistanceMeters / 1000).toFixed(2)]
                    }
                }
            }
        }
        Text {
            Layout.fillWidth: true
            wrapMode: Text.WordWrap
            text: "PLANNED ROUTE · local only · the simulator flies a fixed demo profile"
            color: Theme.synthetic
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
        }
    }
}
