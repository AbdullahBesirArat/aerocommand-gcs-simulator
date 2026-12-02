# Flight instruments and HMI

Sprint 4 starts at the existing read-only `TelemetryViewModel` boundary. Main
alone receives that object; instruments receive physical scalar values and a
`hasData` flag. Domain, Application, Telemetry V1, Communication and the ViewModel
implementation remain unchanged. Display concerns remain in Presentation.

## Hierarchy and contracts

```text
Main (TelemetryViewModel)
  StatusBadge (telemetryState)
  ArtificialHorizon (pitch, roll, hasData)
  Altimeter (altitude, hasData)
  AirspeedIndicator (groundSpeed, hasData)
  VerticalSpeedIndicator (verticalSpeed, hasData)
  BatteryIndicator (battery, hasData)
  GpsIndicator (satellites, hasData)
  HeadingIndicator (heading, hasData)
  TelemetryCard (heading, rows: label/value pairs)
```

`ValueReadout` shares label/unit/value/precision/availability formatting.
`Theme` contains immutable color, typography and spacing tokens, with no telemetry
or application state. The GUI timer copies coherent snapshots every 100 ms;
notifications drive scalar bindings. There are no instrument timers, animations,
dynamic component creation or per-frame scene rebuilding.
Metadata card repeaters use row count as their model; updating values in the same
rows does not replace delegates or rebuild the visual tree.

## Artificial horizon

Positive pitch means nose up: the horizon moves down relative to the stationary
aircraft symbol. Positive roll means right bank: the scene rotates counterclockwise
in screen coordinates. Numeric readouts preserve original pitch and roll.
Visual roll is `-roll`, supporting the complete -180..180 degree range.

The clipped viewport contains a centered roll parent with `rotation = -roll`.
Its pitch child has `y = visualPitch * pixelsPerDegree`. Sky, ground, horizon line
and ladder belong to that child. A local pitch translation precedes the outer
rotation (`R(-roll) * T(pitch)`). At a bank angle the translation rotates with the
plane, rather than moving in fixed screen-vertical coordinates. The aircraft
reference and fixed roll marks are viewport siblings of the moving parent. The
bank indicator belongs to the roll parent but not the translated pitch child:
it moves against the fixed scale with `-roll`. Scale ticks use the same sign mapping.

`pixelsPerDegree = viewport.height / 90` and
`pitchOffset = visualPitch * pixelsPerDegree`: five degrees span height / 18 pixels.
Visual pitch clamps to ±45 degrees; numeric pitch does not clamp. Oversized native
QML rectangles cover the viewport at extreme attitude, with clipping confining
them to the instrument. Plane extents derive from the larger viewport dimension
for wide and tall aspect ratios. The ladder has signed five-degree intervals
from -30 to +30; its hidden zero mark leaves a single horizon line. Ladder labels
rotate with the horizon, including inverted attitude. Roll marks indicate
0, ±30, ±60, ±90 and 180 degrees on a radius that fits either viewport dimension.
The moving bank index is hidden without data. This is a simplified presentation
instrument, not a certified attitude indicator.

## Compass and other measurements

Heading is clockwise from north, 0 inclusive to 360 exclusive. A repeated compass
tape uses three pixels per degree with ten-degree ticks, numeric labels every
30 degrees, and N/E/S/W at 0/90/180/270. Repeated segments cover the north boundary.
The 359→0 update changes apparent tape position by one degree; no animation
interpolates through an entire turn. Numeric heading rounds to one decimal within
the canonical circle: 359.99 degrees displays 0.0 degrees, never 360.0 degrees.

Altitude uses meters with a local tape: ten meters span twenty pixels.
`AirspeedIndicator.qml` displays **Ground Speed**, in m/s; the existing measurement
is not IAS or aerodynamic airspeed. Its neutral bar spans 0..40 m/s. Vertical speed
uses m/s with a symmetric ±5 m/s bar and CLIMB/LEVEL/DESCENT text. These spans are
display scales, not operating limits. Bars saturate visually; numeric values remain
accurate. Battery uses a neutral percent bar without low-battery thresholds. GPS
shows satellite count, including zero, without quality classification. Secondary
cards retain position, yaw, identity, sequence, simulated time, mode, status and
temperature.

## Availability and state

Missing numeric data shows an em dash. Attitude and heading geometry remain neutral,
with subdued compass markings and an explicit NO TELEMETRY label on the horizon.
Zero with valid data renders as zero. Waiting, Live, Stale and Stopped always have
explicit text; color supplements it. Stale and Stopped retain the last snapshot,
matching the service/ViewModel contract. No animation fabricates movement after
reception ends. Startup errors appear as bounded plain text.

## Layout and verification

Desktop minimum is 1280x720. Qt RowLayout/ColumnLayout allocate a growing horizon,
primary measurement column and vehicle-status column. A full-width compass and
secondary cards follow. Font sizes stay readable at 1600x900 and 1920x1080.
The cockpit layout targets desktop windows. See [Navigation](NAVIGATION.md) for
the map panel and [Mission](MISSION.md) for the editor.

`hmi-tests` loads the same QML sources as Ground Control using a QGuiApplication
and Catch2 runner. Its source-loading module avoids Qt's Windows cache-generator
relative-path issue; Ground Control retains compiled QML and separate runtime
verification.
The source is embedded in the test executable's Qt resources, not loaded through
an absolute filesystem path. Only test bytecode generation is disabled with
`NO_CACHEGEN`; production retains its QML cache. The Qt/Ninja failure was a generated
test cache path containing `hmi-tests_../ui` on Windows. Missing module/component
resources fail component creation clearly.

Tests check loads, missing/zero/signed/boundary values, actual mapped
horizon transforms, stationary reference, cardinal labels, periodic wrap, all
instrument bindings, state retention, rendered frames, nonoverlapping bounds at
four cockpit sizes (1280×720, 1296×736, 1600×900, and 1920×1080), and real localhost UDP simulator phase samples reaching the
service→ViewModel→QML path. QQmlEngine warnings fail render checks. Diagnostic modes
also check every instrument input and availability flag in rendered Live/Stale
frames. Runtime output must be reviewed for warnings outside QQmlEngine too.
CTest forces Qt stderr logging so Windows GUI diagnostics are captured reliably.

Optional `AEROCOMMAND_RENDER_ARTIFACT_DIR` saves test PNGs for inspection; use an
ignored build directory. Test phase samples are not a product telemetry generator.
The independent simulator executable remains unpaced; the GUI may coalesce its
short burst into the final snapshot. Tests preserve intermediate phases by sending
and verifying selected simulator snapshots individually.

Limitations include no alerts, link scoring, flight logging, replay, or deployment
package. Units and conventions are
explicit, but no aeronautical certification is claimed. Linux execution requires
validation on an actual target host.
