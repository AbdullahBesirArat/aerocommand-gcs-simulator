# Mission domain, route and local editing — Sprints 6–8

## Scope and ownership

Mission is a Domain definition, independent of Qt, networking, files, serialization,
databases, and map providers. It does not execute a route, upload a mission, issue
commands, infer waypoint progress, or control an aircraft. This is a synthetic
software demonstration. Sprint 7 permits explicit local editing. Sprint 8 adds
explicit local document import/export through Infrastructure and Presentation;
Domain still knows nothing about files. Database persistence and execution remain future work.

Presentation → Application → Domain:

- Domain owns validated Mission/Waypoint values and horizontal route calculations.
- Application converts a valid Mission into a value-owned immutable MissionReadModel
  and creates a deterministic demonstration snapshot.
- The composition root passes that snapshot to MissionViewModel. This GUI-thread
  QAbstractListModel converts physical values to Qt coordinates and display roles.
- Main, MissionSummary, NavigationMap and WaypointMarker render read-only data.

There is no repository interface or background mission service: there is only one
in-memory editor, so neither adds useful behavior.
The read snapshot owns its strings/rows and outlives the temporary Domain mission.
The composition root owns the presentation model before creating the QML engine,
and destroys the engine first. No QML-owned Domain objects or borrowed row pointers
are exposed.

## IDs, fields and invariants

MissionId and WaypointId follow VehicleId's nonzero uint32 factory convention:
`from_value(0)` returns nullopt, valid values compare by value, and IDs cannot be
default-constructed. Waypoint IDs are unique within one mission; IDs may be reused
in a different mission. Identity does not determine route order.

Waypoint owns a GeoPosition, target speed and a WaypointAction. Existing GeoPosition
validates physical degrees/meters: latitude [-90,90], longitude input [-180,180],
stored longitude [-180,180), with +180 canonicalized to the equivalent -180.
Nonfinite coordinates and negative altitude are rejected. No protocol E7/mm values
or Qt coordinates enter Domain.

Additional centralized software constraints:

| Value | Policy |
| --- | --- |
| Altitude | finite 0–10,000 meters above the same fixed synthetic datum |
| Target speed | finite 0–100 meters/second |
| Action | Pass or Hold only; other enum values rejected |
| Name | 1–80 bytes; not all spaces; no ASCII control bytes or DEL |
| Count | at most 256 waypoints |
| Order | insertion order, no sorting by ID |
| Duplicate IDs | rejected, even when coordinates differ |
| Empty/single-point mission | valid, zero segments and zero route distance |

The altitude/speed bounds accommodate broad synthetic scenarios while limiting
model input; the count bounds memory/UI work. These are not legal limits, aircraft
capability claims, or aerodynamic guarantees. Input is rejected with
std::invalid_argument, never silently clamped. Name size measures bytes, not Unicode
code points; Domain does not interpret or validate Unicode encoding. The demo uses
ASCII and Presentation converts names to QString and displays plain text.

Pass/Hold are definition annotations. Hold has no duration, timer, or execution
behavior. Zero speed is valid for either annotation. No Takeoff/Land/Return command,
payload action or operational mode is inferred.

## Route mathematics

`route_segments` returns the N−1 explicit consecutive legs for N>0, carrying stable
from/to waypoint IDs and distance in meters. `total_route_distance_meters` sums them.
No segment is added from session ORIGIN to WP1 or from the last point to ORIGIN.
Altitude is metadata and does not contribute to horizontal distance.

`surface_distance_meters` uses haversine and atan2 on a sphere with a shared
**6,371,000 m** Earth-radius constant. Synthetic motion uses this same constant;
its numerical value and movement behavior are unchanged. This is an approximation,
not ellipsoidal survey geometry or navigational certification.

The longitude delta uses remainder modulo 360° before trigonometry, giving the short
dateline-crossing arc. The haversine term is bounded to [0,1] to contain floating-point
roundoff before square roots, not to repair invalid input. Exact poles and antipodes
remain finite; near-antipodal distances retain normal haversine approximation limits.

Tests use independently calculated meridional/equatorial arcs, a 0.2° dateline arc,
a high-latitude cosine-law reference and a pole-to-pole πR reference. Numeric
tolerances are explicit. Same-coordinate/altitude-only differences contribute zero.
Independent distance-vector tests disable Catch2's relative tolerance and use only
their stated absolute margins, including a 1 mm near-antipodal margin.

## Application read model and demonstration

MissionReadModel exposes immutable ID/name, ordered WaypointReadRow values and total
distance. Each row carries physical coordinate/altitude/speed, stable waypoint ID,
1-based sequence, PASS/HOLD label and incoming segment distance. WP1's incoming
distance is zero. Calculation occurs once per read-model construction, never on
telemetry ticks.

Mission 1, **Aero Demo Route**, is near the existing simulator's (39,32) synthetic
origin but deliberately starts elsewhere:

