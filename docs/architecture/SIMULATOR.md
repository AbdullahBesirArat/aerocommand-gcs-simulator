# Deterministic UAV simulator — Sprint 1

## Ownership and dependency direction

`apps/simulator/main.cpp` supplies identity and origin, calls
`application::run_simulator_demo`, and handles output/exception failure. It contains
no flight rules. The application owns a `domain::DemoFlight` by value and writes
snapshots into a caller-owned `std::ostream`. It prints one record per simulated
second. `DemoFlight` owns its origin, current `AircraftState`, and elapsed duration.

Domain and Application are compiled libraries. Domain uses standard C++20 only:
no Qt, sockets, filesystem, wall clock, console output, sleeps, or random generator.
The Sprint 1 simulator needed no infrastructure adapter. The simulation model
uses value ownership.

`DemoFlight` stays in Domain because it implements a pure deterministic evolution
rule for aircraft state. It owns no runner, output, scheduler, or external adapter.
Application already owns the execution loop and presentation of results; moving
the profile there would not correct a dependency problem.

Sprint 1 implemented the validated domain model and deterministic demonstration
flight. Sprint 2 added optional unpaced UDP publishing through Application and
Communication. Ground Control now receives and displays that telemetry and has a
map overlay. Local mission files use explicit import and export. [Live telemetry](LIVE_TELEMETRY.md) · [Navigation](NAVIGATION.md) · [Mission files](MISSION_DOCUMENT.md)

Planned features include telemetry persistence, alerts, recorded telemetry replay,
and video.

## State and measurement contracts

| Concept | Representation and invariant |
| --- | --- |
| Aircraft identity | Existing `VehicleId`, nonzero uint32; no duplicate `AircraftId` wrapper |
| `GeoPosition` | Finite latitude [-90, 90] degrees; longitude accepts [-180, 180] and stores [-180, 180); finite altitude >= 0 meters |
| `Attitude` | Finite roll [-180, 180], pitch [-90, 90], yaw [0, 360), all degrees |
| `Velocity` | Finite ground speed >= 0 m/s; finite vertical speed in m/s, positive upward; heading [0, 360) degrees |
| `Battery` | Finite percentage [0, 100]; discharge takes nonnegative percentage points and saturates at zero |
| Temperature | Finite Celsius, not below -273.15 |
| GPS satellites | Integer [0, 64], a synthetic receiver limit; demo always uses 12 |
| `FlightMode` | Idle, Climb, Cruise, GentleTurn, Descent, Landed |
| `SystemStatus` | Standby, Active, Completed |
| `AircraftState` | Validated value snapshot containing all of the above; equality compares every component |

The grouped value types provide validation and prevent freely editing components
into invalid states. Temperature and satellite count stay simple scalars inside the
validated snapshot; individual wrapper classes would add little here. The identity
factory retains its optional return from Sprint 0. Other invalid construction or
motion input throws `std::invalid_argument`. Unknown enum values are rejected.
The snapshot validates measurements and enum membership, not general aerodynamic
or cross-field physical consistency. The demonstration maintains its own mode/status
and attitude/motion relationships.

Heading is clockwise from north: 0 north, 90 east, 180 south, 270 west. Yaw follows
heading; positive roll represents a right bank and positive pitch a nose-up attitude.
All finite heading/yaw inputs normalize into [0, 360); negative zero canonicalizes
to zero. Longitude inputs accept both endpoints but +180 is always stored as -180,
including initial and stationary positions. Moving positions use the same convention.

Altitude is relative to a fixed, flat local datum with a zero-meter floor. It is
**not** terrain-aware AGL, GPS ellipsoid height, or mean sea level. The caller may
start at a nonzero datum-relative altitude; the demo lands at that starting height.
The default executable starts at latitude 39, longitude 32, altitude 0 with ID 1.

## Simulation clock

`DemoFlight::step()` advances exactly `std::chrono::milliseconds{100}`. Elapsed time
is an integer duration, never accumulated floating-point seconds. Ten calls mean
one simulated second. Every profile transition lies on this tick grid. The 95-second
demo needs exactly 950 steps; subsequent calls are no-ops, preserving elapsed time
and the terminal snapshot. No time-provider interface is necessary for this model.

The low-level motion function accepts a finite nonnegative `duration<double>` so
its kinematics can be tested independently. Zero duration is an exact no-op;
negative/non-finite durations and arithmetic overflow are rejected. The flight
profile itself always uses 100 ms and exposes no arbitrary-duration stepping.

