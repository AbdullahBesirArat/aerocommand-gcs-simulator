# AeroCommand Telemetry Protocol V1

## Scope and versioning

Sprint 2 transmits synthetic AircraftState snapshots as one IPv4 UDP datagram per
packet. Domain objects are never transmitted as raw memory. Telemetry is Qt-free
and socket-free; Communication transports bytes without understanding the packet.

**V1 is immutable once committed.** Incompatible field, unit, enum, validation,
or layout changes require a new version. Unknown versions and message types fail;
there is no implicit negotiation or reinterpretation.

## Exact wire layout

All multibyte fields use **big-endian** network order. Signed integers use two's
complement. No packing, padding, host layout, or floating-point representation is
part of the format. Total size is exactly **68 bytes**: header 28, payload 36,
CRC trailer 4. CRC is not counted in either length field.

| Offset | Bytes | Field | Representation and accepted values |
| ---: | ---: | --- | --- |
| 0 | 4 | Magic | ASCII `ACMD`: `41 43 4D 44` |
| 4 | 1 | Version | u8: 1 |
| 5 | 1 | Message type | u8: Telemetry = 1 |
| 6 | 2 | Header length | u16: 28 |
| 8 | 2 | Payload length | u16: 36 |
| 10 | 2 | Flags | u16: 0 |
| 12 | 4 | Sequence | u32: 0..4294967295 |
| 16 | 8 | Simulation time | u64 microseconds: 0..18446744073709551615 |
| 24 | 4 | Aircraft ID | u32: 1..4294967295; zero invalid |
| 28 | 4 | Latitude | i32 degrees × 10000000: -900000000..900000000 |
| 32 | 4 | Longitude | i32 degrees × 10000000: -1800000000..1799999999 |
| 36 | 4 | Altitude | i32 mm above the simulator's zero datum: 0..2147483647 |
| 40 | 4 | Ground speed | u32 mm/s: 0..4294967295 |
| 44 | 4 | Vertical speed | i32 mm/s, positive up: -2147483648..2147483647 |
| 48 | 2 | Heading | u16 degrees × 100: 0..35999, clockwise from north |
| 50 | 2 | Roll | i16 degrees × 100: -18000..18000 |
| 52 | 2 | Pitch | i16 degrees × 100: -9000..9000 |
| 54 | 2 | Yaw | u16 degrees × 100: 0..35999 |
| 56 | 2 | Battery | u16 permille: 0..1000 (100% = 1000) |
| 58 | 2 | Temperature | i16 Celsius × 100: -27315..32767 |
| 60 | 1 | GPS satellite count | u8: 0..255 |
| 61 | 1 | Flight mode | u8: explicit enum below |
| 62 | 1 | System status | u8: explicit enum below |
| 63 | 1 | Reserved | u8: 0 |
| 64 | 4 | CRC | u32 CRC-32/IEEE over bytes 0..63 |

Altitude, attitude, temperature, and nonzero identity checks preserve the current
Domain meaning. Wire GPS accepts the entire u8 range; the synthetic Domain model
currently produces only 0..64. A decoded packet is a validated protocol object,
not a constructed AircraftState. No reverse Domain mapper is needed this sprint.

## Stable enums

| Flight mode | Wire value |
| --- | ---: |
| Idle | 0 |
| Climb | 1 |
| Cruise | 2 |
| GentleTurn | 3 |
| Descent | 4 |
| Landed | 5 |

| System status | Wire value |
| --- | ---: |
| Standby | 0 |
| Active | 1 |
| Completed | 2 |

These assignments are explicit in the protocol enums. Mapping uses switches over
Domain enumerators, not casts of Domain ordinal values. Unknown values fail.
The numeric assignments are immutable in V1. Inbound bytes become these protocol
enums and are validated for membership before a packet is returned; they are never
cast to Domain enums. This sprint has no packet-to-Domain conversion. In particular,
wire GPS counts 65..255 must not be passed blindly to the synthetic Domain's 0..64
constructor in future receiving code.
V1 does not impose cross-field mode/status or kinematic consistency rules.

## Mapping and quantization

`map_state` maps Domain measurements to integer protocol values. The convenience
encoder overload accepts AircraftState and metadata and invokes this mapper;
the packet overload validates already quantized values. Neither changes Domain.

