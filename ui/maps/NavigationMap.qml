pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtLocation
import QtPositioning

Rectangle {
    id: root
    required property NavigationViewModel navigation
    required property MissionViewModel mission
    property MissionEditorViewModel editor: null
    readonly property real heading: navigation.heading
    property string telemetryState: "Waiting"
    property bool onlineEnabled: false
    property real terrainExtent: 0
    readonly property geoCoordinate terrainOrigin: navigation.hasPosition ? navigation.originCoordinate
        : mission.waypointCount > 0 ? mission.routeCoordinates[0] : QtPositioning.coordinate()
    readonly property real metersPerPixel: 40030229 * Math.cos(overlay.center.latitude * Math.PI / 180)
        / (256 * Math.pow(2, overlay.zoomLevel))
    readonly property real scaleDistance: {
        const target = 82 * metersPerPixel;
        const decade = Math.pow(10, Math.floor(Math.log10(target)));
        const ratio = target / decade;
        return decade * (ratio >= 5 ? 5 : ratio >= 2 ? 2 : 1);
    }
    // Injection permits a deterministic unavailable-provider test without tile traffic.
    property string backgroundProvider: "osm"
    property bool following: true
    property bool observedFirstPosition: false
    readonly property alias mapCenter: overlay.center
    readonly property alias mapZoom: overlay.zoomLevel
    readonly property bool backdropReady: onlineEnabled || syntheticBackdrop.textureReady
    readonly property bool overlayReady: overlay.mapReady
    readonly property Map baseMap: background.item as Map
    readonly property bool backgroundReady: baseMap ? baseMap.mapReady : false
    readonly property string backgroundStatus: !onlineEnabled ? "BACKGROUND OFF" :
        !baseMap ? "BACKGROUND STARTING" : baseMap.errorString.length > 0 ?
        "BACKGROUND UNAVAILABLE" : "OSM BACKGROUND · uncached tiles require Internet"
    color: Theme.panel
    border.color: Theme.border
    radius: Theme.radius
    clip: true
    function recenter(): void {
        if (!navigation.hasPosition)
            return;
        following = true;
        overlay.center = navigation.currentCoordinate;
    }
    function panBy(dx: real, dy: real): void {
        following = false;
        overlay.pan(dx, dy);
    }
    function zoomBy(steps: real): void {
        overlay.zoomLevel = Math.max(overlay.minimumZoomLevel, Math.min(overlay.maximumZoomLevel, overlay.zoomLevel + steps));
    }
    Connections {
        target: root.navigation
        function onPositionChanged(): void {
            if (root.following && root.navigation.hasPosition) {
                if (!root.observedFirstPosition)
                    overlay.zoomLevel = 14;
                overlay.center = root.navigation.currentCoordinate;
            }
            root.observedFirstPosition = root.navigation.hasPosition;
        }
    }
    // Only initial waiting/follow camera placement; mission never moves aircraft ORIGIN.
    function showWaitingMission(): void {
        if (!navigation.hasPosition && !observedFirstPosition && following && mission.waypointCount > 0) {
            overlay.center = mission.routeCoordinates[0];
            overlay.zoomLevel = 14;
        }
    }
    Connections {
        target: root.mission
        function onMissionChanged(): void { if (!root.editor) root.showWaitingMission(); }
    }
    Component.onCompleted: {
        showWaitingMission();
        if (navigation.hasPosition && following) {
            overlay.zoomLevel = 14;
            recenter();
        }
        observedFirstPosition = navigation.hasPosition;
    }
    ColumnLayout {
        anchors.fill: parent
        anchors.margins: 1
        spacing: 0
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 12
            Text {
                text: "MAP"
                font.family: Theme.fontFamily
                font.pixelSize: Theme.labelSize
                color: Theme.muted
                Layout.fillWidth: true
            }
            Text {
                text: root.navigation.hasPosition ? "UAV-" + root.navigation.aircraftId + " · " + root.telemetryState.toUpperCase() : root.telemetryState.toUpperCase()
                font.family: Theme.fontFamily
                font.pixelSize: Theme.labelSize
                color: root.telemetryState === "Live" ? Theme.live :
                    root.telemetryState === "Stale" ? Theme.stale :
                    root.telemetryState === "Stopped" ? Theme.danger : Theme.waiting
            }
        }
        Item {
            id: viewport
            objectName: "mapViewport"
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            SyntheticBackdrop {
                id: syntheticBackdrop
                objectName: "syntheticBackdrop"
                anchors.fill: parent
                visible: !root.onlineEnabled
                center: overlay.center
                zoom: overlay.zoomLevel
                terrainExtent: root.terrainExtent
                northwest: root.navigation.offsetCoordinate(root.terrainOrigin, -terrainExtent / 2, terrainExtent / 2)
                southeast: root.navigation.offsetCoordinate(root.terrainOrigin, terrainExtent / 2, -terrainExtent / 2)
            }
            Loader {
                id: background
                anchors.fill: parent
                active: root.onlineEnabled
                sourceComponent: Map {
                    objectName: "osmBaseMap"
                    center: overlay.center
                    zoomLevel: overlay.zoomLevel
                    bearing: 0
                    tilt: 0
                    copyrightsVisible: true
                    plugin: Plugin {
                        name: root.backgroundProvider
                        PluginParameter { name: "osm.useragent"; value: "AeroCommand/0.1 (portfolio GCS demo)" }
                        PluginParameter { name: "osm.mapping.prefetching_style"; value: "NoPrefetching" }
                        PluginParameter { name: "osm.mapping.cache.disk.size"; value: 0 }
                        PluginParameter { name: "osm.mapping.cache.memory.size"; value: 0 }
                        PluginParameter { name: "osm.mapping.cache.texture.size"; value: 0 }
                    }
                    onCopyrightLinkActivated: (link) => Qt.openUrlExternally(link)
                }
            }
            // Keep every overlay primitive clear of the provider's bottom copyright band.
            Item {
                objectName: "overlayClip"
                width: viewport.width
                height: Math.max(0, viewport.height - (root.onlineEnabled ? 48 : 0))
                clip: true
                Map {
                    id: overlay
                    objectName: "navigationOverlay"
                    // Full viewport dimensions keep its camera identical to the base map.
                    width: viewport.width
                    height: viewport.height
                    plugin: Plugin { name: "itemsoverlay" }
                    color: "transparent"
                    center: QtPositioning.coordinate(0, 0)
                    zoomLevel: 3
                    minimumZoomLevel: 2
                    maximumZoomLevel: 18
                    bearing: 0
                    tilt: 0
                    MapPolyline {
                        line.width: 5
                        line.color: Theme.background
                        path: root.mission.routeCoordinates
                        autoFadeIn: false
                    }
                    MapPolyline {
                        objectName: "missionRoute"
                        line.width: 2
                        line.color: Theme.text
                        path: root.mission.routeCoordinates
                        autoFadeIn: false
                        visible: root.mission.waypointCount > 1
                    }
                    MapItemView {
                        model: Math.max(0, root.mission.waypointCount - 1)
                        delegate: MapQuickItem {
                            id: chevron
                            required property int index
                            readonly property geoCoordinate start: root.mission.routeCoordinates[index] ?? QtPositioning.coordinate()
                            readonly property geoCoordinate end: root.mission.routeCoordinates[index + 1] ?? QtPositioning.coordinate()
                            readonly property real heading: start.azimuthTo(end)
                            coordinate: start.atDistanceAndAzimuth(start.distanceTo(end) / 2, heading)
                            anchorPoint: Qt.point(8, 8)
                            autoFadeIn: false
                            sourceItem: Text {
                                width: 16
                                height: 16
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                                rotation: chevron.heading
                                text: "⌃"
                                style: Text.Outline
                                styleColor: Theme.background
                                color: Theme.text
                                font.pixelSize: 16
                                font.bold: true
                            }
                        }
                    }
                    MapItemView {
                        objectName: "missionMapItems"
                        model: root.mission
                        delegate: WaypointMarker {
                            required property var geoCoordinate
                            coordinate: geoCoordinate
                            selected: root.editor !== null && root.editor.selectedWaypointId === waypointId
                            readonly property point pin: {
                                if (!overlay.mapReady)
                                    return Qt.point(-1, -1);
                                // Read camera bindings before projecting; to/fromCoordinate do not notify.
                                const mapCenter = overlay.center;
                                const mapZoom = overlay.zoomLevel;
                                if (!mapCenter.isValid || mapZoom < 0)
                                    return Qt.point(-1, -1);
                                return overlay.fromCoordinate(coordinate, false);
                            }
                            readonly property point vehicle: {
                                if (!root.navigation.hasPosition || pin.x < 0)
                                    return Qt.point(-1000, -1000);
                                return overlay.fromCoordinate(root.navigation.currentCoordinate, false);
                            }
                            belowPin: pin.y < pillHeight + 19 || (
                                Math.abs(pin.x - vehicle.x) < pillHalfWidth + 22
                                && vehicle.y + 22 > pin.y - pillHeight - 19 && vehicle.y - 22 < pin.y - 19)
                            showPill: pin.x >= pillHalfWidth && pin.x + pillHalfWidth <= viewport.width
                                && pin.y >= anchorPoint.y
                                && pin.y + (belowPin ? 25 + pillHeight : 3) <= viewport.height - (root.onlineEnabled ? 48 : 0)
                        }
                    }
                    MapPolyline {
                        objectName: "flightTrail"
                        line.width: 2
                        line.color: "#3970eaff"
                        path: root.navigation.trailCoordinates
                        autoFadeIn: false
                        visible: root.navigation.trailPointCount > 1
                    }
                    MapPolyline {
                        line.width: 3
                        line.color: "#7070eaff"
                        path: root.navigation.trailCoordinates.slice(-240, -79)
                        autoFadeIn: false
                    }
                    MapPolyline {
                        line.width: 4
                        line.color: Theme.accent
                        path: root.navigation.trailCoordinates.slice(-80)
                        autoFadeIn: false
                    }
                    OriginMarker {
                        objectName: "originMarker"
                        coordinate: root.navigation.originCoordinate
                        visible: root.navigation.hasPosition
                    }
                    AircraftMarker {
                        objectName: "aircraftMarker"
                        coordinate: root.navigation.currentCoordinate
                        visible: root.navigation.hasPosition
                        heading: root.heading
                        opacity: root.telemetryState === "Stale" ? 0.55 : 1
                    }
                    DragHandler {
                        target: null
                        onTranslationChanged: (delta) => root.panBy(-delta.x, -delta.y)
                    }
                    TapHandler {
                        enabled: root.editor !== null && root.editor.editingEnabled
                        gesturePolicy: TapHandler.DragThreshold
                        onTapped: (point) => {
                            // Controls have passive tap handlers too; do not interpret their
                            // clicks as underlying geographic placement or marker selection.
                            const controlPoint = mapControls.mapFromItem(overlay, point.position.x, point.position.y);
                            if (controlPoint.x >= 0 && controlPoint.x < mapControls.width && controlPoint.y >= 0 && controlPoint.y < mapControls.height)
                                return;
                            for (const marker of overlay.mapItems) {
                                if (!marker.objectName.startsWith("missionWaypoint-"))
                                    continue;
                                const source = marker.sourceItem;
                                const local = source.mapFromItem(overlay, point.position.x, point.position.y);
                                if (local.x >= 0 && local.x < source.width && local.y >= 0 && local.y < source.height) {
                                    root.editor.selectWaypoint(marker.waypointId);
                                    return;
                                }
                            }
                            if (root.editor.addWaypointMode) {
                                const coordinate = overlay.toCoordinate(point.position);
                                root.editor.addWaypointAt(coordinate.latitude, coordinate.longitude);
                            }
                        }
                    }
                    WheelHandler {
                        target: null
                        onWheel: (event) => root.zoomBy(event.angleDelta.y / 120)
                    }
                }
            }
            Rectangle {
                anchors.left: parent.left
                anchors.bottom: parent.bottom
                anchors.leftMargin: 10
                anchors.bottomMargin: root.onlineEnabled ? 52 : 10
                width: Math.max(scaleLabel.implicitWidth, root.scaleDistance / root.metersPerPixel) + 16
                height: 31
                radius: 4
                color: Theme.background
                Text {
                    id: scaleLabel
                    x: 8
                    y: 4
                    text: (root.scaleDistance >= 1000 ? root.scaleDistance / 1000 + " km"
                        : root.scaleDistance + " m") + "  ·  Z" + overlay.zoomLevel.toFixed(0)
                    color: Theme.text
                    font.family: Theme.monoFamily
                    font.pixelSize: Theme.labelSize
                }
                Rectangle {
                    x: 8
                    y: 21
                    width: root.scaleDistance / root.metersPerPixel
                    height: 5
                    color: "transparent"
                    border.color: Theme.text
                }
            }
            // Controls stay above the bottom copyright area of the OSM map.
            Text {
                objectName: "mapPlacementPrompt"
                anchors.left: parent.left
                anchors.top: mapControls.bottom
                anchors.margins: 10
                visible: root.editor !== null && root.editor.addWaypointMode
                text: "Click map to place waypoint\nDrag still pans · Cancel in editor"
                color: Theme.text
                style: Text.Outline
                styleColor: Theme.background
                font.pixelSize: 12
            }
            Row {
                id: mapControls
                objectName: "mapControls"
                anchors.top: parent.top
                anchors.right: parent.right
                anchors.margins: 10
                spacing: 6
                Rectangle {
                    objectName: "recenterControl"
                    width: 120
                    height: 36
                    color: Theme.background
                    border.color: Theme.border
                    opacity: root.navigation.hasPosition ? 1 : 0.5
                    Text {
                        anchors.centerIn: parent
                        text: root.following ? "FOLLOWING UAV" : "FREE · RECENTER"
                        color: Theme.text
                        font.pixelSize: 13
                        font.family: Theme.fontFamily
                    }
                    TapHandler { enabled: root.navigation.hasPosition; onTapped: root.recenter() }
                }
                Repeater {
                    model: ["−", "+"]
                    Rectangle {
                        required property string modelData
                        width: 36
                        height: 36
                        color: Theme.background
                        border.color: Theme.border
                        Text { anchors.centerIn: parent; text: parent.modelData; color: Theme.text; font.pixelSize: 22 }
                        TapHandler { onTapped: root.zoomBy(parent.modelData === "+" ? 1 : -1) }
                    }
                }
            }
        }
        RowLayout {
            Layout.fillWidth: true
            Layout.margins: 12
            Text {
                objectName: "mapBackgroundStatus"
                text: root.onlineEnabled ? root.backgroundStatus : "SYNTHETIC TERRAIN · NOT REAL GEOGRAPHY"
                color: root.onlineEnabled ? Theme.muted : Theme.synthetic
                font.family: Theme.fontFamily
                font.pixelSize: 12
                wrapMode: Text.Wrap
                Layout.fillWidth: true
            }
            Rectangle {
                objectName: "backgroundControl"
                implicitWidth: 88
                implicitHeight: 30
                color: Theme.background
                border.color: Theme.border
                Text { anchors.centerIn: parent; text: root.onlineEnabled ? "OSM" : "OFFLINE"; color: Theme.text; font.pixelSize: 12; font.family: Theme.fontFamily }
            }
        }
        Text {
            Layout.fillWidth: true
            Layout.leftMargin: 12
            Layout.rightMargin: 12
            Layout.bottomMargin: 10
            text: "MISSION ROUTE · SESSION TRAIL · FIRST POSITION ORIGIN"
            wrapMode: Text.Wrap
            color: Theme.muted
            font.family: Theme.fontFamily
            font.pixelSize: 12
        }
    }
}
