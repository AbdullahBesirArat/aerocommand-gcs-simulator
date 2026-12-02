# Security

AeroCommand is a desktop simulator. It has no real aircraft control or mission upload or execution capability. Treat displayed telemetry as untrusted simulation data.

## UDP telemetry

Ground Control listens on `127.0.0.1:14550` by default. The receiver accepts any successfully decoded packet, without sender authentication, and uses arrival order for the latest state. CRC32 detects accidental corruption. A valid CRC says nothing about who sent the packet or whether it is fresh. Duplicate, reordered, and replayed packets can update the display and its local freshness state. Binding to a non-loopback interface can expose the receiver to other reachable hosts. [Live telemetry architecture](docs/architecture/LIVE_TELEMETRY.md)

## Local mission files

The import path reads bounded, schema-validated JSON as passive data. The adapter checks file metadata before opening or reading it. A concurrent local process with access to the selected path could replace the file between the check and use. This time-of-check to time-of-use (TOCTOU) risk is low in the intended local demo because the user picks the path, reads remain bounded, and imported values only affect the local mission editor. Local path checks do not create an operating-system sandbox. [Mission Document V1](docs/architecture/MISSION_DOCUMENT.md)