pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic
import QtQuick.Effects
import QtQuick3D

Rectangle {
    id: root
    required property CenterCanvas controls
    required property bool swapped
    required property real pitch
    required property real roll
    required property Node scene
    required property Camera feedCamera
    required property SceneEnvironment feedEnvironment
    required property bool signalAvailable
    required property bool stale
    required property string flightText
    required property string timeText
    objectName: "syntheticCameraInset"
    color: Theme.background
    border.color: stale ? Theme.stale : Theme.synthetic

    Item {
        id: picture
        anchors.fill: parent
        anchors.margins: 2
        anchors.topMargin: 23
        clip: true
        Rectangle { anchors.fill: parent; color: "#9db7c8"; visible: root.signalAvailable }
        View3D {
            anchors.fill: parent
            // Render behind the Waiting cover so its RHI pipelines and layer exist before Live.
            importScene: root.scene
            camera: root.feedCamera
            environment: root.feedEnvironment
            layer.enabled: true
            layer.effect: MultiEffect { saturation: -0.26 }
        }
        Rectangle {
            anchors.fill: parent
            visible: !root.signalAvailable
            color: Theme.background
        }
        Rectangle {
            anchors.fill: parent
            visible: root.signalAvailable
            gradient: Gradient {
                GradientStop { position: 0; color: "#430a131a" }
                GradientStop { position: 0.28; color: "transparent" }
                GradientStop { position: 0.72; color: "transparent" }
                GradientStop { position: 1; color: "#610a131a" }
            }
        }
        Rectangle {
            anchors.fill: parent
            visible: root.signalAvailable
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "#340a131a" }
                GradientStop { position: 0.22; color: "transparent" }
                GradientStop { position: 0.78; color: "transparent" }
                GradientStop { position: 1; color: "#340a131a" }
            }
        }
        Text {
            anchors.left: parent.left
            anchors.top: parent.top
            anchors.margins: 5
            visible: root.signalAvailable && !root.swapped
            opacity: root.stale ? 0.65 : 1
            text: root.flightText
            style: Text.Outline
            styleColor: "#293132"
            color: "#e8edde"
            font.family: Theme.monoFamily
            font.pixelSize: 10
            width: picture.width - 8
            elide: Text.ElideRight
        }
        Repeater {
            model: root.signalAvailable ? 0 : Math.ceil(picture.height / 4)
            Rectangle {
                required property int index
                y: index * 4
                width: picture.width
                height: 1
                color: Theme.border
            }
        }
        Rectangle {
            anchors.horizontalCenter: parent.horizontalCenter
            y: parent.height / 2 + Math.max(-12, Math.min(12, root.pitch))
            rotation: -root.roll
            width: 26
            height: 1
            color: Theme.text
            visible: root.signalAvailable
            opacity: 0.8
        }
        Rectangle {
            anchors.centerIn: parent
            width: 1
            height: 18
            color: Theme.text
            visible: root.signalAvailable
            opacity: 0.8
        }
        Text {
            anchors.centerIn: parent
            visible: !root.signalAvailable
            text: "NO SIGNAL"
            color: Theme.waiting
            font.family: Theme.monoFamily
            font.pixelSize: Theme.labelSize
        }
    }
    TapHandler { onTapped: root.controls.toggleInset() }
    Text {
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 4
        text: root.swapped ? "AIRCRAFT VIEW" : "SYNTHETIC CAMERA"
        color: Theme.synthetic
        font.family: Theme.fontFamily
        font.bold: true
        font.pixelSize: 10
    }
    Text {
        x: 5
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 5
        visible: root.signalAvailable && !root.swapped
        text: root.stale ? "◷ FEED STALE" : "● LIVE FEED"
        color: root.stale ? Theme.stale : Theme.live
        style: Text.Outline
        styleColor: Theme.background
        font.family: Theme.monoFamily
        font.pixelSize: 10
    }
    Row {
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 2
        spacing: 2
        Button {
            objectName: "cameraExpandControl"
            text: "⤢"
            Accessible.name: "Toggle camera inset size"
            width: 22
            height: 19
            palette.button: Theme.surfaceRaised
            palette.buttonText: Theme.text
            onClicked: root.controls.toggleInset()
        }
        Button {
            objectName: "cameraSwapControl"
            text: "⇄"
            Accessible.name: "Swap camera views"
            width: 22
            height: 19
            palette.button: Theme.surfaceRaised
            palette.buttonText: Theme.text
            onClicked: root.controls.swapInset()
        }
    }
    Rectangle {
        anchors.bottom: parent.bottom
        anchors.right: parent.right
        anchors.margins: 3
        width: timeLabel.implicitWidth + 8
        height: timeLabel.implicitHeight + 3
        color: Theme.background
        Text {
            id: timeLabel
            anchors.centerIn: parent
            text: root.timeText
            color: Theme.text
            font.family: Theme.monoFamily
            font.pixelSize: 10
        }
    }
}
