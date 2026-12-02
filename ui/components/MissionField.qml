import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic

RowLayout {
    property string label
    property string fieldName
    property alias text: field.text
    Text {
        text: parent.label
        color: Theme.muted
        font.pixelSize: 12
        Layout.preferredWidth: 55
    }
    TextField {
        id: field
        objectName: parent.fieldName
        Layout.fillWidth: true
        color: Theme.text
        selectByMouse: true
        font.pixelSize: 14
        background: Rectangle { color: Theme.background; border.color: field.activeFocus ? Theme.accent : Theme.border }
    }
}
