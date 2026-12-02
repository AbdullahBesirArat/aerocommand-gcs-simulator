import QtQuick
import QtLocation

MapQuickItem {
    id: root
    required property int sequence
    required property real waypointId
    property bool selected: false
    property bool showPill: true
    property bool belowPin: false
    readonly property int pillHeight: 28
    readonly property real pillHalfWidth: pill.width / 2
    objectName: "missionWaypoint-" + waypointId
    anchorPoint.x: pillHalfWidth
    anchorPoint.y: belowPin ? 3 : pillHeight + 19
    autoFadeIn: false
    sourceItem: Item {
        width: pill.width
        height: root.belowPin ? pill.y + pill.height : root.anchorPoint.y + 3
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: root.belowPin ? root.anchorPoint.y : pill.height
            width: 1
            height: root.belowPin ? 25 : 19
            color: Theme.route
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: root.anchorPoint.y - height / 2
            width: 5
            height: 5
            radius: 2.5
            color: Theme.route
        }
        Rectangle {
            id: pill
            visible: root.showPill
            y: root.belowPin ? root.anchorPoint.y + 25 : 0
            width: Math.max(46, label.implicitWidth + 16)
            height: root.pillHeight
            color: root.selected ? Theme.accent : Theme.surfaceRaised
            border.color: root.selected ? Theme.accent : Theme.route
            radius: height / 2
            Text {
                id: label
                objectName: "waypointLabel-" + root.waypointId
                anchors.centerIn: parent
                text: "WP" + root.sequence
                font.family: Theme.monoFamily
                font.pixelSize: Theme.labelSize
                color: root.selected ? Theme.background : Theme.text
            }
        }
    }
}
