#include <aerocommand/domain/demo_flight.hpp>
#include <aerocommand/domain/motion.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace aerocommand::domain {
namespace {
struct ProfileSample {
    FlightMode mode;
    Velocity velocity;
    Attitude attitude;
    SystemStatus status;
};

ProfileSample profile_at(std::chrono::milliseconds elapsed) {
    const double seconds = std::chrono::duration<double>{elapsed}.count();
    const double heading = 90.0 + 3.0 * std::clamp(seconds - 55.0, 0.0, 20.0);
    FlightMode mode = FlightMode::Idle;
    SystemStatus status = SystemStatus::Active;
    double ground_speed = 0.0;
    double vertical_speed = 0.0;
    double roll = 0.0;
    if (seconds < 5.0) {
        status = SystemStatus::Standby;
    } else if (seconds < 25.0) {
        mode = FlightMode::Climb;
        ground_speed = 12.0;
        vertical_speed = 2.0;
    } else if (seconds < 55.0) {
        mode = FlightMode::Cruise;
        ground_speed = 20.0;
    } else if (seconds < 75.0) {
        mode = FlightMode::GentleTurn;
        ground_speed = 20.0;
        // Illustrative coordinated bank: atan(speed * turn-rate / gravity).
        roll = std::atan(ground_speed * (3.0 * std::numbers::pi / 180.0) / 9.80665) * 180.0 /
               std::numbers::pi;
    } else if (seconds < 95.0) {
        mode = FlightMode::Descent;
        ground_speed = 12.0;
        vertical_speed = -2.0;
    } else {
        mode = FlightMode::Landed;
        status = SystemStatus::Completed;
    }
    const double pitch = ground_speed == 0.0
                             ? 0.0
                             : std::atan2(vertical_speed, ground_speed) * 180.0 / std::numbers::pi;
    return {mode, Velocity{ground_speed, vertical_speed, heading}, Attitude{roll, pitch, heading},
            status};
}
} // namespace

DemoFlight::DemoFlight(VehicleId id, GeoPosition origin)
    : origin_{origin},
      state_{id,   origin, Attitude{0.0, 0.0, 90.0}, Velocity{0.0, 0.0, 90.0}, Battery{100.0},
             22.0, 12,     FlightMode::Idle,         SystemStatus::Standby} {}

void DemoFlight::step() {
    if (completed()) {
        return;
    }
    // All profile boundaries align with ticks. Midpoint heading approximates each turn interval.
    const auto during = profile_at(elapsed_ + timestep / 2);
    const auto next_elapsed = elapsed_ + timestep;
    const auto after = profile_at(next_elapsed);
    const auto moved = advance_position(state_.position(), during.velocity, timestep);
    const double altitude = next_elapsed == duration
                                ? origin_.altitude_meters()
                                : std::max(origin_.altitude_meters(), moved.altitude_meters());
    const GeoPosition next_position{moved.latitude_degrees(), moved.longitude_degrees(), altitude};
    const double discharge_rate = during.mode == FlightMode::Idle ? 0.005 : 0.04;
    const double dt_seconds = std::chrono::duration<double>{timestep}.count();
    const double seconds = std::chrono::duration<double>{next_elapsed}.count();
    const double temperature =
        22.0 + 4.0 * (1.0 - std::exp(-seconds / 30.0)) + 0.5 * std::sin(seconds / 10.0);
    // Construct first so that a validation failure cannot partially advance the flight.
    const AircraftState next{state_.id(),
                             next_position,
                             after.attitude,
                             after.velocity,
                             state_.battery().discharged(discharge_rate * dt_seconds),
                             temperature,
                             12,
                             after.mode,
                             after.status};
    state_ = next;
    elapsed_ = next_elapsed;
}

} // namespace aerocommand::domain