Round to nearest integer, with exact ties away from zero. Check the rounded result
for finiteness and integer representability **before conversion**. Unrepresentable
measurements raise `std::out_of_range`; they never silently truncate or saturate.
Other invalid inputs raise `std::invalid_argument`.

Maximum rounding error is half a wire unit (apart from floating-point arithmetic):
5e-8 degrees for coordinates, 0.0005 m or m/s, 0.005 degrees for angles,
0.05 percentage points for battery, and 0.005 Celsius. Circular differences apply
at longitude and angle boundaries. Longitude rounding to +180 degrees becomes
-180 degrees; rounded heading/yaw 36000 becomes zero. Decoder requires canonical
values and rejects noncanonical wire values instead of normalizing them.

Examples: 41.015137 degrees becomes 410151370; 82.5% becomes 825;
46.25 Celsius becomes 4625. Negative signed fields are explicitly encoded as
two's-complement bits and written byte by byte.

## Sequence and simulation time

The simulator starts sequence at zero and increments once per generated packet,
wrapping modulo 2^32. The application API permits another starting value; the CLI
uses zero. There are no retransmissions, deduplication, reordering, packet-loss
estimates, or link-quality calculations. An unsuccessful send propagates an error
and stops the demo; generated sequence numbers are not retried.

Time is unsigned simulated microseconds, never Unix or wall-clock time. The
initial packet is time 0, the next is 100000, and the last is 95000000. The fixed
100 ms Domain step gives exact integer conversions. All 951 states, including
both endpoints, are published. A packet decoder does not require time or sequence
to increase: UDP may reorder packets, and a new run restarts both values.

## CRC

CRC-32/IEEE (CRC-32/ISO-HDLC) uses polynomial 0x04C11DB7, implemented with reflected
polynomial **0xEDB88320**, least-significant-bit-first shifts, initial register
**0xFFFFFFFF**, reflected input/output convention, and final XOR **0xFFFFFFFF**.
No additional reflection is applied after the reflected loop. Cover exactly bytes
0 through 63. Write the result big-endian at 64..67; exclude that trailer from
its own calculation. The ASCII check vector `123456789` yields **0xCBF43926**;
the empty buffer yields zero. There is no CRC library dependency.

## Decoder and error behavior

Input is an untrusted byte span. Check exact total size before any indexing; then
validate magic, version, type, lengths, flags, reserved byte, and CRC. Read numeric
fields with explicit big-endian helpers and validate their ranges and enums before
returning a value. Reject all malformed packets with `std::invalid_argument`.
Never allocate from embedded lengths, cast input memory to a struct, or read beyond
the span. Both the encoder and decoder validate protocol objects.

## UDP and simulator usage

```sh
./build/dev/apps/simulator/simulator
./build/dev/apps/simulator/simulator --udp 127.0.0.1 14550
```

Append `.exe` on Windows. Normal console output remains unchanged. UDP mode adds
one datagram per simulated state, runs **unpaced**, and exits after the finite
simulation. Receivers should bind before launch. A successful send means local
socket submission, not confirmed delivery. An unpaced burst can overflow queues.
No manual real-time mode, telemetry UI, or persistent receiver service is included.

`UdpSender` resolves an IPv4 host once and sends one byte span per datagram.
`UdpReceiver` binds a numeric IPv4 address; zero port selects an ephemeral port.
It accepts caller capacity 1..65507 and timeout 0..60000 ms. `select` provides a
bounded wait; the socket is nonblocking to prevent a readiness race from hanging.
Oversized datagrams are consumed and rejected with `std::length_error`, including
Windows WSAEMSGSIZE. Empty datagrams are valid transport data but invalid telemetry.
Transport timeout and OS failures raise descriptive `std::runtime_error` with
operation and OS error code where available. Endpoint/argument errors are explicit.
Hostname resolution follows OS resolver timing; it has no custom deadline.

Sockets are noncopyable RAII owners, with platform details held by a unique-owned
private implementation. Each Windows socket owner has its own balanced
WSAStartup/WSACleanup lifetime; no mutable singleton manages Winsock. Socket closure
precedes runtime cleanup even on constructor failure. Instances require a single
caller; concurrent operations on the same object are not supported. Windows is the
verified platform; the POSIX branch is provided but not Linux-executed.

