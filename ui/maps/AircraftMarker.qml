import QtQuick
import QtLocation

MapQuickItem {
    id: root
    property real heading: 0
    anchorPoint.x: 22
    anchorPoint.y: 22
    autoFadeIn: false
    sourceItem: Item {
        width: 44
        height: 44
        Rectangle {
            anchors.fill: parent
            radius: width / 2
            color: "#a0192a34"
            border.color: Theme.accent
        }
        Canvas {
            objectName: "aircraftSymbol"
            anchors.fill: parent
            rotation: root.heading
            onPaint: {
                const ctx = getContext("2d");
                ctx.clearRect(0, 0, width, height);
                ctx.beginPath();
                ctx.moveTo(22, 4);
                ctx.lineTo(37, 36);
                ctx.lineTo(22, 29);
                ctx.lineTo(7, 36);
                ctx.closePath();
                ctx.fillStyle = Theme.accent;
                ctx.fill();
                ctx.lineWidth = 2;
                ctx.strokeStyle = Theme.background;
                ctx.stroke();
            }
        }
    }
}
