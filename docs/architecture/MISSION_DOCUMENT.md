# AeroCommand Mission Document V1 — Sprint 8

## Passive local data boundary

`.acmission.json` is a local mission definition, never an aircraft command or an
execution plan. Import cannot execute code, follow URLs, read referenced files,
change telemetry/map settings, upload, or start a flight. Every field is required;
unknown fields are rejected rather than preserved as extension data. No database,
autosave, startup loading, cloud, import/export history, or schema migration exists.

## Exact V1 schema

```json
{
  "format": "AeroCommandMission",
  "schemaVersion": 1,
  "mission": {
    "id": 1,
    "name": "Survey Route",
    "waypoints": [
      {
        "id": 101,
        "latitudeDeg": 39.0,
        "longitudeDeg": 32.0,
        "altitudeM": 40.0,
        "targetSpeedMps": 15.0,
        "action": "pass"
      }
    ]
  }
}
```

Root keys are exactly format/schemaVersion/mission; mission keys are exactly
id/name/waypoints; waypoint keys are exactly those shown. The marker is exact and
case-sensitive. Version must be an unsigned JSON integer with value 1; floating
`1.0`, strings, booleans and negative representations fail. Other integer versions
are unsupported. Future formats need a deliberate new decoder/migration policy.

IDs are unsigned JSON integers in 1..UINT32_MAX, never floats/strings/booleans.
Latitude/longitude are JSON numbers in degrees; altitude is meters above the
synthetic zero datum; target speed is m/s. Action is exactly lowercase `pass` or
`hold`, with no duration or execution meaning. Names are valid UTF-8 and retain
Domain's 1–80 **byte** limit, nonblank/no ASCII controls or DEL policy. There are
0..256 ordered waypoints with unique IDs; empty missions are valid. No imported
field receives editor defaults.

Structural checks produce an internal V1 DTO, then real MissionId, WaypointId,
GeoPosition, Waypoint and Mission values. Domain constructors/factories retain
final authority over bounds, names, duplicate IDs and capacity. Domain accepts
longitude +180 and stores -180; export emits the canonical stored value.

## Codec and dependency

`AeroCommand::MissionDocument` is a Qt-free Infrastructure library. Its public
API accepts a validated Mission or bounded UTF-8 text and returns value/error
variants. JSON types/DTOs are private; Domain and Application include neither Qt
nor JSON. nlohmann/json **3.11.3** is found exactly or fetched from its versioned
release tag with a pinned SHA-256. Linkage is PRIVATE to the codec; there are no
global include directories or second JSON libraries. TLS verification remains on.

Raw bytes are size-checked and UTF-8 validated using the library's strict encoder.
The strict parser permits no comments or trailing commas. A callback tracks keys
per object and rejects duplicates, including escaped-equivalent keys. It aborts
at parser depth 8 instead of building deeply nested arbitrary input. Schema
validation then rejects incorrect shape, missing/unknown fields and incorrect
types. Parser exception strings are never used as user messages.
Error ordering is byte limit, raw UTF-8, parser/depth/duplicate checks, root marker
and version, V1 field shape/types, then Domain validation. A well-formed future
integer version reports UnsupportedSchemaVersion before checking its mission shape.

Output is deterministic ordered JSON: root/mission/waypoint key order matches the
example, two-space indentation, UTF-8, LF, one final newline. Doubles use the
library's locale-independent roundtrip representation, without coordinate
rounding. Array order is preserved. There are no timestamps, paths or randomness.

## File adapter and bounds

`AeroCommand::LocalMissionFile` is a separate QtCore Infrastructure target, absent
from the Qt-free core build. All callers supply native local paths; Presentation
accepts absolute `file:` URLs only and rejects hosts/network shares, remote
schemes, queries, fragments, relative and empty URLs. Qt resource paths are rejected
by both Presentation and the file adapter, including `file::/...` URLs that Qt
otherwise considers local and absolute. Documents cannot supply paths.

The shared **256 KiB** limit is a document safety bound, not an aircraft limit.
Import checks regular-file status/size and reads at most limit+1 bytes; growth
after the size check still cannot cause an unbounded read. Missing, unreadable,
directory, oversized and invalid files produce structured errors. This is not
a hardened operating-system sandbox against concurrent malicious path replacement.
Symbolic links to regular local files are accepted using Qt's normal target
resolution; dangling links and links to directories fail. Local URL checks are
not a filesystem sandbox and cannot identify a network-mounted drive or hostile
link replacement. The document itself never specifies a link or secondary path.

Export encodes completely before opening QSaveFile. Direct-write fallback is
explicitly disabled. Complete-write checking and commit replace the destination;
write failure cancels the temporary file. Normal replacement and deterministic
failure cases are tested. The adapter does not knowingly truncate the previous
file on failure. QSaveFile provides safe replacement on supported local file
systems; this is not a promise of power-loss durability or network-filesystem
transactionality. No invasive crash/fault hooks exist.

## Import/export use cases and UX

MissionDocumentViewModel coordinates local synchronous operations on the GUI
thread. Files are bounded and no network operation is requested. Busy and pending
confirmation guards reject duplicate commands. Qt Quick FileDialogs supply open
and save pickers; cancellation changes no mission state. IMPORT/EXPORT controls
and readable status live in the existing scrolling editor. Errors are mapped
from codes; QML parses no JSON and status is plain text.
The save dialog supplies `.acmission.json` when the selected filename has no
suffix; an explicit suffix is retained. Direct controller/store calls use the
exact supplied path without renaming. The schema marker, not the extension,
determines validity. Normal platform overwrite confirmation remains enabled.
Destroying the editor cancels any pending import confirmation without adoption;
its recreated controls have fresh dialog objects and signal connections.

A selected import file is fully read/parsed/validated before editor adoption.
Dirty state requires explicit Cancel or Import Anyway. Cancel and confirmed
invalid import retain current/baseline/dirty/snapshot/selection/placement and route.
Successful import adopts current and baseline together, clears dirty/selection,
cancels placement and clears stale editor errors. Later Revert returns to that
imported baseline. Application's candidate read snapshot is allocated before its
noexcept commit; Presentation cancellation now follows successful adoption.

Export writes **CURRENT**, even when dirty. It never adopts a baseline or clears
dirty, selection or placement. Export followed by explicit import adopts the
exported value as a new clean baseline. Only explicitly exported files survive
application closure. Neither operation changes UAV, ORIGIN, trail, follow, zoom,
provider or telemetry freshness; Waiting/Live/Stale/Stopped are all supported.

## Errors and verification

MissionDocumentError distinguishes path/read/write, size, UTF-8/JSON, duplicate
key, root/format, required/unknown/type, unsupported version, invalid Mission,
capacity and depth failures. Unexpected allocation/programming errors propagate;
they are not disguised as invalid user documents.

Tests cover exact golden bytes, repeated/path-independent exports, empty/demo/
maximum missions, full-width IDs, UTF-8, dateline and high-precision doubles,
locale independence, malformed/schema/key failures, bounded file reads, safe
replacement, dirty confirmation, failure preservation, export/reimport, model
tester Fatal mode, dialogs, resolutions, telemetry/navigation separation and UDP.
Use fresh full/core builds and keep runtime evidence under ignored build/.

Known limits: no migrations, repair, comments, extension bag, import preview,
close warning, directory scanning, background I/O, power-loss simulation, or
guarantee against concurrent hostile filesystem mutation. Future versions must
define compatibility deliberately; version 2 is never silently treated as V1.
