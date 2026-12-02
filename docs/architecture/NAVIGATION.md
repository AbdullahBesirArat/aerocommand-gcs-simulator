# Navigation / GIS foundation — Sprint 5

## Scope and dependencies

Navigation presents pan, zoom, follow and recenter controls, an aircraft marker,
a session origin, and a bounded display trail. The map delegates local waypoint
selection and placement to the mission editor. [Mission editor](MISSION.md)

Qt Location supplies geographic maps/items and the OSM and `itemsoverlay` plugins.
Qt Positioning supplies `QGeoCoordinate`. These dependencies belong exclusively
to Ground Control and presentation tests. Qt Test supplies test pointer events.
Domain, Application, Telemetry, Communication and Telemetry V1 are unchanged.
The Qt-free core build never searches for Qt.

```mermaid
flowchart LR
    UDP --> LiveTelemetryService
    LiveTelemetryService -->|one snapshot / 100 ms GUI timer| TelemetryViewModel
    TelemetryViewModel -->|completed physical values| NavigationViewModel
    NavigationViewModel --> NavigationMap
    NavigationMap -->|geographic items| ItemsOverlay
    OSMBackground -->|same camera| NavigationMap
```

The composition root first completes `TelemetryViewModel::refresh`, then observes
its physical latitude/longitude/heading, aircraft ID and sequence. Navigation never listens
to independent latitude/longitude changes and never repeats E7 conversion. Both
models and QML live on the GUI thread. The Application receive worker remains Qt-free.
Model values are all assigned before navigation notifications are emitted.

## Session origin and bounded display history

The first valid position for the active aircraft is labeled **ORIGIN**, meaning
first observed position in this GCS session. V1 supplies no autopilot Home position.
Origin stays fixed while the aircraft moves; a different aircraft ID resets both
origin and trail. Tracking is single-aircraft; tracks are never merged.

The in-memory `QList<QGeoCoordinate>` retains at most **1,024** points in insertion
order. Before appending to a full list, its oldest point is removed. Origin survives
trail eviction. One MapPolyline receives a value-owned list; no per-point delegates
or map recreation are used. Qt implicit sharing may detach/copy the bounded list
on update: worst-case O(1024) per 100 ms observation, with no unbounded history.
There is no file/database persistence, logging or replay.

The trail samples positions observed at the 100 ms presentation refresh, not every
UDP datagram. An identical sequence for the same aircraft ignores the entire navigation pose, including heading. A changed
sequence with identical consecutive coordinates consumes that observation without
appending a point; heading still updates atomically. Only equality is used; UINT32_MAX → 0 and lower sequence values
are accepted in arrival/observation order. A full sequence cycle between GUI
observations would be indistinguishable from a duplicate; V1 offers no session ID.
No distance threshold or interpolation is added.

## Coordinates and map camera

Physical degrees use latitude [-90, 90] and longitude [-180, 180). The defensive
API rejects non-finite/out-of-range coordinates or heading (valid range [0, 360)), missing telemetry and aircraft ID zero.
The equivalent +180 endpoint is canonicalized to -180. Invalid observations leave
all existing state intact. QGeoCoordinate values feed MapQuickItem and MapPolyline;
Qt Location owns geographic projection and dateline rendering. No custom Mercator
math or screen-space trail exists.

The UDP codec/TelemetryViewModel already guarantees physical valid values in the
production path. Navigation's validation protects its public observation API; the
+180 endpoint handling is only defensive, not a competing lower-layer convention.

Tests retain coordinates on both sides of the dateline and at high latitudes,
including valid poles. Finite, safe presentation is required; useful imagery or
an on-screen marker exactly at the poles is not promised by Mercator providers.

Before telemetry arrives, the camera starts at the first demo waypoint at zoom
14 when follow is enabled and the route has waypoints. The fallback is a neutral
(0, 0) overview at zoom 3. Aircraft and origin markers and the trail appear only
as telemetry becomes available.
The map remains north-up, untilted. The arrow points north at heading 0; clockwise
90/180/270 point east/south/west. It has no autonomous motion animation.

Follow is initially enabled and tracks current coordinates. The first followed
position centers the camera on the aircraft at zoom 14. Mouse drag calls
Qt's `Map.pan` and disables follow. Updates then leave the camera alone. RECENTER
restores follow and centers on the latest coordinate; it is disabled without data.
RECENTER preserves zoom. Aircraft changes preserve follow mode and zoom, while
resetting origin and trail. A pan before the first observation prevents the initial
zoom change; later recenter preserves that chosen zoom.
Wheel and +/- controls bound zoom to 2..18. With editing enabled, marker clicks
select a waypoint. After **Add WP on map** is armed, a valid click on the map
outside the controls and waypoint markers appends one waypoint.

## Background and provider failure

**Showcase update:** the OSM background is now **off by default**. Ground Control starts with a procedural
`SyntheticBackdrop` (shaded terrain-like texture plus a geo grid that follows the overlay camera), labelled
"SYNTHETIC BACKDROP · NOT REAL GEOGRAPHY". `--online-map` opts in to the OSM background described below.
`--offline-map` is still accepted and states the default explicitly. As a result, a default launch makes no
Internet requests. The former runtime **TILES ON/OFF** control is now a read-only OFFLINE/OSM indicator, so
the background mode is chosen only at launch. The paragraphs below describe the opt-in OSM mode.

