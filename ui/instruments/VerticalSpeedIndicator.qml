import QtQuick

Rectangle {
    id: root
    property real verticalSpeed: 0
    property bool compact: false
    readonly property int inset: compact ? 8 : Theme.padding
    property bool hasData: false
    readonly property real displayMaximum: 5
    readonly property real visualFraction: hasData ? Math.max(-1, Math.min(1, verticalSpeed / displayMaximum)) : 0
    readonly property string displayText: readout.displayText
    readonly property string motionText: !hasData ? "—" : verticalSpeed > 0 ? "CLIMB" : verticalSpeed < 0 ? "DESCENT" : "LEVEL"
    implicitHeight: 112
    color: Theme.panel
    border.color: Theme.border
    radius: 4
    ValueReadout {
        id: readout
        anchors {
            left: parent.left
            top: parent.top
            margins: root.inset
        }
        label: "Vertical Speed"
        unit: "m/s"
        value: root.verticalSpeed
        hasData: root.hasData
    }
    Text {
        font.family: Theme.fontFamily

        anchors {
            right: parent.right
            top: parent.top
            margins: root.inset
        }
        visible: !root.compact
        text: root.motionText
        color: Theme.muted
        font.pixelSize: Theme.labelSize
    }
    Rectangle {
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            margins: root.inset
            bottomMargin: root.compact ? 3 : root.inset
        }
        height: 3
        color: Theme.border
        Rectangle {
            x: parent.width / 2 + Math.min(0, root.visualFraction) * parent.width / 2
            width: Math.abs(root.visualFraction) * parent.width / 2
            height: 3
            color: Theme.accent
        }
        Rectangle {
            x: parent.width / 2 - 1
            y: -3
            width: 2
            height: 9
            color: Theme.text
        }
    }
}
