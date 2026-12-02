pragma ComponentBehavior: Bound
import QtQuick

Rectangle {
    id: root
    property real heading: 0
    property bool compact: false
    readonly property int inset: compact ? 8 : Theme.padding
    property bool hasData: false
    readonly property real visualHeading: hasData ? ((heading % 360) + 360) % 360 : 0
    readonly property real pixelsPerDegree: 3
    // Round within the canonical circle: 359.99° rounds to 0.0°, not 360.0°.
    readonly property string displayText: hasData ? ((Math.round(visualHeading * 10) % 3600) / 10).toFixed(1) + "°" : "—"
    function labelFor(degrees: int): string {
        const angle = ((degrees % 360) + 360) % 360;
        if (angle === 0)
            return "N";
        if (angle === 90)
            return "E";
        if (angle === 180)
            return "S";
        if (angle === 270)
            return "W";
        return angle % 30 === 0 ? String(angle) : "";
    }
    implicitHeight: 112
    color: Theme.panel
    border.color: Theme.border
    radius: 4
    Text {
        font.family: Theme.fontFamily

        anchors {
            left: parent.left
            top: parent.top
            margins: root.inset
        }
        text: "HEADING"
        color: Theme.muted
        font.pixelSize: Theme.labelSize
    }
    Text {
        font.family: Theme.monoFamily

        anchors {
            horizontalCenter: parent.horizontalCenter
            top: parent.top
            topMargin: 8
            horizontalCenterOffset: root.compact ? root.width / 2 - root.inset - headingValue.width / 2 : 0
        }
        id: headingValue
        text: root.displayText
        color: root.hasData ? Theme.text : Theme.muted
        font.pixelSize: root.compact ? 15 : 24
        font.weight: root.hasData ? Font.DemiBold : Font.Normal
    }
    Item {
        id: viewport
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
            bottom: parent.bottom
            margins: root.inset
            topMargin: root.compact ? 27 : 44
            bottomMargin: root.compact ? 2 : root.inset
        }
        clip: true
        visible: root.hasData
        Item {
            id: tape
            objectName: "compassTape"
            x: viewport.width / 2 - root.visualHeading * root.pixelsPerDegree
            Repeater {
                // Repeated card covers both sides of the 0/360 boundary at desktop widths.
                model: 145
                delegate: Item {
                    required property int index
                    readonly property int degrees: (index - 54) * 10
                    x: degrees * root.pixelsPerDegree
                    width: 1
                    height: viewport.height
                    Rectangle {
                        width: 1
                        height: parent.degrees % 30 === 0 ? (root.compact ? 8 : 14) : (root.compact ? 4 : 7)
                        color: Theme.muted
                    }
                    Text {
                        font.family: Theme.fontFamily

                        anchors {
                            horizontalCenter: parent.horizontalCenter
                            top: parent.top
                            topMargin: root.compact ? 9 : 20
                        }
                        text: root.labelFor(parent.degrees)
                        color: Theme.text
                        font.pixelSize: Theme.bodySize
                    }
                }
            }
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            width: 3
            height: root.compact ? 9 : 17
            color: Theme.accent
        }
    }
    Text {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.margins: root.inset
        visible: !root.hasData
        text: "NO DATA"
        color: Theme.muted
        font.family: Theme.fontFamily
        font.pixelSize: 9
    }
}