| Label | Stable ID | Latitude | Longitude | Altitude m | Speed m/s | Annotation |
| --- | --- | --- | --- | --- | --- | --- |
| WP1 | 101 | 39.001 | 32.000 | 20 | 10 | PASS |
| WP2 | 102 | 39.004 | 32.006 | 40 | 15 | PASS |
| WP3 | 103 | 39.002 | 32.011 | 40 | 15 | PASS |
| WP4 | 104 | 38.997 | 32.009 | 25 | 10 | PASS |
| WP5 | 105 | 38.997 | 32.003 | 20 | 0 | HOLD |

This definition is independent of the simulator's actual trajectory and telemetry
aircraft identity. There is no matching, proximity progress, or command transmission.

## Presentation contract and interactions

MissionViewModel is a read-only QAbstractListModel with summary properties and roles:
waypointId, sequence, geoCoordinate, latitude, longitude, altitude, speed, actionText,
segmentDistanceMeters. Empty model means no mission; a loaded zero-waypoint mission
still hasMission=true. Invalid/foreign/unknown-role queries return invalid QVariant.
The model is flat, noneditable, and does not support row insertion/removal or drag/drop.

C++ `replace` and `clear` are loading boundaries, not slots/invokables or writable
QML properties. Replacement prepares coordinates before model reset, installs all
state before notifications, and invalidates old persistent indexes. Mission change
notifications refresh the route and delegates; live UAV updates do not rebuild them.
At most 256 static waypoint delegates are possible. No per-waypoint timers/network
calls exist. The summary's compact waypoint list can scroll and uses clipped,
plain-text labels; it exposes no editing controls.

The geographic mission MapPolyline follows exactly the mission waypoint order.
Numbered square WP markers and an explicit legend distinguish its light, thin line
from the blue live history trail, without relying solely on color. Qt Location owns
projection. Waypoint IDs use a real-valued QML property to preserve all uint32 values
without signed-int overflow; display sequence is bounded to 256.

Session ORIGIN remains NavigationViewModel's first observed aircraft coordinate.
WP1 remains the first mission point. Neither updates, resets or connects to the
other automatically. With editing disabled, pointer gestures only affect the camera.
With editing enabled, marker clicks select a stable ID; marker dragging still pans.

The initial waiting camera can center on WP1 at zoom 14 when follow is still enabled
and no aircraft position has been observed. First aircraft telemetry retains the
Sprint 5 initial follow zoom of 14. Mission replacement never interrupts a panned
camera or established aircraft tracking. Mission route/summary remain independent
of Waiting/Live/Stale/Stopped. Telemetry recovery/aircraft reset affect only live
navigation state. No mission execution status is shown.

The same reserved OSM copyright band protects mission items as well as live items.
Provider failure remains independent. Automatic tests disable imagery; native OSM
availability is not a prerequisite for mission correctness. Sprint 5's provider and
render-backend limitations still apply.

## Verification

Domain tests cover IDs, coordinates, nonfinite input, bounds, actions, names,
ownership, order, duplicates, empty/single/max counts. Application tests verify
read rows, incoming legs and deterministic demo data. Presentation tests use
QAbstractItemModelTester, boundary/foreign indexes, read-only flags/properties,
replacement/clear, persistent indexes and 256-waypoint correctness.

Boundary regressions explicitly cover 255/256/257 counts, duplicate IDs at capacity,
all ASCII control bytes and DEL, preservation of multibyte name bytes, distance
symmetry, and an independently calculated near-antipodal distance. Replacement
tests cover clear/reload notifications and full uint32 IDs evaluated through QML.

Provider-free map tests inspect actual MapQuickItem markers and MapPolyline paths,
labels, replacement, read-only pointer behavior, independent ORIGIN/trail, and
mission delegate stability during live updates. Existing UDP map tests also retain
the mission across live/stale/recovery/stopped states. Layouts cover 1280×720,
1296×736, 1600×900 and 1920×1080. Production embeds/compiles both new QML components
and is checked from an empty working directory.
An additional provider-free dateline mission checks actual marker projection on
both sides of the dateline and preserves the ordered geographic polyline path.

## Local editing architecture

QML sends intent to MissionEditorViewModel, which calls the Qt-free Application
MissionEditor. Domain Mission reconstruction validates the resulting value, then
Application installs a new immutable MissionReadModel. MissionViewModel remains a
read-only Qt model; it exposes no editing invokables or writable waypoint roles.

MissionEditor owns baseline/current Mission values and the current read snapshot.
The composition root owns it before its borrowed Qt adapter and the QML engine;
destruction occurs in reverse order. There is no shared mutable global state,
repository abstraction, per-waypoint timer, or background editor thread.

`with_waypoint_added/updated/removed/moved` and `with_name` reconstruct Mission
without mutable vector access. Update preserves ID, add appends, remove permits
an empty mission, and move takes a stable ID plus its final zero-based destination.
A same-position move is a successful no-op. Coordinates, altitude, speed, actions,
names, duplicate IDs and the 256 limit retain the Sprint 6 Domain policies.