The same initial values and sequence of steps yield identical states within the
same build/runtime. Tests compare every snapshot across independent instances.
Bitwise equality across different CPUs, math libraries, or compiler floating-point
options is not promised. There is no uncontrolled randomness or real-time pacing.

## Demonstration profile

Intervals are left-closed, right-open. The state at a boundary reports the new
mode and its commanded velocity; that velocity applies to the next interval.

| Simulated time | Mode | Ground speed | Vertical speed | Heading / status |
| --- | --- | --- | --- | --- |
| 0–5 s | Idle | 0 m/s | 0 m/s | 90 degrees / Standby |
| 5–25 s | Climb | 12 m/s | +2 m/s | 90 degrees / Active |
| 25–55 s | Cruise | 20 m/s | 0 m/s | 90 degrees / Active |
| 55–75 s | GentleTurn | 20 m/s | 0 m/s | +3 degrees/s, 90 to 150 / Active |
| 75–95 s | Descent | 12 m/s | -2 m/s | 150 degrees / Active |
| 95 s onward | Landed | 0 m/s | 0 m/s | 150 degrees / Completed |

The aircraft climbs 40 m above its initial height and returns to that height.
Pitch is `atan2(vertical speed, ground speed)`, about +/-9.46 degrees during climb
and descent. Turn roll is an illustrative `atan(speed * angular turn rate / g)`,
about 6.10 degrees, using g = 9.80665 m/s². Roll is zero otherwise; yaw follows
heading. These are scripted visual cues, not aerodynamic predictions.

Battery decreases by 0.005 percentage points/s while idle and 0.04 while airborne,
ending at approximately 96.375%. Temperature is the smooth synthetic function
`22 + 4*(1-exp(-t/30)) + 0.5*sin(t/10)` Celsius, with t in seconds. GPS stays at 12.
Battery and sensors stop updating after completion. There is no battery-driven
emergency mode because this bounded profile never depletes its battery.

## Motion approximation

Horizontal motion uses a spherical direct-geodesic step with radius R = 6,371,000 m.
With radians internally, latitude phi, longitude lambda, heading theta, and arc
delta = ground_speed * dt / R, form a unit position vector p and local unit north
and east vectors n and e:

```text
p = (cos(phi)*cos(lambda), cos(phi)*sin(lambda), sin(phi))
n = (-sin(phi)*cos(lambda), -sin(phi)*sin(lambda), cos(phi))
e = (-sin(lambda), cos(lambda), 0)
p_next = p*cos(delta) + (n*cos(theta) + e*sin(theta))*sin(delta)
phi_next = atan2(p_next.z, hypot(p_next.x, p_next.y))
lambda_next = atan2(p_next.y, p_next.x)
altitude_next = max(0, altitude + vertical_speed*dt)
```

The implementation expands this small vector calculation into scalar arithmetic.
This avoids both division by cos(latitude) and the loss of short-step polar
precision caused by asin of a value almost equal to +/-1. There is no subtraction
of nearly equal cosines to determine longitude. atan2 returns longitude in
[-180, 180]; `GeoPosition` canonicalizes the positive endpoint.

