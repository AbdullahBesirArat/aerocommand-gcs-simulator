pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Controls.Basic

Rectangle {
    id: root
    objectName: "centerCanvas"
    required property TelemetryViewModel telemetry
    required property NavigationViewModel navigation
    required property MissionViewModel mission
    property bool quick3dAvailable: false
    property bool no3d: false
    property string initialCameraMode: "CHASE"
    property string cameraMode: initialCameraMode
    property string cameraInsetMode: "normal"

    function toggleInset(): void {
        cameraInsetMode = cameraInsetMode === "normal" ? "expanded" : "normal";
    }
    function swapInset(): void {
        cameraInsetMode = cameraInsetMode === "swapped" ? "normal" : "swapped";
    }
    readonly property bool scene3dActive: sceneLoader.status === Loader.Ready
    readonly property bool captureSceneReady: !sceneLoader.active || scene3dActive || sceneLoader.status === Loader.Error
    readonly property bool softwareRenderer: GraphicsInfo.api === GraphicsInfo.Software
    readonly property string fallbackReason: no3d ? "3D disabled (--no-3d)"
        : !quick3dAvailable ? "3D not built"
        : softwareRenderer ? "3D unavailable: software renderer"
        : sceneLoader.status === Loader.Error ? "3D unavailable: scene failed to load" : ""
    color: Theme.surface
    radius: Theme.radius
    border.color: Theme.border
    clip: true

    Loader {
        id: sceneLoader
        anchors.fill: parent
        anchors.margins: 1
        active: root.quick3dAvailable && !root.no3d && !root.softwareRenderer
        asynchronous: true
        Component.onCompleted: setSource("UavScene3D.qml", {
            telemetry: root.telemetry,
            navigation: root.navigation,
            mission: root.mission,
            cockpit: root
        })
    }
    SyntheticTopView {
        anchors.fill: parent
        anchors.margins: 1
        visible: !root.scene3dActive
        telemetry: root.telemetry
    }
    Row {
        z: 2
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.margins: 10
        spacing: 5
        Repeater {
            model: ["CHASE", "ORBIT", "NOSE"]
            Button {
                required property string modelData
                objectName: "cameraMode" + modelData
                text: modelData
                highlighted: root.cameraMode === modelData
                onClicked: root.cameraMode = modelData
                height: 28
                font.family: Theme.fontFamily
                font.pixelSize: Theme.labelSize
                palette.button: Theme.surfaceRaised
                palette.buttonText: Theme.text
                palette.highlight: Theme.accent
            }
        }
    }
    Rectangle {
        z: 2
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.margins: 9
        visible: !root.scene3dActive
        width: root.cameraInsetMode === "expanded" ? root.width * 0.65 : Math.max(166, root.width * 0.28)
        height: root.cameraInsetMode === "expanded" ? root.height * 0.55 : 90
        color: Theme.background
        border.color: Theme.border
        TapHandler { onTapped: root.toggleInset() }
        Text {
            x: 7
            y: 7
            text: "SYNTHETIC CAMERA"
            color: Theme.synthetic
            font.pixelSize: 10
            font.family: Theme.fontFamily
        }
        Text {
            anchors.centerIn: parent
            text: "FEED UNAVAILABLE IN 2D"
            color: Theme.muted
            font.pixelSize: Theme.labelSize
            font.family: Theme.monoFamily
        }
        Row {
            anchors.bottom: parent.bottom
            anchors.right: parent.right
            anchors.margins: 4
            spacing: 4
            Button {
                objectName: "cameraExpandControl"
                text: "⤢"
                Accessible.name: "Toggle camera inset size"
                onClicked: root.toggleInset()
            }
            Button {
                objectName: "cameraSwapControl"
                text: "⇄"
                Accessible.name: "Swap camera views"
                onClicked: root.swapInset()
            }
        }
    }
    Rectangle {
        anchors.left: parent.left
        anchors.top: parent.top
        anchors.leftMargin: 10
        anchors.topMargin: 45
        width: note.implicitWidth + 12
        height: 20
        radius: 4
        visible: !root.scene3dActive && root.fallbackReason.length > 0
        color: Theme.background
        Text {
            id: note
            anchors.centerIn: parent
            text: root.fallbackReason
            color: Theme.muted
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
        }
    }
}
