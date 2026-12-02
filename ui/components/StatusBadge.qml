import QtQuick

Rectangle {
    id: root
    required property string telemetryState
    readonly property string displayText: "TELEMETRY · " + telemetryState.toUpperCase()
    readonly property color stateColor: telemetryState === "Live" ? Theme.live :
        telemetryState === "Stale" ? Theme.stale :
        telemetryState === "Stopped" ? Theme.danger : Theme.waiting
    implicitWidth: stateLabel.implicitWidth + 20
    implicitHeight: 28
    radius: Theme.chipRadius
    color: Theme.surfaceRaised
    border.color: stateColor
    Text {
        id: stateLabel
        anchors.centerIn: parent
        text: root.telemetryState === "Live" ? "● LIVE" :
            root.telemetryState === "Stale" ? "▲ STALE — LAST KNOWN" :
            root.telemetryState === "Stopped" ? "✕ RECEIVER STOPPED" : "○ WAITING FOR TELEMETRY"
        color: root.stateColor
        font.family: Theme.fontFamily
        font.pixelSize: Theme.labelSize
        font.weight: Font.DemiBold
        textFormat: Text.PlainText
    }
}