The platform behavior follows Microsoft's [recvfrom documentation](https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-recvfrom)
and [WSAStartup lifetime contract](https://learn.microsoft.com/en-us/windows/win32/api/winsock/nf-winsock-wsastartup).

## Security and limits

CRC detects corruption; **it provides no authentication or security**. An attacker
can rewrite a packet and recompute its CRC. No encryption, authentication, replay
protection, reliable delivery, aircraft-control capability, or flight-safety
guarantee is provided. UDP is best-effort and may drop, duplicate, or reorder packets.

## Verification

Catch2 covers the standard CRC vector, an independently generated complete golden
packet (Python struct/zlib), integer endianness including negative fields,
quantization and overflow, coordinates/angles, every truncated size, semantic and
structural corruption with recomputed CRC, and every single-bit corruption across
all 68 bytes. Application tests check all 951 states, sequence wrap, exact simulated
timestamps, unchanged console output, and propagated send failures.

Loopback tests bind ephemeral ports before sending, compare bytes and decoded
values, preserve empty/binary datagram boundaries, reject oversized input, exercise
timeouts and invalid endpoints, and verify socket lifetime isolation. No tests use
sleeps. Receive waits are bounded and CTest gives each integration case 10 seconds.

### Initial Sprint 2 implementation verification (historical, Windows, 2026-10-02)

Started from clean `98e76c1`. Fresh Ninja Debug directories `build/sprint2-full`
and `build/sprint2-core` were configured with the existing `dev` and `core` presets
using `-B`. Local compiler/Qt overrides were supplied on the command line; no
machine-specific paths were added to CMake or presets. The pinned Catch2 3.8.1
source already available in ignored build storage was reused; objects were rebuilt.

| Check | Result |
| --- | --- |
| Full configure/build | PASS: Qt 6.8.3, matching MinGW GCC 13.1 |
| Full CTest | PASS: 48/48 (40 unit, 6 integration, 2 system) |
| Qt-free configure/build | PASS: GCC 15.2 |
| Core CTest | PASS: 47/47 (40 unit, 6 integration, 1 system) |
| Original Sprint 0/1 cases | All 28 full / 27 core retained and passing |
| New Sprint 2 cases | 11 protocol, 3 application, 6 UDP |
| Normal simulator | Exit 0; 100 lines including 96 snapshots |
| UDP simulator CLI | 951/951 packets received on an ephemeral loopback port |
| Independent receiver checks | Python stdlib checked header, size, CRC, sequence, time, ID, terminal state; stdout unchanged |
| Invalid CLI input | Eight malformed option/host/port cases rejected with nonzero exits |
| clang-format | PASS: all 24 owned C++ files |
| clang-tidy | PASS: all 15 owned translation units; exit 0 under documented configuration |
| QML lint | PASS; QML unchanged |
| Architecture | Domain, presentation, Infrastructure unchanged; 14 non-presentation units Qt-free |
| Link boundaries | Domain/Telemetry/Application tests do not link ws2_32 |
| Repository hygiene | Whitespace check passes; no generated artifacts tracked or local user paths added |

Verification commands after configuring the appropriate compiler environment:

```sh
cmake --build build/sprint2-full --parallel 6
ctest --test-dir build/sprint2-full --output-on-failure --output-junit sprint2-tests.xml
cmake --build build/sprint2-core --parallel 6
ctest --test-dir build/sprint2-core --output-on-failure --output-junit sprint2-tests.xml
cmake --build build/sprint2-full --target format-check ground-control_qmllint
git diff --check
```

clang-tidy used the full compilation database and explicit MinGW target/system
include paths, as described in the developer guide. Its exit 0 does not mean no
third-party diagnostics were generated: non-user diagnostics and documented
suppressions remain. Two intentional unknown-enum encoder tests received local,
explained analyzer exceptions, matching the existing Domain negative tests. No
production check was disabled. The first build caught a missing Catch2 matcher
include in a new test; it was corrected. Review added a Winsock version check and
centralized protocol constants. Both builds/tests and affected lint/CLI checks
were rerun successfully after corrections. Optional Vulkan headers remain absent,
without affecting configure/build/QML checks. Linux and MSVC were not executed.

The independent CLI receiver bound before process launch, used a bounded socket
timeout and enlarged receive queue, and recomputed CRC with Python zlib. This
successful localhost burst is not a guarantee of delivery under network load.

### Final Sprint 2 protocol/network audit

The audit retained the production implementation and wire format. Corrections
strengthened verification without adding another feature or changing Domain:

- The fixed golden packet is also checked against independent physical Domain
  inputs, so the same reference detects scaling errors as well as layout/endian
  errors. Python struct/zlib independently reproduced all 68 fixed bytes and CRC
  0x8A53B255; production helpers were not used to construct the reference.
- Each structural/semantic mutation already repaired its CRC. Tests now assert
  that the stored CRC is correct and that rejection reports the targeted malformed
  field, keeping these checks distinct from deliberate CRC corruption.
- Added cases for Domain identity mapping at 1 and UINT32_MAX and accepted numeric
  limits. VehicleId itself stores uint32; there is no larger Domain ID to truncate.
- Sequence wrap now explicitly checks 0xFFFFFFFE, 0xFFFFFFFF, 0, 1. Publishing tests
  explicitly check initial/final sequence, representative timestamps, and terminal
  mode/status in addition to the existing all-951-state comparison.
- Oversized 69-, 70-, and 512-byte datagrams now begin with a valid 68-byte packet.
  The receiver must reject them rather than decode a truncated prefix, then receive
  the next complete packet. The lifetime test repeats construction, bind release,
  teardown, and constructor failures eight times while other sockets remain active.
- A new CHECK_FALSE triggered a Catch2 internal enum analyzer diagnostic. Expressing
  the same assertion with CHECK(!...) resolved it without adding any suppression.

Fresh full/core directories were confirmed absent before configuration. Catch2 was
rebuilt from the previously verified pinned source; no compiled artifacts were reused.
Final results after corrections:

| Check | Final audit result |
| --- | --- |
| Full clean configure/build | PASS: Qt 6.8.3, matching GCC 13.1; no compiler warnings/errors |
| Full tests | 50/50 PASS: 42 unit, 6 integration, 2 system; none skipped/disabled |
| Core clean configure/build | PASS: GCC 15.2; no compiler warnings/errors |
| Core tests | 49/49 PASS: 42 unit, 6 integration, 1 system; none skipped/disabled |
| Sprint 0/1 regressions | All retained and passing |
| Protocol cases | 13; two added during this audit |
| Independent CLI receiver | 951 packets, no extra packet; sequence 0..950, simulated time 0..95000000 us |
| Independent packet checks | Size, all structural fields, zlib CRC, ID, coordinate bounds, altitude, speeds, angles, battery, temperature, GPS, mode/status against profile equations |
| Terminal packet | Landed=5, Completed=2; altitude and both speeds zero |
| Console regression | Exit 0; 100 lines; UDP stdout identical to normal stdout |
| CLI failures | 13 malformed option/host/port/extra-argument cases correctly rejected |
| clang-format / qmllint | PASS; 24 owned C++ files / unchanged QML |
| clang-tidy | PASS: all 15 owned translation units, exit 0 under existing configuration |
| Architecture | Domain, presentation, Infrastructure unchanged; 14 non-presentation units Qt-free; no Winsock linkage in Domain/Telemetry/Application test binaries |
| POSIX | Static review found no obvious defect; structurally implemented, not Linux-executed |
| Git file inventory | 10 new + 13 modified = 23; zero deleted/renamed; no staged files |

The fresh directories are `build/sprint2-audit-full` and `build/sprint2-audit-core`.
Configure with the dev/core presets and `-B`, supplying local kit/compiler overrides
only via the shell. Run the build/test/lint commands above using these directories.
Ignored build storage contains configure/build/test/analysis logs, JUnit results,
the independent golden reference result, and the independent CLI verification script
and results. The CLI receiver uses no production decoder, no sleeps, and a total
10-second receive deadline. Static-analysis framework/system diagnostic counts remain
suppressed under the existing documented configuration; exit 0 is not a claim of
zero total diagnostics. No commit or Sprint 3 work was performed during the audit.
