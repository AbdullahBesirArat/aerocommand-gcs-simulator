#pragma once

#include <aerocommand/communication/datagram_sink.hpp>
#include <aerocommand/domain/aircraft_state.hpp>

#include <functional>
#include <iosfwd>

namespace aerocommand::application {

// Runs the complete fixed-step demo, printing once per simulated second, including t=0 and t=95.
// The caller owns the stream and supplies the starting state.
// Optional sink is borrowed for this call. Publishes t=0 and each tick (951 datagrams).
// Initial sequence defaults to zero and wraps modulo 2^32; no retries after send failure.
// The optional hook runs after every successful tick, including t=0 and t=95, even without a sink.
void run_simulator_demo(std::ostream &output, domain::VehicleId id, domain::GeoPosition origin,
                        communication::DatagramSink *sink = nullptr,
                        std::uint32_t initial_sequence = 0,
                        const std::function<void()> &after_tick = {});

} // namespace aerocommand::application
