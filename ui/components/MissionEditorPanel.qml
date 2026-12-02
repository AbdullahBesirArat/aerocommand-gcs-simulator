pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

Rectangle {
    id: root
    required property MissionViewModel mission
    required property MissionEditorViewModel editor
    property MissionDocumentViewModel documents: null
    objectName: "missionEditorPanel"
    implicitHeight: 160
    color: Theme.panel
    border.color: Theme.border
    radius: 4
    function number(text: string): real { return text.trim().length === 0 ? NaN : Number(text.trim()); }
    function refreshFields(): void {
        latitude.text = editor.hasSelection ? String(editor.selectedLatitude) : "";
        longitude.text = editor.hasSelection ? String(editor.selectedLongitude) : "";
        altitude.text = String(editor.selectedAltitude);
        speed.text = String(editor.selectedSpeed);
        action.currentIndex = editor.selectedAction;
    }
    Component.onCompleted: refreshFields()
    Connections {
        target: root.editor
        function onSelectionChanged(): void { root.refreshFields(); }
    }
    Connections {
        target: root.mission
        function onMissionChanged(): void { name.text = root.mission.missionName; }
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 8
        spacing: 4
        Text {
            objectName: "missionDirtyLabel"
            text: "LOCAL MISSION · " + (root.editor.dirty ? "CHANGES" : "CLEAN") + " · " + root.mission.waypointCount + " WP"
            color: root.editor.dirty ? Theme.stale : Theme.text
            font.pixelSize: 12
            Layout.fillWidth: true
        }
        Text {
            objectName: "missionEditError"
            text: root.editor.errorMessage
            textFormat: Text.PlainText
            visible: text.length > 0
            color: Theme.stale
            font.pixelSize: 12
            wrapMode: Text.Wrap
            Layout.fillWidth: true
        }
        Text {
            text: "LOCAL EDIT ONLY · not uploaded to any vehicle"
            color: Theme.synthetic
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
        }
        ScrollView {
            id: scroll
            objectName: "missionEditorScroll"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            contentWidth: availableWidth
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            ColumnLayout {
                width: scroll.availableWidth
                spacing: 6
                Loader {
                    active: root.documents !== null
                    visible: active
                    Layout.fillWidth: true
                    sourceComponent: MissionDocumentControls { documents: root.documents }
                }
                MissionField { id: name; label: "NAME"; fieldName: "missionNameInput"; text: root.mission.missionName; Layout.fillWidth: true }
                Button { objectName: "renameMissionButton"; text: "Rename"; onClicked: root.editor.renameMission(name.text) }
                Text { text: (root.mission.totalDistanceMeters / 1000).toFixed(2) + " km total"; color: Theme.muted; font.pixelSize: 12 }
                ListView {
                    objectName: "editorWaypointList"
                    Layout.fillWidth: true
                    Layout.preferredHeight: 80
                    clip: true
                    model: root.mission
                    delegate: ItemDelegate {
                        id: waypoint
                        required property real waypointId
                        required property int sequence
                        required property real altitude
                        required property real segmentDistanceMeters
                        width: ListView.view.width
                        height: 28
                        text: "WP" + waypoint.sequence + "   ALT " + waypoint.altitude.toFixed(0)
                            + " m   LEG " + (waypoint.sequence === 1 ? "—" : (waypoint.segmentDistanceMeters / 1000).toFixed(2) + " km")
                        highlighted: root.editor.selectedWaypointId === waypoint.waypointId
                        palette.highlight: Theme.accent
                        onClicked: root.editor.selectWaypoint(waypoint.waypointId)
                    }
                }
                Text { text: root.editor.hasSelection ? "Selected WP" + root.editor.selectedSequence : "New waypoint fields"; color: Theme.text; font.pixelSize: 12 }
                MissionField { id: latitude; label: "LAT °"; fieldName: "waypointLatitudeInput"; Layout.fillWidth: true }
                MissionField { id: longitude; label: "LON °"; fieldName: "waypointLongitudeInput"; Layout.fillWidth: true }
                MissionField { id: altitude; label: "ALT m"; fieldName: "waypointAltitudeInput"; Layout.fillWidth: true }
                MissionField { id: speed; label: "SPD m/s"; fieldName: "waypointSpeedInput"; Layout.fillWidth: true }
                ComboBox { id: action; objectName: "waypointActionInput"; model: ["PASS", "HOLD"]; Layout.fillWidth: true }
                RowLayout {
                    Button { objectName: "manualAddButton"; text: "Append"; onClicked: root.editor.addWaypoint(root.number(latitude.text), root.number(longitude.text), root.number(altitude.text), root.number(speed.text), action.currentIndex) }
                    Button { objectName: "applyWaypointButton"; text: "Apply"; enabled: root.editor.hasSelection; onClicked: root.editor.updateSelectedWaypoint(root.number(latitude.text), root.number(longitude.text), root.number(altitude.text), root.number(speed.text), action.currentIndex) }
                }
                Button { objectName: "mapAddButton"; text: root.editor.addWaypointMode ? "Cancel placement" : "Add WP on map"; onClicked: root.editor.addWaypointMode ? root.editor.cancelAddWaypoint() : root.editor.beginAddWaypoint() }
                Text { text: "Map defaults: " + root.editor.defaultAltitude + " m / " + root.editor.defaultSpeed + " m/s / PASS"; color: Theme.muted; font.pixelSize: 12 }
                RowLayout {
                    Button { objectName: "removeWaypointButton"; text: "Remove"; enabled: root.editor.hasSelection; onClicked: root.editor.removeSelectedWaypoint() }
                    Button { objectName: "moveWaypointUpButton"; text: "Up"; enabled: root.editor.hasSelection; onClicked: root.editor.moveSelectedWaypoint(root.editor.selectedSequence - 2) }
                    Button { objectName: "moveWaypointDownButton"; text: "Down"; enabled: root.editor.hasSelection; onClicked: root.editor.moveSelectedWaypoint(root.editor.selectedSequence) }
                }
                RowLayout {
                    Button { objectName: "revertMissionButton"; text: "Revert"; onClicked: root.editor.revert() }
                    Button { objectName: "resetDemoButton"; text: "Reset demo"; onClicked: root.editor.resetDemo() }
                }
            }
        }
    }
}
