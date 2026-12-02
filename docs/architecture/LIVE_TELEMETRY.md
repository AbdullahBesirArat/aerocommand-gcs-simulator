# Live telemetry — Sprint 3

Sprint 3 introduced Ground Control's live monitor for untrusted 68-byte Telemetry
V1 datagrams. Ground Control is simulation-only.

## Dependency and receive flow

```text
ground-control -> Application -> Telemetry -> Domain
               -> Udp -> Communication contracts
Application -> Communication contracts, standard C++20 threads
Qt/QML ViewModel -> Application (copied read model)
```

`DatagramSource` is a byte-oriented receive port needed both for UDP injection and
deterministic worker tests. `UdpReceiver` implements it; it never decodes telemetry.
The executable constructs the concrete adapter and transfers exclusive ownership
to `LiveTelemetryService`. Application links neither Qt nor Winsock.

One `std::jthread` calls bounded receive, then the existing V1 decoder, then stores
the latest valid packet and local receipt time. Decoding occurs outside the state
mutex. A mutex protects packet, receipt time, counters, stopped status, and error
as one coherent state. Readers receive value copies, never references into storage.
The state contains no history or queue and allocates no storage based on wire lengths.

Arrival order is authoritative. Sequence wrap from UINT32_MAX to zero is accepted;
reordering, sender identity changes, and duplicate packets are not filtered. Counters
are local observations, not delivery guarantees or link-quality estimates.
Arrival 99 therefore replaces arrival 100; duplicates also count as valid arrivals.
Valid and invalid counters are unsigned u64 values; theoretical overflow wraps.

## Freshness

Freshness uses `std::chrono::steady_clock`, independently of the simulator's u64
microsecond timestamp. The initial stale threshold is one second; the service
constructor accepts any positive millisecond threshold.

| State | Meaning |
| --- | --- |
| Waiting | No valid telemetry has been received |
| Live | Age of last valid receipt is below the threshold |
| Stale | Age is at least the threshold; last valid values remain visible |
| Stopped | Explicit stop or unrecoverable receive failure |

Malformed input does not renew freshness. A new valid arrival recovers Stale to
Live. Pure state ingestion and snapshot calculation take explicit time points,
so unit tests exercise exact boundaries without waiting a real second.
A snapshot time preceding its latest receipt has zero effective age (Live). This
also handles a concurrent publication newer than the reader's sampled time. The
stored receipt time is unchanged; simulation timestamps never influence freshness.

## Ownership and shutdown

The composition root owns service, ViewModel, QML engine, and polling timer.
The service owns source, protected state, and worker. Worker is declared last and
joined before state/source destruction. No detached thread or Qt object is owned
by the worker. Lifecycle calls run on the owning thread; snapshot reads are safe
concurrently. Construction starts once; stop is idempotent; restart is unsupported.
There is no separate start API or constructed-but-not-started service state.
Consequently start twice, stop before start, and restart are unavailable operations.
Constructor failure unwinds already-owned members without leaving a live worker.
Stopping Waiting, Live, or Stale joins and yields Stopped; destruction performs
the same stop if needed. A fatal failure publishes Stopped/error before worker exit;
a later explicit stop joins it and retains that diagnostic.

Receives use a 100 ms timeout. Stop requests cancellation, joins, and marks the
state Stopped. Normal shutdown latency is bounded by that receive timeout plus
scheduling/processing overhead, not a hard real-time guarantee. The source
contract must honor its timeout. Sockets are destroyed only after the join.
Ground Control stops explicitly after the event loop; RAII also covers early exits.

## Presentation

A GUI-thread QTimer polls at 100 ms and passes a copied snapshot to
`TelemetryViewModel::refresh`. Only this GUI path changes QObject properties;
thread affinity is asserted in debug builds. Every telemetry property is read-only
with a separate NOTIFY signal, emitted only when its value changes.

The ViewModel converts E7 coordinates to degrees, millimetres to metres, mm/s to
m/s, centidegrees to degrees, permille battery to percent, and simulation
microseconds to seconds. It maps enum labels. QML only formats those physical
values. Cards show metadata, position/motion, attitude, and system measurements;
missing telemetry shows dashes and Stale retains the latest measurements.
Simulation time is a binary64 seconds display value, not an exact arbitrary u64
microsecond API. Large timestamps may lose subsecond precision. Aircraft ID and
sequence use quint32 and are exactly representable in QML's JavaScript numbers.
Counters use quint64 in C++; arbitrary values above 2^53 must not be treated as
exact JavaScript numbers. The current monitor does not display counters.

Polling intentionally coalesces a rapid burst into the latest snapshot; it does
not render each datagram. The timer is the callback lifetime context and is
stopped when the event loop ends. Timer/context destruction precedes captured
locals, engine, ViewModel, and service destruction. The engine destroys its QML
tree before the C++ ViewModel leaves scope; the exposed pointer is borrowed.

## Endpoint and errors

`ground-control` defaults to IPv4 loopback `127.0.0.1:14550`.
`--listen ADDRESS PORT` accepts numeric IPv4 and ports 0..65535; zero selects an
OS-assigned port printed at startup. Parsing rejects missing, nonnumeric,
out-of-range, duplicate, and extra arguments without a CLI dependency.

Expected `ReceiveTimeout` is distinct from malformed telemetry and is not counted
as invalid. Oversized datagrams, CRC/validation failures, and unsupported protocol
values increment invalid count without replacing data or stopping the worker.
Other receive exceptions stop the service with an observable error. Bind/address/
initialization errors leave an open Stopped UI with a diagnostic; process shutdown
returns nonzero. Malformed packets are counted without per-packet log spam.
Presentation error text is limited to 512 QString code units and rendered as
plain text. Network bytes are never copied into that text. The full transport
diagnostic remains in the application read model for logging.

`--smoke-test` verifies a rendered frame without requiring telemetry.
`--verify-telemetry` is a bounded diagnostic mode: it requires observed Waiting,
Live, and Stale, checks state/altitude/sequence/simulation-time bindings on rendered
Live and Stale frames, then closes the window and exits. Smoke mode also checks
initial state and plain-text error bindings. Both report measured receiver shutdown.
Both have a ten-second watchdog and cannot be combined. Normal launch stays open.
Sprint 4 extends rendered checks to every instrument input, availability flag and
telemetry state badge; the receiving pipeline is unchanged.

## Verification and limitations

Catch2 covers state boundaries, invalid input recovery, sequence wrap, receive
timeouts/fatal failures, repeated stop, blocked-worker destruction, physical unit
conversion, enum labels, and change notifications. A controlled localhost system
test publishes three known simulator states and one corrupted packet, asserting
intermediate and terminal decoded snapshots. It does not assume retention of 951
unpaced datagrams. The actual executable diagnostic demonstrates rendered
Waiting -> Live -> Stale separately from this core-compatible system test.

UDP is best-effort, unauthenticated, and unencrypted; CRC detects errors only.
The simulator remains unpaced: 95 seconds of simulated flight can arrive in one
short burst, followed by Stale. The receiver keeps one snapshot and has no replay
store, packet ordering or deduplication policy, automatic restart, or link scoring.
Linux execution remains to be verified. The cockpit displays instruments and a
bounded map trail, and includes a local mission editor with explicit file import
and export. [HMI](HMI.md) · [Navigation](NAVIGATION.md) · [Mission files](MISSION_DOCUMENT.md)
