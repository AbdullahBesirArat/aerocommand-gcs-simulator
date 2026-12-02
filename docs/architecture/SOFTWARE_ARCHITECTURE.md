# Software architecture — Sprints 0–8

## Scope and decisions

AeroCommand is a C++20/Qt 6/QML desktop project with CMake targets defining
its architectural boundaries. Sprint 0 established compilation, UI startup,
testing, and development tooling. Sprint 1 adds only a Qt-free synthetic UAV
simulator. Sprint 2 adds a versioned telemetry codec and UDP publishing.
Sprint 3 adds background receiving, thread-safe latest state, freshness detection,
and a minimal Qt/QML live monitor.
Sprint 7 adds explicit local mission editing through a Qt-free MissionEditor.
MissionEditorViewModel sends intent; Domain immutable reconstruction validates it;
MissionReadModel/MissionViewModel return read-only state. Baseline/current ownership,
value-derived dirty state and strong failure safety are described in [MISSION.md](MISSION.md).
Telemetry, communication, Protocol V1, simulator and NavigationViewModel remain unchanged.

Sprint 8 adds a Qt-free Infrastructure mission document codec and a separate
QtCore safe local file adapter. Presentation coordinates file dialogs, confirmation
and status, then adopts validated Domain values through the existing MissionEditor.
Domain/Application remain unchanged and know nothing about JSON or files. See
[MISSION_DOCUMENT.md](MISSION_DOCUMENT.md) for the passive data trust boundary.

## Dependency direction

| Layer | Location / target | Allowed dependencies |
| --- | --- | --- |
| Presentation | `apps/ground-control`, `ui`; `ground-control` | Application, Qt, LocalMissionFile; Udp only in composition root |
| Application | `src/application`; `AeroCommand::Application` | Domain, Telemetry, Communication contract |
| Protocol | `src/telemetry`; `AeroCommand::Telemetry` | Domain, standard library |
| Byte contract | `src/communication`; `AeroCommand::Communication` | Standard library |
| UDP adapter | `src/communication`; `AeroCommand::Udp` | Communication, platform sockets |
| Domain | `src/domain`; `AeroCommand::Domain` | C++ standard library |
| Infrastructure | `src/infrastructure`; `AeroCommand::Infrastructure` | Application and Domain |
| Mission codec | `src/infrastructure`; `AeroCommand::MissionDocument` | Domain, private pinned nlohmann/json |
| Local file adapter | `src/infrastructure`; `AeroCommand::LocalMissionFile` | MissionDocument, QtCore (full build only) |
| Console entry point | `apps/simulator`; `simulator` | Application, Udp |

Domain has no Qt includes, Qt linkage, event loop, or QObject inheritance. Its
public C++20 requirement and include directory are propagated by its CMake target.
The separate `core` preset never calls `find_package(Qt6)` and runs the same domain
and application tests plus the console startup test.

Presentation calls application use cases. When an actual use case needs an
external capability, define the smallest meaningful port in Application (or Domain
only if it is genuinely a domain concept). An Infrastructure adapter implements
that port. A composition root in the executable will construct the adapter and
inject it into the use case. Thus runtime calls can reach infrastructure while
source dependencies still point inward. Application must never include or link
Infrastructure. The optional simulator publisher borrows a Communication
`DatagramSink`; the
composition root owns a `UdpSender` implementing it. Application never links Udp
or includes platform headers. The separate Udp target is the concrete adapter;
Infrastructure now supplies mission document and local file adapters separately.

Domain and Application are now static libraries with real implementations and
unchanged public aliases. The foundation Infrastructure `INTERFACE` target stays
available; real mission codec/file implementations have separate scoped static
targets. The concrete UDP adapter retains its own Udp target in Communication.

These are build-level boundaries, not a complete automated architecture linter.
Review future includes and linkage; the Qt-free build protects the domain from
accidental reliance on Qt being installed.

## Domain foundation

`VehicleId` holds a `std::uint32_t` and reserves zero as invalid/unassigned. Its
factory returns `std::optional<VehicleId>`, preventing construction of invalid
values. It supports value equality and constexpr use without allocation or global
state. It is an internal identity decision, not MAVLink or any future protocol's
address range. Protocol adapters must map explicitly if such features are added.

Sprint 1 adds validated position, attitude, velocity, battery, and aircraft-state
value types. `DemoFlight` owns its current snapshot, origin, and an integer
millisecond counter. It advances only when the caller requests a fixed 100 ms
step. Application code owns the flight by value, runs the finite demonstration,
and writes snapshots to a caller-owned stream. Domain knows nothing about output.
See [simulator architecture](SIMULATOR.md) for the model and validation rules.

## Ownership and lifecycle

