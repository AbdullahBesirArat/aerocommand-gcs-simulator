import QtQuick
import QtQuick.Layouts

ColumnLayout {
    id: root
    required property string label
    required property string unit
    property real value: 0
    property bool hasData: false
    property int decimals: 1
    readonly property string displayText: hasData ? value.toFixed(decimals) : "—"
    spacing: 4
    Text {
        text: root.label
        color: Theme.muted
        font.family: Theme.fontFamily
        font.pixelSize: Theme.labelSize
        textFormat: Text.PlainText
    }
    RowLayout {
        spacing: 8
        Text {
            text: root.displayText
            color: root.hasData ? Theme.text : Theme.muted
            font.family: Theme.monoFamily
            font.pixelSize: Theme.valueSize
            font.weight: root.hasData ? Font.DemiBold : Font.Normal
            textFormat: Text.PlainText
        }
        Text {
            font.family: Theme.fontFamily

            text: root.hasData ? root.unit : "NO DATA"
            color: Theme.muted
            font.pixelSize: 9
            textFormat: Text.PlainText
        }
    }
}
