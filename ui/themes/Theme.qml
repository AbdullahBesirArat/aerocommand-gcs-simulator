pragma Singleton
import QtQuick

QtObject {
    readonly property color background: "#0b1118"
    readonly property color surface: "#121b24"
    readonly property color surfaceRaised: "#18232f"
    readonly property color border: "#263646"
    readonly property color text: "#e8eef4"
    readonly property color muted: "#93a4b5"
    readonly property color accent: "#4fb3e8"
    readonly property color live: "#3ecf8e"
    readonly property color stale: "#f0b429"
    readonly property color waiting: "#8aa0b4"
    readonly property color danger: "#ef5f5f"
    readonly property color synthetic: "#b48cf2"
    readonly property color route: "#e8eef4"
    readonly property color panel: surface
    readonly property color sky: "#305c7b"
    readonly property color ground: "#6a503b"
    readonly property int radius: 6
    readonly property int chipRadius: 10
    readonly property int compactSpacing: 8
    readonly property int spacing: 12
    readonly property int padding: 16
    readonly property int labelSize: 12
    readonly property int bodySize: 14
    readonly property int valueSize: 22
    readonly property int titleSize: 18
    readonly property string fontFamily: "Segoe UI"
    readonly property string monoFamily: "Consolas"
}
