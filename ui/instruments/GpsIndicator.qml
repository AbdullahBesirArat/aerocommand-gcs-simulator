import QtQuick

Rectangle {
    id: root
    property int satellites: 0
    property bool compact: false
    readonly property int inset: compact ? 8 : Theme.padding
    property bool hasData: false
    readonly property string displayText: readout.displayText
    implicitHeight: 96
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
        label: !root.hasData ? "GPS Satellites" : root.satellites < 4 ? "GPS · LOW SAT"
            : root.satellites < 7 ? "GPS · FAIR" : "GPS · GOOD"
        unit: "SAT"
        value: root.satellites
        decimals: 0
        hasData: root.hasData
    }
}