At an exact pole, compass bearing needs a convention: the supplied longitude
defines the reference meridian, equivalent to approaching the pole along it.
This is a coordinate convention, not a physically unique compass north at the
pole. The vector conversion is described in the author's
[spherical geodesy reference](https://www.movable-type.co.uk/scripts/latlong-vectors.html);
the polar bearing convention is also described by
[GeographicLib](https://geographiclib.sourceforge.io/2009-03/geodesic.html).
No geodesy library is added. Altitude does not alter the chosen radius.

Each 100 ms turn interval uses its midpoint heading (maximum half-step difference
0.15 degrees). Repeated steps reapply the scripted compass course; this is not an
exact continuous curved trajectory. Landing snaps only the remaining altitude
roundoff to the initial height. The demo does not return to its starting latitude
and longitude.

## Limits and tests

This is a single-aircraft deterministic demonstration, not a flight dynamics
simulator. Speed and attitude commands change abruptly at phase boundaries.
There is no acceleration, lift, drag, wind, terrain, navigation controller, sensor
noise, payload, or failure scenario in the flight model. Temperature and battery are simple
illustrations, not calibrated hardware models. Console formatting allocates a
small output buffer in Application; the normal Domain stepping path allocates no
heap storage. Exceptions may allocate on rejected inputs.

Tests cover coordinate endpoints and invalid values, angle normalization,
battery saturation, invalid sensor/enum data, cardinal distance, vertical motion,
dateline crossing and canonicalization, submeter polar displacement and meridian
direction, zero/invalid timesteps, overflow, every profile boundary, actual turn
displacement, per-tick determinism, instance independence, terminal behavior,
altitude offsets, every output timestamp/field, and caller stream formatting.
All tests advance time manually and use no sleeps.

Sprint 0 tests remain intact. Sprint 1 added the Qt-free flight model and console
demo. Linux/MSVC still require
execution on those toolchains before their support can be called verified.

## Verification on 2026-10-02

Verified on Windows using the existing Sprint 0 tools: CMake 4.1.0, Ninja 1.13.1,
Qt 6.8.3 / MinGW 13.1 for the full build, and standalone MinGW GCC 15.2 for the
Qt-free build. Final audit verification used newly created `build/audit-full` and
`build/audit-core` directories. No CMake caches, objects, or binaries were reused.
Only the existing pinned Catch2 source trees were supplied through
`FETCHCONTENT_SOURCE_DIR_CATCH2`; Catch2 itself was rebuilt in each audit directory.

| Check | Result |
| --- | --- |
| `cmake --preset dev -B build/audit-full`, build all targets, CTest in that directory | Passed; 28/28 tests |
| `cmake --preset core -B build/audit-core`, build all targets, CTest in that directory | Passed; 27/27 tests |
| Existing Sprint 0 tests | All retained and passing |
| Sprint 1 unit/application cases | Original 21 retained, plus 2 audit regressions; all 23 pass |
| Simulator executable | Exit 0; 96 state records from t=0 through t=95 |
| clang-format 23.1.2 | Passed on all 17 owned C++ headers/sources |
| Qt qmllint | Passed for the unchanged foundation screen |
| clang-tidy 22.1.8 | Passed on all 11 owned translation units with project/test headers |
| Boundary audit | All 10 core/application/console/test compile commands use C++20 without Qt |
| Git audit | No generated files tracked or staged; Sprint 1 left uncommitted |

The first compilation exposed a test constant named `nan` that collided with the
C math function; it was renamed. Static analysis led to explicit optional checks
at identity-construction sites and fixed enum underlying types. The developer
guide documents local constructor-order exceptions and intentional invalid-enum
test exceptions; no global check was disabled. External-header diagnostic counts
are not claimed to be zero. The known optional Vulkan-header warning remains
non-blocking, as in Sprint 0.

Final CTest JUnit reports, simulator output, and static-analysis output are saved
under ignored `build/audit-full/` and `build/audit-core/` paths. The static analysis used the
generated compile database and explicit MinGW system include paths as described
in the developer guide and Sprint 0 verification record, with the expanded set of
owned source files. No Linux, MSVC, hardware, or aerodynamic-accuracy validation
is implied by these results.

### Final code-level audit corrections

- Canonicalized the accepted +180-degree longitude endpoint to -180 at construction,
  so initial, stationary, and moving positions have one representation.
- Replaced the cancellation-prone trigonometric destination calculation with the
  equivalent vector form above. A regression first reproduced a 90-degree longitude
  error on a 0.1 m southward step near the south pole. The corrected implementation
  passes strict submeter polar latitude/direction and pole-crossing checks.
- Disabled Catch2's default relative tolerance where a precise absolute coordinate
  tolerance is intended. `.margin()` alone does not disable the relative check.
- Added an independent local-plane turn-displacement oracle, bounded stepping loops
  in tests, exact elapsed-time checks for all 950 ticks, mode/status coherence checks,
  and validation of every printed timestamp and required field.
- Narrowed the `AircraftState` parameter-order suppression to its signature only.
  The three conventional tuple-constructor exceptions and two intentional invalid-enum
  test exceptions remain justified and local. No global check was disabled.

The original finiteness-only polar test is retained alongside the stronger test.
Pre-correction failures and post-correction results are recorded locally in
`build/core/final-audit-regressions-before.log` and
`build/core/final-audit-regressions-after.log`. Architecture and ownership did not
need redesign; Domain remains free of Qt, output, filesystem, networking, and
wall-clock dependencies. No Sprint 2 functionality or commit was created.

## Sprint 2 publishing extension

The preceding Sprint 1 verification record is historical. Sprint 1 was subsequently
committed as `98e76c1`. The current application optionally accepts a borrowed byte sink,
emits the initial state and every tick (951 packets), and retains the same 96 console
snapshots. `--udp HOST PORT` composes the concrete UDP adapter in main. Domain has
not changed. Sequence begins at zero; simulated microseconds advance by 100000.
No sleeps, real-time pacing, receiving UI, or Sprint 3 features were added.
See [Telemetry Protocol V1](../protocols/TELEMETRY_PROTOCOL.md).
