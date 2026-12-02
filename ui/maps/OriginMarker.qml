import QtQuick
import QtLocation

MapQuickItem {
    anchorPoint.x: 42
    anchorPoint.y: 40
    autoFadeIn: false
    sourceItem: Item {
        width: 84
        height: 68
        Rectangle {
            x: 34
            y: 32
            width: 16
            height: 16
            radius: 8
            color: Theme.background
            border.color: Theme.stale
            border.width: 2
            Text {
                anchors.centerIn: parent
                text: "H"
                color: Theme.stale
                font.bold: true
                font.pixelSize: 10
            }
        }
        Text {
            x: 39 - width
            y: 55
            text: "ORIGIN"
            color: Theme.stale
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            style: Text.Outline
            styleColor: Theme.background
        }
    }
}
