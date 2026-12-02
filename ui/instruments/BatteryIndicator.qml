import QtQuick

Rectangle {
    id: root
    property real battery: 0
    property bool compact: false
    readonly property int inset: compact ? 8 : Theme.padding
    property bool hasData: false
    readonly property string displayText: readout.displayText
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
        label: !root.hasData ? "Battery" : root.battery < 20 ? "BAT · CRITICAL"
            : root.battery < 40 ? "BAT · LOW" : "BAT · NORMAL"
        unit: "%"
        value: root.battery
        hasData: root.hasData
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
            width: root.hasData ? parent.width * Math.max(0, Math.min(1, root.battery / 100)) : 0
            height: 3
            color: root.battery < 20 ? Theme.danger : root.battery < 40 ? Theme.stale : Theme.accent
        }
    }
}
