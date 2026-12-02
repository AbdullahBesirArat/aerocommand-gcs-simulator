import QtQuick
import QtPositioning

Item {
    id: root
    required property geoCoordinate center
    required property real zoom
    required property geoCoordinate northwest
    required property geoCoordinate southeast
    required property real terrainExtent
    readonly property bool textureReady: !terrainImage.visible || terrainImage.status !== Image.Loading
    readonly property real worldPixels: 256 * Math.pow(2, zoom)
    readonly property real worldLeft: worldPixels * (center.longitude + 180) / 360 - width / 2
    readonly property real worldTop: latitudePixel(center.latitude) - height / 2

    function latitudePixel(latitude: real): real {
        const sine = Math.sin(Math.max(-85.051129, Math.min(85.051129, latitude)) * Math.PI / 180);
        return worldPixels * (0.5 - Math.log((1 + sine) / (1 - sine)) / (4 * Math.PI));
    }
    function longitudeX(longitude: real): real {
        const delta = ((longitude - center.longitude + 540) % 360) - 180;
        return width / 2 + delta * worldPixels / 360;
    }

    Rectangle { anchors.fill: parent; color: "#333b3b" }
    Image {
        id: terrainImage
        x: root.longitudeX(root.northwest.longitude)
        y: root.latitudePixel(root.northwest.latitude) - root.worldTop
        width: ((root.southeast.longitude - root.northwest.longitude + 360) % 360) * root.worldPixels / 360
        height: root.latitudePixel(root.southeast.latitude) - root.latitudePixel(root.northwest.latitude)
        visible: root.northwest.isValid && root.southeast.isValid && root.terrainExtent > 0
        source: visible && root.visible ? "image://synthetic-ground/ground" : ""
        mipmap: true
        asynchronous: true
        opacity: 0.94
        smooth: false
    }
    Rectangle {
        x: terrainImage.x
        y: terrainImage.y
        width: terrainImage.width
        height: terrainImage.height
        visible: terrainImage.visible
        color: "transparent"
        border.color: "#879492"
        border.width: 1
    }
    Canvas {
        id: grid
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Connections {
            target: root
            function onCenterChanged() { grid.requestPaint(); }
            function onZoomChanged() { grid.requestPaint(); }
        }
        onPaint: {
            const ctx = getContext("2d");
            const degrees = 360 / Math.pow(2, Math.floor(root.zoom) + 2);
            const spacing = root.worldPixels * degrees / 360;
            ctx.clearRect(0, 0, width, height);
            ctx.beginPath();
            for (let x = Math.ceil(root.worldLeft / spacing) * spacing - root.worldLeft; x < width; x += spacing) {
                ctx.moveTo(x, 0);
                ctx.lineTo(x, height);
            }
            const first = Math.floor(root.center.latitude / degrees);
            const rows = Math.ceil(height / spacing) + 2;
            for (let row = first - rows; row <= first + rows; ++row) {
                if (Math.abs(row * degrees) >= 85)
                    continue;
                const y = root.latitudePixel(row * degrees) - root.worldTop;
                ctx.moveTo(0, y);
                ctx.lineTo(width, y);
            }
            ctx.strokeStyle = "#35b2c3cb";
            ctx.stroke();
        }
    }
}
