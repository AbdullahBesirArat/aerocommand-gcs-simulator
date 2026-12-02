import QtQuick

Rectangle {
    id: root
    // Sprint 4 source is groundSpeed, not aerodynamic airspeed / IAS.
    property real groundSpeed: 0
    property bool compact: false
    readonly property int inset: compact ? 8 : Theme.padding
    property bool hasData: false
    readonly property real displayMaximum: 40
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
        label: "Ground Speed"
        unit: "m/s"
        value: root.groundSpeed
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
            width: root.hasData ? parent.width * Math.max(0, Math.min(1, root.groundSpeed / root.displayMaximum)) : 0
            height: parent.height
            color: Theme.accent
        }
    }
}