The presentation entry point owns `QGuiApplication` and `QQmlApplicationEngine`
on the stack. Destruction is automatic, with the engine destroyed before the
application. Qt owns the QML object tree. The `QQuickWindow*` used by the smoke test
is a borrowed pointer and is not deleted or wrapped in an owning smart pointer.
Ground Control uses the GUI-thread poll timer as the lifetime context for its
render verification connection and verification timeout.
There are no application singletons, service locators, shared mutable globals,
manual `new`/`delete`, or unnecessary ownership wrappers.

The simulation path also uses value ownership and no owning pointers. It needs
no abstract simulator interface: there is one deterministic implementation and
no need to replace the deterministic flight implementation. Optional publishing
uses a borrowed sink pointer, with null selecting console-only operation. The
UDP adapter hides its platform implementation behind unique ownership; sockets
and per-owner Winsock lifetime are RAII-managed without shared mutable state.
Domain contains no filesystem, network,
sleep, randomness, or wall-clock calls. Standard-library output buffering occurs
only in Application.

## Reserved directories

`communication` now contains the byte contract and UDP adapter; `telemetry` contains
protocol values, mapping, CRC, and codecs. Neither leaks networking into Domain.
`navigation`, `video`, and `persistence` remain reserved. `ui/maps` now contains
presentation-only geographic components; database
directories and `docker` contain no implementation or services. The simulator
executable composes the Qt-free demonstration; business rules remain in Domain.

## Verification boundaries

Catch2 checks identity validity, model invariants, motion, deterministic stepping,
profile transitions, completion, and application output. Original identity and
startup tests are retained. CTest also runs the console startup and a QML startup
test. QML success requires a visible root window and a rendered frame; timeout,
missing imports, or missing root produce nonzero exit. The automated test uses
offscreen software rendering so it can run without a desktop compositor. A native
desktop launch is separately required to verify the platform window path.

Qt remains required by the default build. The Qt-free preset is explicitly named
and cannot silently substitute for full validation. No packaging, deployment,
hardware access is claimed. Windows UDP loopback is
verified separately; the POSIX transport branch is not Linux-executed.

## Sprint 2 boundaries

Telemetry depends on Domain solely to map validated snapshots; no reverse dependency
exists. It has no sockets or Qt. Wire enums have explicit stable assignments.
Communication has no telemetry dependency and only handles byte datagrams.
`ws2_32` is scoped privately to Udp on Windows; Domain, Telemetry, and application
unit tests do not link Winsock. The simulator links both application and adapter.

Application retains deterministic time authority in DemoFlight, converts elapsed
milliseconds to microseconds, generates one packet per state, and increments a u32
sequence. No wall-clock pacing was added. Encoding or send errors propagate to the
composition root for a diagnostic and nonzero exit. UDP delivery is not acknowledged.

See [Telemetry Protocol V1](../protocols/TELEMETRY_PROTOCOL.md) for the immutable
layout, exact units, quantization, validation rules, transport API, and security limits.

## Sprint 3 boundaries

The composition root injects an owned byte-oriented `DatagramSource` into the
Qt-free Application live service. The service owns one bounded-receive jthread and
mutex-protected latest state. A GUI-thread timer copies snapshots into read-only
Qt properties at 10 Hz. Domain and V1 protocol stay unchanged. Qt never crosses
into the receive worker, and platform sockets never cross into Application.
See [live telemetry](LIVE_TELEMETRY.md) for lifecycle, freshness, errors, and limits.

## Sprint 4 presentation boundary

Main binds physical ViewModel scalars into reusable QML instruments with narrow
contracts. Shared immutable QML theme tokens hold style only. Display transforms,
scales and formatting remain in Presentation; no lower-layer or ViewModel changes
are needed. The Qt-free core target graph and protocol remain unchanged.
The full build adds rendered component and UDP-to-QML verification using Catch2
and existing Qt Quick dependencies. See [HMI design](HMI.md).

## Sprint 5 presentation boundary

NavigationViewModel consumes completed physical presentation values at the existing
GUI refresh rate. Qt Positioning coordinates, session origin and the bounded display
trail never enter lower layers. Qt Location renders OSM imagery under an independent
items-overlay map. Offline tests instantiate only the overlay; map-provider state
never affects telemetry freshness. Qt Location/Positioning linkage is scoped to
Ground Control and presentation tests. See [Navigation design](NAVIGATION.md).

## Sprint 6 mission boundary

Mission/Waypoint invariants and route calculations belong to Domain. Application
builds a value-owned immutable MissionReadModel and a deterministic demonstration
snapshot. MissionViewModel is a GUI-thread read-only QAbstractListModel; it exposes
physical values and converts coordinates for the map. No mission service/repository
or infrastructure adapter is needed for one local in-memory editor.
Mission route and numbered markers are independent of live NavigationViewModel,
telemetry freshness, aircraft identity, and session ORIGIN. No upload, execution or
aircraft control exists. Local editing uses a separate MissionEditorViewModel;
it never grants QML mutable Domain access. See [Mission design](MISSION.md).
