#include <aerocommand/domain/aircraft_state.hpp>
#include <aerocommand/domain/validation_error.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>

namespace aerocommand::domain {
namespace {
void require_finite(double value, const char *message) {
    if (!std::isfinite(value)) {
        throw std::invalid_argument{message};
    }
}

void require_range(double value, double minimum, double maximum, const char *message) {
    require_finite(value, message);
    if (value < minimum || value > maximum) {
        throw std::invalid_argument{message};
    }
}
void require_geographic_range(double value, double minimum, double maximum, const char *message,
                              ValidationErrorCode code) {
    try {
        require_range(value, minimum, maximum, message);
    } catch (const std::invalid_argument &) {
        throw ValidationError{code, message};
    }
}
} // namespace

double normalize_degrees(double degrees) {
    require_finite(degrees, "Angle must be finite");
    double normalized = std::fmod(degrees, 360.0);
    if (normalized < 0.0) {
        normalized += 360.0;
    }
    // Addition can round an extremely small negative angle to exactly 360.
    return normalized == 0.0 || normalized >= 360.0 ? 0.0 : normalized;
}

// Conventional latitude/longitude/altitude order; each component is validated below.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
GeoPosition::GeoPosition(double latitude_degrees, double longitude_degrees, double altitude_meters)
    : latitude_degrees_{latitude_degrees}, longitude_degrees_{longitude_degrees},
      altitude_meters_{altitude_meters} {
    require_geographic_range(latitude_degrees, -90.0, 90.0, "Latitude must be in [-90, 90] degrees",
                             ValidationErrorCode::InvalidLatitude);
    require_geographic_range(longitude_degrees, -180.0, 180.0,
                             "Longitude must be in [-180, 180] degrees",
                             ValidationErrorCode::InvalidLongitude);
    // Both input endpoints name the same meridian; store one representation even when stationary.
    if (longitude_degrees_ == 180.0) {
        longitude_degrees_ = -180.0;
    }
    require_geographic_range(altitude_meters, 0.0, std::numeric_limits<double>::max(),
                             "Altitude must be finite and above the zero-meter datum floor",
                             ValidationErrorCode::InvalidAltitude);
}

// Conventional roll/pitch/yaw order; separate scalar wrappers would duplicate this value type.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
Attitude::Attitude(double roll_degrees, double pitch_degrees, double yaw_degrees)
    : roll_degrees_{roll_degrees}, pitch_degrees_{pitch_degrees},
      yaw_degrees_{normalize_degrees(yaw_degrees)} {
    require_range(roll_degrees, -180.0, 180.0, "Roll must be in [-180, 180] degrees");
    require_range(pitch_degrees, -90.0, 90.0, "Pitch must be in [-90, 90] degrees");
}

// Speed components and heading form one validated value; units are explicit in the API.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
Velocity::Velocity(double ground_speed_mps, double vertical_speed_mps, double heading_degrees)
    : ground_speed_mps_{ground_speed_mps}, vertical_speed_mps_{vertical_speed_mps},
      heading_degrees_{normalize_degrees(heading_degrees)} {
    require_finite(ground_speed_mps, "Ground speed must be finite");
    require_finite(vertical_speed_mps, "Vertical speed must be finite");
    if (ground_speed_mps < 0.0) {
        throw std::invalid_argument{"Ground speed cannot be negative"};
    }
}

Battery::Battery(double percentage) : percentage_{percentage} {
    require_range(percentage, 0.0, 100.0, "Battery must be in [0, 100] percent");
}

Battery Battery::discharged(double percentage_points) const {
    require_finite(percentage_points, "Discharge must be finite");
    if (percentage_points < 0.0) {
        throw std::invalid_argument{"Discharge cannot be negative"};
    }
    return Battery{std::max(0.0, percentage_ - percentage_points)};
}

// Temperature and satellite count remain scalars, with checks below, rather than one-field
// wrappers.
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
AircraftState::AircraftState(VehicleId id, GeoPosition position, Attitude attitude,
                             Velocity velocity, Battery battery, double temperature_celsius,
                             int gps_satellites, FlightMode flight_mode, SystemStatus system_status)
    // NOLINTEND(bugprone-easily-swappable-parameters)
    : id_{id}, position_{position}, attitude_{attitude}, velocity_{velocity}, battery_{battery},
      temperature_celsius_{temperature_celsius}, gps_satellites_{gps_satellites},
      flight_mode_{flight_mode}, system_status_{system_status} {
    require_finite(temperature_celsius, "Temperature must be finite");
    if (temperature_celsius < -273.15) {
        throw std::invalid_argument{"Temperature cannot be below absolute zero"};
    }
    if (gps_satellites < 0 || gps_satellites > 64) {
        throw std::invalid_argument{"Synthetic GPS satellite count must be in [0, 64]"};
    }
    switch (flight_mode) {
    case FlightMode::Idle:
    case FlightMode::Climb:
    case FlightMode::Cruise:
    case FlightMode::GentleTurn:
    case FlightMode::Descent:
    case FlightMode::Landed:
        break;
    default:
        throw std::invalid_argument{"Unknown flight mode"};
    }
    switch (system_status) {
    case SystemStatus::Standby:
    case SystemStatus::Active:
    case SystemStatus::Completed:
        break;
    default:
        throw std::invalid_argument{"Unknown system status"};
    }
}

} // namespace aerocommand::domain
