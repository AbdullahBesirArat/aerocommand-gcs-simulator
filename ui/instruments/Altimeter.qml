pragma ComponentBehavior: Bound
import QtQuick

Rectangle {
    id: root
    property real altitude: 0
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
        label: "Altitude"
        unit: "m"
        value: root.altitude
        hasData: root.hasData
    }
    Item {
        id: altitudeTape
        anchors {
            right: parent.right
            top: parent.top
            bottom: parent.bottom
            margins: root.inset
        }
        visible: !root.compact
        width: 60
        clip: true
        readonly property real centerAltitude: root.hasData ? root.altitude : 0
        Repeater {
            model: 9
            delegate: Item {
                required property int index
                readonly property real mark: (Math.floor(altitudeTape.centerAltitude / 10) + index - 4) * 10
                y: altitudeTape.height / 2 - (mark - altitudeTape.centerAltitude) * 2
                width: altitudeTape.width
                height: 1
                opacity: root.hasData ? 1 : 0.35
                Rectangle {
                    width: 8
                    height: 1
                    color: Theme.muted
                }
                Text {
                    font.family: Theme.fontFamily

                    x: 12
                    anchors.verticalCenter: parent.verticalCenter
                    text: parent.mark.toFixed(0)
                    color: Theme.muted
                    font.pixelSize: Theme.labelSize
                }
            }
        }
        Rectangle {
            anchors.verticalCenter: parent.verticalCenter
            width: 10
            height: 3
            color: Theme.accent
        }
    }
}