Candidate validation and read-snapshot allocation finish before current state is
replaced through noexcept moves. Expected failures leave current Mission, snapshot
and dirty state unchanged. Domain ValidationError is a std::invalid_argument
subclass carrying typed metadata; Application maps it to MissionEditError. UI uses
stable error codes and separate readable messages, never raw exception text.
Representation checks for QML fractional/nonfinite IDs or action/index inputs do
not duplicate physical Domain policy. Unexpected programming/allocation errors
are not hidden as user validation errors.

Dirty compares Mission values: ID, name and ordered waypoint values including all
fields. Editing back to baseline clears dirty. Revert restores that exact baseline
and clears selection. Replacing a mission adopts it as the new clean baseline;
subsequent revert restores the replacement. Reset demo installs the original demo
as a new baseline. Closing the app loses unexported local changes; Sprint 8 adds
explicit document import/export, but no auto-save, startup loading, database,
close warning, or general undo history is implemented.

Application allocates the smallest unused positive waypoint ID deterministically.
With at most 256 current points, examining 1..257 always finds a free ID without
incrementing the current maximum. Existing UINT32_MAX IDs therefore cannot overflow
to zero. Removed IDs may be reused. IDs are local definition identity, not aircraft
commands or protocol identifiers.

## Editor and map interaction

EDIT MISSION explicitly enables commands. The compact footer editor scrolls its
name/list/fields/buttons; dirty and inline error text remain visible above the
scroll area. Manual fields use strict Number conversion (blank, comma decimal or
partial numeric text becomes invalid); physical validation belongs to Domain.
PASS/HOLD uses a controlled ComboBox. Remove is explicit and immediate; Revert
restores the baseline. Update fields and Up/Down operate on selected stable ID.
Selection survives reorder, clears on removal/revert/replacement/closing editor,
and does not alter Domain equality.

Add WP on map enters one-shot placement. A visible map prompt describes placement
and cancellation; drag still pans. Map defaults are centralized Application
constants: **40 m altitude, 15 m/s speed, PASS**. These are editor defaults only.
A successful append selects the new point and exits placement. A failed append
shows an error and retains mode for retry/cancel. Marker clicks select only, even
while placement is active, and leave that mode available for an empty-map click.
Beginning a new placement, cancelling it, or a successful edit/no-op clears the
previous error. Revert, replacement and Reset demo also clear errors. Failed edits
retain the error and the selected ID/fields; explicit begin-add clears selection.
Normal clicks and cancelled placement never append. Qt TapHandler.DragThreshold
distinguishes taps from the existing DragHandler rather than custom delta rules.
The placement handler explicitly excludes the map-control area, preventing passive
zoom/recenter button taps from also becoming underlying waypoint placements.

Meaningful successful edits reset MissionViewModel once and refresh map delegates,
route and summaries. Failed/no-op edits do not reset. Persistent indexes invalidate
on reset; stable-ID editor selection deliberately survives. Read route calculation
occurs once per meaningful edit/baseline change, never on telemetry ticks. Metadata
edits rebuild the small read snapshot but keep horizontal distance unchanged.
An identical baseline adoption updates baseline ownership without rebuilding the
current read snapshot. Allocation exhaustion is unreachable for a validated mission:
256 occupied IDs cannot exhaust the 257 candidates or the full uint32 space.
Editing never pans/recenters the camera or changes follow, UAV, ORIGIN, trail or
telemetry state. Telemetry never calls the mission editor or resets its model.

Tests cover immutable edits, exact failure rollback, value round trips, baseline
replacement, route changes, ID gaps/UINT32_MAX, 256/257 capacity, model tester Fatal
mode and notification counts. Provider-free UI tests send actual clicks/drags,
marker clicks and keyboard field input; invalid text must show inline errors.
All four supported desktop sizes retain a scroll path to controls. Production
continues to embed/cache QML separately from the source-loaded test module.

There is no upload, transmission, aircraft control, execution, route optimization
or persistence behind any editing button.

Sprint 8 IMPORT/EXPORT are separate explicit local document operations. Import
adopts a clean baseline only after complete validation and dirty confirmation;
Export writes current without clearing dirty. See [Mission Document V1](MISSION_DOCUMENT.md).

## Compatibility and audit details

Sprint 7's aircraft_state.cpp change is limited to GeoPosition error metadata.
Latitude remains [-90,90], input longitude [-180,180] with +180 canonicalized to
-180, and altitude accepts every finite value >=0 (including values above the
separate Waypoint limit). The finite maximum double in its range check adds no
restriction. ValidationError derives from std::invalid_argument, so existing catch
contracts remain valid. Diagnostic altitude wording changed; diagnostic strings
and exact dynamic exception type are not the UI contract. AircraftState, enum,
attitude, velocity and sensor policies remain unchanged.

Numeric fields use a period decimal separator, optionally surrounding whitespace;
comma decimals and partial numeric strings are rejected. Negative zero is a valid
zero value. NaN, Infinity and overflowing exponent text are rejected by Domain.
No-op update/reorder/rename/identical adoption preserve the cached snapshot and do
not reset the Qt model. Rapid/double-click regressions enforce at most one addition
per one-shot activation. The complete map-control/copyright region remains outside
placement handling.
