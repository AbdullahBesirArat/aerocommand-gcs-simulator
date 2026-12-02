pragma ComponentBehavior: Bound
import QtQuick
import QtQuick3D
import QtQuick3D.Helpers
import QtPositioning

Item {
    id: root
    required property TelemetryViewModel telemetry
    required property NavigationViewModel navigation
    required property MissionViewModel mission
    required property CenterCanvas cockpit
    readonly property string mode: cockpit.cameraMode
    readonly property string cameraInsetMode: cockpit.cameraInsetMode
    readonly property bool live: telemetry.telemetryState === "Live"
    readonly property bool stale: telemetry.telemetryState === "Stale"
    readonly property bool hasPose: telemetry.hasTelemetry && navigation.hasPosition
    // The airfield surface sits below the model's CG at altitude zero.
    readonly property real airfieldElevation: -0.36
    readonly property geoCoordinate origin: navigation.hasPosition ? navigation.originCoordinate
        : mission.routeCoordinates.length > 0 ? mission.routeCoordinates[0] : QtPositioning.coordinate()
    readonly property list<vector3d> route: {
        // missionChanged also covers altitude-only edits.
        const coordinates = mission.routeCoordinates;
        return coordinates.length ? frame.route(mission, origin) : [];
    }
    property list<vector3d> trail: []
    property real trailAircraft: 0
    property real trailSequence: -1
    property real propAngle: 0
    property real idleAngle: -57
    property real orbitPhase: 0
    property real filteredHeading: telemetry.heading
    readonly property real headingError: ((telemetry.heading - filteredHeading + 540) % 360) - 180
    readonly property real chaseHeading: filteredHeading
    readonly property PerspectiveCamera destination: !hasPose ? idle
        : mode === "NOSE" ? nose : mode === "ORBIT" ? orbit : chase
    readonly property string cameraTransitionState: transition.running ? "transitioning" : "settled"
    property real progress: 1
    property bool transitionReady: false
    property vector3d startOffset: Qt.vector3d(0, 0, 0)
    property quaternion startRotation: Qt.quaternion(1, 0, 0, 0)
    property real startFov: 55
    property PerspectiveCamera targetCamera: null

    onDestinationChanged: {
        if (!transitionReady)
            return;
        transition.stop();
        startOffset = activeCamera.position.minus(aircraft.position);
        startRotation = activeCamera.rotation;
        startFov = activeCamera.fieldOfView;
        progress = 0;
        targetCamera = destination;
        transition.start();
    }
    NumberAnimation {
        id: transition
        target: root
        property: "progress"
        to: 1
        duration: 700
        easing.type: Easing.InOutCubic
    }
    Timer { id: orbitResume; interval: 1600 }

    function sampleTrail(): void {
        if (!live || !hasPose || (trailAircraft === telemetry.aircraftId && trailSequence === telemetry.sequence))
            return;
        const sameAircraft = trailAircraft === telemetry.aircraftId;
        const points = sameAircraft ? trail.slice(-599) : [];
        const point = frame.position(navigation.currentCoordinate, telemetry.altitude + 0.3, origin);
        if (points.length === 0 || points[points.length - 1].minus(point).length() > 0.3)
            points.push(point);
        trail = points;
        trailAircraft = telemetry.aircraftId;
        trailSequence = telemetry.sequence;
    }

    SceneFrame { id: frame }
    Connections {
        target: root.telemetry
        // Navigation observes the same snapshot after the telemetry model emits its notification.
        function onSnapshotApplied(): void { Qt.callLater(root.sampleTrail); }
    }
    Component.onCompleted: {
        targetCamera = destination;
        transitionReady = true;
        sampleTrail();
    }

    FrameAnimation {
        running: root.live || !root.hasPose || root.mode === "ORBIT"
        onTriggered: {
            if (root.live) {
                const error = root.headingError;
                root.filteredHeading = (root.filteredHeading + 360
                    + error * (1 - Math.exp(-frameTime / 0.16))) % 360;
                root.propAngle = (root.propAngle + root.telemetry.groundSpeed * 65 * Math.min(frameTime, 0.05)) % 360;
            } else {
                root.idleAngle = -57 + 5 * Math.sin(elapsedTime * 0.35);
            }
            if (root.mode === "ORBIT")
                root.orbitPhase = frame.orbitAngle(root.orbitPhase, frameTime, orbitDrag.active || orbitResume.running);
        }
    }

    Fog {
        id: haze
        enabled: true
        color: "#b9cbd7"
        depthEnabled: true
        depthNear: 580
        depthFar: 4600
        density: 0.48
    }
    View3D {
        id: view
        anchors.fill: parent
        camera: root.cameraInsetMode === "swapped" && root.hasPose ? feed : activeCamera
        importScene: world
        environment: SceneEnvironment {
            backgroundMode: SceneEnvironment.SkyBox
            lightProbe: Texture {
                textureData: ProceduralSkyTextureData {
                    textureQuality: ProceduralSkyTextureData.SkyTextureQualityLow
                    skyTopColor: "#71a0cf"
                    skyHorizonColor: "#c6d9e4"
                    groundHorizonColor: "#c6d9e4"
                    groundBottomColor: "#434239"
                    sunLatitude: 32
                    sunLongitude: 48
                    sunEnergy: 0
                }
            }
            probeExposure: 0.77
            tonemapMode: SceneEnvironment.TonemapModeFilmic
            antialiasingMode: SceneEnvironment.MSAA
            antialiasingQuality: SceneEnvironment.Medium
            fog: haze
        }
    }

    Node {
        id: world
        DirectionalLight {
            eulerRotation: Qt.vector3d(-32, -48, 0)
            color: "#fff1db"
            ambientColor: "#485460"
            brightness: 1.23
            castsShadow: true
            shadowMapFar: 115
            shadowMapQuality: DirectionalLight.ShadowMapQualityHigh
            shadowBias: 0.15
            softShadowQuality: DirectionalLight.PCF4
            shadowFilter: 0.9
            shadowFactor: 60
        }
        SyntheticSurfaceDetail { id: groundDetail }
        Model {
            y: root.airfieldElevation
            geometry: SyntheticTerrainGeometry { id: terrain }
            castsShadows: false
            materials: PrincipledMaterial {
                vertexColorsEnabled: true
                roughness: 1
                normalStrength: 0.40
                normalMap: Texture {
                    textureData: groundDetail
                    scaleU: 260
                    scaleV: 260
                    tilingModeHorizontal: Texture.Repeat
                    tilingModeVertical: Texture.Repeat
                    generateMipmaps: true
                    mipFilter: Texture.Linear
                }
                baseColorMap: Texture {
                    textureData: SyntheticGroundTexture {}
                    generateMipmaps: true
                    minFilter: Texture.Linear
                    magFilter: Texture.Linear
                    mipFilter: Texture.Linear
                }
            }
        }
        Model {
            y: root.airfieldElevation
            source: "#Cone"
            instancing: SyntheticForestInstancing {}
            castsShadows: false
            materials: PrincipledMaterial { roughness: 1 }
        }
        Model {
            y: root.airfieldElevation
            geometry: SyntheticBroadleafGeometry {}
            instancing: SyntheticForestInstancing { broadleaf: true }
            castsShadows: false
            materials: PrincipledMaterial { roughness: 1 }
        }
        Model {
            y: root.airfieldElevation
            geometry: SyntheticFarmGeometry {}
            instancing: SyntheticFarmInstancing {}
            castsShadows: false
            materials: PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.92 }
        }
        Node {
            y: root.airfieldElevation
            PrincipledMaterial {
                id: asphalt
                baseColor: "#464849"
                roughness: 0.97
                normalStrength: 0.42
                normalMap: Texture {
                    textureData: groundDetail
                    scaleU: 48
                    scaleV: 5
                    tilingModeHorizontal: Texture.Repeat
                    tilingModeVertical: Texture.Repeat
                    generateMipmaps: true
                    mipFilter: Texture.Linear
                }
            }
            Model {
                source: "#Cube"
                y: 0.015
                scale: Qt.vector3d(3, 0.0005, 0.18)
                castsShadows: false
                materials: [asphalt]
            }
            Model {
                source: "#Cube"
                position: Qt.vector3d(-57, 0.011, 24.5)
                scale: Qt.vector3d(0.68, 0.0004, 0.32)
                castsShadows: false
                materials: [asphalt]
            }
            Model {
                position: Qt.vector3d(-65, 0, 35)
                scale: Qt.vector3d(0.24, 0.057, 0.12)
                geometry: SyntheticFarmGeometry {}
                castsShadows: false
                materials: PrincipledMaterial { vertexColorsEnabled: true; roughness: 0.86 }
            }
            Model {
                geometry: SyntheticRunwayMarkings {}
                castsShadows: false
                materials: PrincipledMaterial { baseColor: "#d9d5be"; roughness: 1 }
            }
        }
        Model {
            visible: root.hasPose
            geometry: ScenePolylineGeometry { width: 0.75; points: root.route }
            castsShadows: false
            materials: PrincipledMaterial { lighting: PrincipledMaterial.NoLighting; baseColor: Theme.route }
        }
        Model {
            geometry: ScenePolylineGeometry {
                width: 0.085
                points: root.trail
                exclusionCenter: aircraft.position
                exclusionRadius: 25
            }
            castsShadows: false
            materials: PrincipledMaterial { lighting: PrincipledMaterial.NoLighting; baseColor: "#712ccde3" }
        }
        Repeater3D {
            model: root.route
            delegate: Node {
                id: waypoint
                required property vector3d modelData
                position: modelData
                visible: root.hasPose
                Model {
                    visible: Math.hypot(waypoint.x - aircraft.x, waypoint.z - aircraft.z) > 28
                    geometry: ScenePolylineGeometry {
                        width: 0.35
                        points: [Qt.vector3d(0, 0, 0),
                            Qt.vector3d(0, root.airfieldElevation + terrain.heightAt(waypoint.x, waypoint.z) - waypoint.y, 0)]
                    }
                    castsShadows: false
                    materials: PrincipledMaterial { lighting: PrincipledMaterial.NoLighting; baseColor: "#a6b6c6" }
                }
                Model {
                    geometry: ScenePolylineGeometry {
                        width: 0.4
                        points: {
                            const ring = [];
                            for (let i = 0; i <= 24; ++i) {
                                const angle = i * Math.PI / 12;
                                ring.push(Qt.vector3d(2.4 * Math.cos(angle), 0, 2.4 * Math.sin(angle)));
                            }
                            return ring;
                        }
                    }
                    castsShadows: false
                    materials: PrincipledMaterial { lighting: PrincipledMaterial.NoLighting; baseColor: Theme.route }
                }
            }
        }

        Node {
            id: aircraft
            position: root.hasPose
                ? frame.position(root.navigation.currentCoordinate, root.telemetry.altitude, root.origin)
                : Qt.vector3d(0, 0, 0)
            eulerRotation: root.hasPose
                ? frame.attitude(root.telemetry.roll, root.telemetry.pitch, root.telemetry.heading)
                : Qt.vector3d(0, -90, 0)

            PrincipledMaterial { id: airframe; baseColor: "#dcded9"; roughness: 0.45; clearcoatAmount: 0.17 }
            PrincipledMaterial { id: fairing; baseColor: "#aeb6b8"; roughness: 0.47 }
            PrincipledMaterial { id: controls; baseColor: "#849096"; roughness: 0.54 }
            PrincipledMaterial { id: composite; baseColor: "#30383b"; roughness: 0.59 }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.Fuselage }
                materials: [airframe]
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.Wing }
                materials: [airframe]
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.TailBooms }
                materials: [airframe]
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.Tail }
                materials: [airframe]
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.Gimbal }
                materials: [composite]
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.SensorWindow }
                materials: PrincipledMaterial { baseColor: "#171f27"; roughness: 0.14; clearcoatAmount: 0.65 }
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.EngineHousing }
                materials: [fairing]
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.WingControls }
                materials: [controls]
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.Rudders }
                materials: [controls]
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.AirframeDetails }
                materials: [composite]
            }
            Model {
                z: 0.91
                y: 0.012
                eulerRotation.z: root.propAngle
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.Propeller }
                materials: [composite]
            }
            Model {
                z: 0.91
                y: 0.012
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.Spinner }
                materials: [fairing]
            }
            Model {
                z: 0.91
                y: 0.012
                visible: root.hasPose && root.telemetry.groundSpeed > 0
                castsShadows: false
                receivesShadows: false
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.PropellerBlur }
                materials: PrincipledMaterial {
                    baseColor: "#363c40"
                    opacity: Math.min(0.13, root.telemetry.groundSpeed * 0.01)
                    cullMode: Material.NoCulling
                    lighting: PrincipledMaterial.NoLighting
                }
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.NavLightLeft }
                materials: PrincipledMaterial { baseColor: "#ff2424"; emissiveFactor: Qt.vector3d(1, 0.025, 0.025) }
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.NavLightRight }
                materials: PrincipledMaterial { baseColor: "#32ff81"; emissiveFactor: Qt.vector3d(0.025, 1, 0.15) }
            }
            Model {
                geometry: ProceduralUavGeometry { part: ProceduralUavGeometry.NavLightTail }
                materials: PrincipledMaterial { baseColor: "white"; emissiveFactor: Qt.vector3d(0.8, 0.8, 0.8) }
            }
            PerspectiveCamera {
                id: nose
                position: Qt.vector3d(0, 0.04, -1.72)
                eulerRotation.x: -4
                clipNear: 0.08
                clipFar: 8000
                fieldOfView: 77
                fieldOfViewOrientation: PerspectiveCamera.Vertical
            }
        }
        PerspectiveCamera {
            id: activeCamera
            readonly property PerspectiveCamera target: root.targetCamera ?? idle
            position: {
                const point = aircraft.position.plus(root.startOffset.times(1 - root.progress))
                    .plus(target.scenePosition.minus(aircraft.position).times(root.progress));
                const ground = root.airfieldElevation + terrain.surfaceHeightAt(point.x, point.z);
                return frame.clampCameraHeight(point, ground + 0.12);
            }
            rotation: frame.interpolateRotation(root.startRotation, target.sceneRotation, root.progress)
            fieldOfView: root.startFov + (target.fieldOfView - root.startFov) * root.progress
            fieldOfViewOrientation: PerspectiveCamera.Vertical
            clipNear: 0.08
            clipFar: 8000
        }
        PerspectiveCamera {
            id: chase
            objectName: "chaseCamera"
            position: {
                const point = aircraft.position.plus(frame.chaseOffset(root.chaseHeading).times(0.61));
                const ground = root.airfieldElevation + terrain.surfaceHeightAt(point.x, point.z);
                return frame.clampCameraHeight(point, ground + 1.2);
            }
            eulerRotation: Qt.vector3d(-Math.atan2(y - aircraft.y, Math.hypot(x - aircraft.x, z - aircraft.z))
                * 180 / Math.PI, -root.chaseHeading, 0)
            fieldOfView: 55
            fieldOfViewOrientation: PerspectiveCamera.Vertical
            clipNear: 0.4
            clipFar: 8000
        }
        Node {
            position: aircraft.position
            eulerRotation: Qt.vector3d(0, -root.telemetry.heading, 0)
            PerspectiveCamera {
                id: feed
                position: Qt.vector3d(0, -0.18, -1.65)
                eulerRotation.x: -30
                fieldOfView: 55
                fieldOfViewOrientation: PerspectiveCamera.Vertical
                clipNear: 0.12
                clipFar: 8000
            }
        }
        Node {
            position: aircraft.position
            eulerRotation: Qt.vector3d(0, root.idleAngle, 0)
            PerspectiveCamera {
                id: idle
                position: Qt.vector3d(0, 3.1, 8.6)
                eulerRotation.x: -19
                fieldOfView: 54
                fieldOfViewOrientation: PerspectiveCamera.Vertical
                clipNear: 0.08
                clipFar: 8000
            }
        }
        Node {
            id: orbitTarget
            x: aircraft.x
            z: aircraft.z
            y: {
                const azimuth = (orbitPivot.azimuth + root.orbitPhase) * Math.PI / 180;
                const elevation = orbitPivot.currentElevation * Math.PI / 180;
                const reach = orbitPivot.distance * Math.cos(elevation);
                const ground = terrain.surfaceHeightAt(x + reach * Math.sin(azimuth),
                    z + reach * Math.cos(azimuth)) + root.airfieldElevation;
                return Math.max(aircraft.y, ground + 1 - orbitPivot.distance * Math.sin(elevation));
            }
            Node {
                id: orbitPivot
                property real azimuth: 32
                property real elevation: 22
                property real distance: 7.8
                readonly property real currentElevation: elevation + 3 * Math.sin(root.orbitPhase * Math.PI / 180)
                eulerRotation: Qt.vector3d(-currentElevation, azimuth + root.orbitPhase, 0)
                PerspectiveCamera {
                    id: orbit
                    z: orbitPivot.distance
                    clipNear: 0.08
                    clipFar: 8000
                }
            }
        }
    }

    DragHandler {
        id: orbitDrag
        enabled: root.mode === "ORBIT" && root.hasPose
        target: null
        onActiveChanged: { if (!active) orbitResume.restart(); }
        onTranslationChanged: (delta) => {
            orbitPivot.azimuth -= delta.x * 0.35;
            orbitPivot.elevation = Math.max(12, Math.min(68, orbitPivot.elevation + delta.y * 0.25));
        }
    }
    WheelHandler {
        enabled: orbitDrag.enabled
        target: null
        onWheel: (event) => {
            orbitResume.restart();
            orbitPivot.distance = Math.max(6.5, Math.min(18,
                orbitPivot.distance * Math.exp(-event.angleDelta.y / 1200)));
        }
    }

    Repeater {
        model: root.route
        delegate: Rectangle {
            id: tag
            required property int index
            required property vector3d modelData
            readonly property vector3d screenPoint: {
                // Projection depends on the selected camera transform and viewport dimensions.
                const transform = view.camera.sceneTransform;
                if (!transform || view.width <= 0 || view.height <= 0)
                    return Qt.vector3d(-1, -1, -1);
                return view.mapFrom3DScene(modelData);
            }
            x: screenPoint.x - width / 2
            y: screenPoint.y - height - 5
            visible: root.hasPose && root.cameraInsetMode !== "swapped" && screenPoint.z > 0 && x >= 0 && y >= 52 && x + width <= view.width && y + height <= view.height - 37
            width: waypointLabel.implicitWidth + 12
            height: 21
            radius: 4
            color: Theme.background
            border.color: Theme.route
            Text {
                id: waypointLabel
                anchors.centerIn: parent
                text: "WP" + (tag.index + 1)
                color: Theme.text
                font.family: Theme.monoFamily
                font.pixelSize: Theme.labelSize
            }
        }
    }

    Rectangle {
        visible: root.cameraInsetMode === "swapped" && root.hasPose
        anchors.left: parent.left
        anchors.bottom: provenance.top
        anchors.margins: 10
        width: swappedLabel.implicitWidth + 14
        height: 28
        color: Theme.background
        border.color: Theme.border
        Text {
            id: swappedLabel
            anchors.centerIn: parent
            text: "SYNTHETIC CAMERA  ·  " + (root.stale ? "FEED STALE" : "LIVE FEED")
            color: root.stale ? Theme.stale : Theme.synthetic
            font.family: Theme.monoFamily
            font.pixelSize: Theme.labelSize
        }
    }

    SyntheticCameraInset {
        anchors.right: parent.right
        anchors.bottom: provenance.top
        anchors.margins: 9
        readonly property bool expanded: root.cameraInsetMode === "expanded"
        width: expanded ? root.width * 0.72 : Math.max(166, Math.min(320, root.width * 0.31))
        height: expanded ? root.height * 0.68 : Math.max(112, Math.round(width * 0.68))
        swapped: root.cameraInsetMode === "swapped" && signalAvailable
        controls: root.cockpit
        pitch: root.telemetry.pitch
        roll: root.telemetry.roll
        scene: world
        feedCamera: swapped ? activeCamera : feed
        feedEnvironment: SceneEnvironment {
            backgroundMode: SceneEnvironment.Transparent
            tonemapMode: SceneEnvironment.TonemapModeFilmic
            fog: haze
        }
        signalAvailable: root.hasPose && (root.live || root.stale)
        stale: root.stale
        flightText: "ALT " + root.telemetry.altitude.toFixed(0) + " m   GS "
            + root.telemetry.groundSpeed.toFixed(1) + " m/s\nHDG "
            + ("00" + (Math.round(root.telemetry.heading) % 360)).slice(-3) + "\u00b0"
        timeText: root.hasPose ? "T+" + root.telemetry.simulationTime.toFixed(1) + " s" : "T+—"
    }

    Rectangle {
        id: status
        anchors.top: parent.top
        anchors.right: parent.right
        anchors.margins: 10
        width: stateLabel.implicitWidth + 18
        height: 28
        visible: !root.live
        color: Theme.background
        border.color: stateLabel.color
        clip: true
        Repeater {
            model: root.stale ? Math.ceil(status.width / 10) + 3 : 0
            Rectangle {
                required property int index
                x: index * 10 - 17
                y: -6
                width: 1
                height: 40
                rotation: 35
                color: Theme.stale
                opacity: 0.25
            }
        }
        Text {
            id: stateLabel
            anchors.centerIn: parent
            text: root.stale ? "STALE — LAST KNOWN" : root.telemetry.telemetryState === "Stopped" ? "RECEIVER STOPPED" : "NO TELEMETRY"
            color: root.stale ? Theme.stale : root.telemetry.telemetryState === "Stopped" ? Theme.danger : Theme.waiting
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
            font.bold: true
        }
    }
    Rectangle {
        id: provenance
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 26
        color: Theme.background
        Text {
            anchors.centerIn: parent
            text: "SIMULATED UAV · SYNTHETIC TERRAIN — NOT REAL GEOGRAPHY"
            color: Theme.synthetic
            font.family: Theme.fontFamily
            font.pixelSize: Theme.labelSize
        }
    }
}
