pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts

Rectangle {
    id: card
    required property string heading
    required property var rows
    color: Theme.panel
    border.color: Theme.border
    radius: 4
    implicitHeight: content.implicitHeight + Theme.padding * 2
    ColumnLayout {
        id: content
        anchors.fill: parent
        anchors.margins: Theme.padding
        spacing: 8
        Text {
            font.family: Theme.fontFamily

            text: card.heading
            color: Theme.muted
            font.pixelSize: Theme.labelSize
            font.bold: true
            textFormat: Text.PlainText
        }
        Repeater {
            // Stable row count preserves delegates when only received values change.
            model: card.rows.length
            RowLayout {
                id: row
                required property int index
                readonly property var rowData: card.rows[index]
                Layout.fillWidth: true
                Text {
                    font.family: Theme.fontFamily

                    text: row.rowData.label
                    color: Theme.muted
                    font.pixelSize: Theme.labelSize
                    textFormat: Text.PlainText
                    Layout.fillWidth: true
                }
                Text {
                    font.family: Theme.fontFamily

                    text: row.rowData.value
                    color: Theme.text
                    font.pixelSize: Theme.bodySize
                    textFormat: Text.PlainText
                }
            }
        }
    }
}
