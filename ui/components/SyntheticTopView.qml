import QtQuick

Item {
    id: root
    required property TelemetryViewModel telemetry
    readonly property bool live: telemetry.telemetryState === "Live"
    readonly property bool stale: telemetry.telemetryState === "Stale"
    readonly property bool stopped: telemetry.telemetryState === "Stopped"
    property real east: 0
    property real north: 0
    property real previousTime: 0

    Component.onCompleted: previousTime = telemetry.simulationTime

    Connections {
        target: root.telemetry
        function onSnapshotApplied(): void { root.updateGrid(); }
    }
    function updateGrid(): void {
        const time = telemetry.simulationTime;
        const elapsed = time - previousTime;
        previousTime = time;
        if (!live || elapsed <= 0)
            return;
        const radians = telemetry.heading * Math.PI / 180;
        const distance = telemetry.groundSpeed * elapsed * 3;
        east = (east + Math.sin(radians) * distance) % 36;
        north = (north + Math.cos(radians) * distance) % 36;
    }
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: Theme.surfaceRaised }
            GradientStop { position: 1; color: Theme.background }
        }
    }
    Canvas {
        anchors.fill: parent
        readonly property real eastOffset: root.east
        readonly property real northOffset: root.north
        onEastOffsetChanged: requestPaint()
        onNorthOffsetChanged: requestPaint()
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            ctx.beginPath();
            for (let x = -eastOffset - 36; x < width; x += 36) {
                ctx.moveTo(x, 0);
                ctx.lineTo(x, height);
            }
            for (let y = northOffset - 36; y < height; y += 36) {
                ctx.moveTo(0, y);
                ctx.lineTo(width, y);
            }
            ctx.strokeStyle = Theme.border;
            ctx.stroke();
        }
    }
    Canvas {
        anchors.centerIn: parent
        width: 180
        height: 180
        rotation: root.telemetry.hasTelemetry ? root.telemetry.heading : 0
        opacity: root.stale ? 0.55 : 1
        onPaint: {
            const ctx = getContext("2d");
            ctx.clearRect(0, 0, width, height);
            ctx.save();
            ctx.translate(90, 90);
            ctx.beginPath();
            ctx.moveTo(0, -68);
            ctx.bezierCurveTo(11, -62, 12, -41, 12, -27);
            ctx.lineTo(80, 7);
            ctx.lineTo(80, 20);
            ctx.lineTo(10, 10);
            ctx.lineTo(6, 43);
            ctx.lineTo(27, 56);
            ctx.lineTo(27, 65);
            ctx.lineTo(0, 59);
            ctx.lineTo(-27, 65);
            ctx.lineTo(-27, 56);
            ctx.lineTo(-6, 43);
            ctx.lineTo(-10, 10);
            ctx.lineTo(-80, 20);
            ctx.lineTo(-80, 7);
            ctx.lineTo(-12, -27);
            ctx.bezierCurveTo(-12, -41, -11, -62, 0, -68);
            ctx.closePath();
            ctx.fillStyle = Theme.surfaceRaised;
            ctx.fill();
            ctx.strokeStyle = Theme.accent;
            ctx.lineWidth = 2;
            ctx.stroke();
            ctx.beginPath();
            ctx.moveTo(0, -49);
            ctx.lineTo(0, 44);
            ctx.strokeStyle = Theme.muted;
            ctx.lineWidth = 1;
            ctx.stroke();
            ctx.restore();
        }
    }
    Text {
        x: 12
        y: 12
        text: "SIMULATED UAV · 2D FALLBACK VIEW"
        color: Theme.synthetic
        font.family: Theme.fontFamily
        font.pixelSize: Theme.labelSize
        font.bold: true
    }
    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 18
        width: bannerText.implicitWidth + 32
        height: 32
        visible: !root.live
        color: Theme.background
        border.color: bannerText.color
        Canvas {
            anchors.fill: parent
            visible: root.stale
            onPaint: {
                const ctx = getContext("2d");
                ctx.clearRect(0, 0, width, height);
                ctx.beginPath();
                for (let x = -height; x < width; x += 8) {
                    ctx.moveTo(x, height);
                    ctx.lineTo(x + height, 0);
                }
                ctx.globalAlpha = 0.22;
                ctx.strokeStyle = Theme.stale;
                ctx.stroke();
            }
        }
        Text {
            id: bannerText
            anchors.centerIn: parent
            text: root.stale ? "STALE — LAST KNOWN" : root.stopped ? "RECEIVER STOPPED" : "NO TELEMETRY"
            color: root.stale ? Theme.stale : root.stopped ? Theme.danger : Theme.waiting
            font.family: Theme.fontFamily
            font.pixelSize: Theme.bodySize
            font.bold: true
        }
    }
}