`NavigationMap` owns an optional OSM background Map and a transparent
`itemsoverlay` Map above it. The overlay camera is authoritative; the background
binds its center/zoom. Turning **TILES OFF**, or launching `--offline-map`, removes
the OSM Map altogether. Geographic items, controls, instruments and UDP still work.
There is no offline tile package manager, scraper, bulk downloader or private key.

The OSM plugin identifies requests with `AeroCommand/0.1 (portfolio GCS demo)`.
Prefetching is disabled; ordinary provider caching remains Qt's responsibility.
The base map keeps its required copyright notice visible and opens provider
attribution links. Controls sit at the top right; nothing is laid over the base
map's bottom attribution area. The overlay is clipped above a reserved 48-pixel
bottom copyright band while retaining the full map dimensions/camera, so even a
marker or trail cannot cover the OSM attribution. Qt chooses the provider for its standard OSM map
type; it may involve external provider metadata as well as tile servers.

The status explicitly says uncached tiles require Internet. Provider error strings
show BACKGROUND UNAVAILABLE; background-off mode says overlay only. **No ONLINE
health claim is inferred from mapReady**. Qt's public Map error/mapReady properties
describe provider initialization and may not report every individual tile failure.
Consequently a blank/incomplete background can coexist with no provider error;
the persistent availability caveat and TILES OFF control remain accessible.
Per-tile availability scoring is outside this sprint. Qt 6.8's QML tooling lacks
complete metadata for the Map error enum, so status uses its public errorString;
an error without a string is covered only by the persistent availability caveat.

Online imagery belongs to external providers. Uncached tiles may require Internet;
provider availability, terms and service levels are not owned or guaranteed by
AeroCommand. Respect provider terms and attribution. This is a portfolio/demo,
not a production tile-distribution service.

Tile traffic is an independent third-party network dependency. Neither imagery
nor background availability authenticates aircraft data. Map failures do not change
telemetry freshness. Telemetry remains unauthenticated, unencrypted, best-effort UDP.

References: [Qt 6.8 OSM plugin](https://doc.qt.io/qt-6.8/location-plugin-osm.html),
[items overlay plugin](https://doc.qt.io/qt-6.8/location-plugin-itemsoverlay.html),
[Map API](https://doc.qt.io/qt-6.8/qml-qtlocation-map.html).

## Freshness and tests

| Telemetry state | Geographic display |
| --- | --- |
| Waiting | No position/origin/trail; neutral camera usable |
| Live | Valid completed observations update aircraft and bounded trail |
| Stale | Last position/origin/trail retained; telemetry badge remains Stale |
| Stopped | Last geographic display retained; no autonomous updates |
| Recovery | A new observation resumes normal updates, keeping session origin |

Automated tests load actual embedded production QML with OSM disabled. The
`itemsoverlay` plugin requires no DNS/tiles/provider service. Tests inspect actual
MapQuickItem/MapPolyline coordinates, not source strings, and send Qt pointer events
for pan, wheel and recenter. Model tests cover coherent signals, 1,100 observations,
duplicate policy, identity reset, wrap, arrival order and defensive coordinates.
Real localhost UDP tests exercise the service → completed telemetry → navigation
→ QML path, freshness retention and recovery. Existing instrument tests remain.

Ground Control retains production QML cache generation. Separate executable smoke
checks validate resource loading away from the source directory. The real OSM
composition receives a manual runtime smoke, with availability recorded separately
from deterministic test success. Offscreen software rendering validates item state;
native rendering is also required to assess geographic lines and background tiles.
Resolution checks cover 1280×720, 1600×900, 1920×1080 and near-minimum geometry.

## Development environment adjustment

The existing isolated Windows Qt 6.8.3 MinGW kit initially lacked Location and
Positioning. Only matching `qtlocation` and `qtpositioning` archives were installed
outside the repository, without reinstalling base Qt or upgrading versions:

```sh
aqt install-qt windows desktop 6.8.3 win64_mingw -O <existing-isolated-sdk-root> --modules qtlocation qtpositioning --noarchives
```

Both CMake module versions, QML import plugins and OSM/itemsoverlay DLLs must match
6.8.3. SDK paths belong in the environment or ignored user presets. Cross-platform
source is intended; Windows validation does not establish Linux runtime support.

## Windows native verification limitation

The native HMI suite uses `QSG_RHI_BACKEND=opengl` during Sprint 5 verification.
The default Windows D3D backend passed ordinary cockpit/UDP rendering but timed
out during the pre-existing repeated horizon resize/readback stress case. No test
was removed or disabled; the entire suite is executed offscreen and with native
OpenGL. This records an observed backend/environment limitation, not a diagnosed
driver defect. `QT_SCALE_FACTOR=0.75` lets all requested logical desktop sizes fit
the available monitor. Production does not force either environment setting.

The final audit additionally exercised D3D11 with actual mouse/wheel events,
normal cockpit resize/readback, and the real OSM copyright item at all requested
sizes. Production startup, Waiting/Live/Stale and bounded shutdown also passed
without a renderer override. Native OpenGL completed all 33 HMI cases. A preliminary
native full-suite attempt also exceeded its timeout while concurrent clean builds
were running; the isolated rerun passed. Heavy readback timing remains environment
sensitive, and full D3D stress verification is not claimed.

OSM provider initialization and attribution were verified. Background frames were
blank or partially rendered with provider API-key-required watermarks; an unrestricted,
usable online tile service was not verified. No private key or alternative provider was added.
