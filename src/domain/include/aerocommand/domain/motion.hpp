#pragma once

#include <aerocommand/domain/aircraft_state.hpp>

#include <chrono>

namespace aerocommand::domain {

// Constant commanded speed/heading over dt on a sphere of radius 6,371,000 m.
// dt must be finite and nonnegative. Altitude stops at the zero-meter datum floor.
[[nodiscard]] GeoPosition advance_position(const GeoPosition &position, const Velocity &velocity,
                                           std::chrono::duration<double> dt);

} // namespace aerocommand::domain
