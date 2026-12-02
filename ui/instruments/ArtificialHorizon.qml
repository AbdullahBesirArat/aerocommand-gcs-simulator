pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: root
    property real pitch: 0
    property real roll: 0
    property bool compact: false
    readonly property int inset: compact ? Theme.compactSpacing : Theme.padding
    property bool hasData: false
    readonly property real pixelsPerDegree: viewport.height / 90
    readonly property real visualPitch: hasData ? Math.max(-45, Math.min(45, pitch)) : 0
    readonly property real pitchOffset: visualPitch * pixelsPerDegree
    readonly property real visualRoll: hasData ? -Math.max(-180, Math.min(180, roll)) : 0
    readonly property real planeExtent: Math.max(viewport.width, viewport.height) * 3
    readonly property real rollRadius: Math.max(0, Math.min(viewport.width, viewport.height) / 2 - 16)
    implicitWidth: 480
    implicitHeight: 380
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
        text: "ATTITUDE"
        color: Theme.muted
        font.pixelSize: Theme.labelSize
    }
    Item {
        id: viewport
        objectName: "horizonViewport"
        anchors {
            left: parent.left
            right: parent.right
            top: parent.top
            bottom: readouts.top
            leftMargin: root.inset
            rightMargin: root.inset
            topMargin: root.compact ? 28 : 42
            bottomMargin: root.compact ? 6 : 12
        }
        clip: true
        // Pitch translates in the roll parent's local axes: R(-roll) * T(pitch).
        Item {
            id: rollPlane
            objectName: "horizonRollPlane"
            anchors.fill: parent
            rotation: root.visualRoll
            transformOrigin: Item.Center
            Item {
                id: pitchPlane
                objectName: "horizonPitchPlane"
                width: parent.width
                height: parent.height
                y: root.pitchOffset
                Rectangle {
                    x: pitchPlane.width / 2 - root.planeExtent
                    y: pitchPlane.height / 2 - height
                    width: root.planeExtent * 2
                    height: root.planeExtent
                    color: Theme.sky
                }
                Rectangle {
                    x: pitchPlane.width / 2 - root.planeExtent
                    y: pitchPlane.height / 2
                    width: root.planeExtent * 2
                    height: root.planeExtent
                    color: Theme.ground
                }
                Rectangle {
                    x: pitchPlane.width / 2 - root.planeExtent
                    y: pitchPlane.height / 2 - 1
                    width: root.planeExtent * 2
                    height: 2
                    color: Theme.text
                }
                Repeater {
                    model: 13
                    delegate: Item {
                        required property int index
                        readonly property int degrees: (index - 6) * 5
                        x: pitchPlane.width / 2 - width / 2
                        y: pitchPlane.height / 2 - degrees * root.pixelsPerDegree
                        width: degrees % 10 === 0 ? 100 : 50
                        height: 1
                        visible: degrees !== 0 && (!root.compact || (root.hasData && degrees % 10 === 0))
                        Rectangle {
                            anchors.fill: parent
                            color: Theme.text
                        }
                        Text {
                            font.family: Theme.fontFamily

                            anchors {
                                left: parent.right
                                leftMargin: root.compact ? 22 : 8
                                verticalCenter: parent.verticalCenter
                            }
                            text: parent.degrees
                            visible: parent.degrees % (root.compact ? 20 : 10) === 0
                            color: Theme.text
                            font.pixelSize: Theme.labelSize
                        }
                    }
                }
            }
            Rectangle {
                objectName: "rollIndicator"
                x: parent.width / 2 - width / 2
                y: parent.height / 2 - root.rollRadius + 14
                width: 4
                height: 10
                color: Theme.accent
                visible: root.hasData
            }
        }
        Repeater {
            model: [-90, -60, -30, 0, 30, 60, 90, 180]
            delegate: Item {
                required property int modelData
                anchors.fill: parent
                rotation: -modelData
                Rectangle {
                    x: parent.width / 2 - width / 2
                    y: parent.height / 2 - root.rollRadius
                    width: 2
                    height: 12
                    color: Theme.text
                }
            }
        }
        Item {
            objectName: "aircraftReference"
            anchors.centerIn: parent
            width: 120
            height: 16
            Rectangle {
                x: 0
                y: 6
                width: 45
                height: 3
                color: Theme.accent
            }
            Rectangle {
                x: 75
                y: 6
                width: 45
                height: 3
                color: Theme.accent
            }
            Rectangle {
                x: 57
                y: 4
                width: 6
                height: 6
                radius: 3
                color: Theme.accent
            }
        }
    }
    Text {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.margins: root.inset
        visible: !root.hasData
        text: "NO TELEMETRY"
        color: Theme.waiting
        font.family: Theme.fontFamily
        font.pixelSize: Theme.labelSize
        font.bold: true
    }
    RowLayout {
        id: readouts
        anchors {
            left: parent.left
            right: parent.right
            bottom: parent.bottom
            margins: root.inset
        }
        ValueReadout {
            label: "Pitch"
            unit: "°"
            value: root.pitch
            hasData: root.hasData
            Layout.fillWidth: true
        }
        ValueReadout {
            label: "Roll"
            unit: "°"
            value: root.roll
            hasData: root.hasData
        }
    }
}
