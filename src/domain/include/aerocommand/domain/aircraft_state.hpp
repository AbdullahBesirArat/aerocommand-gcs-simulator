#pragma once

#include <aerocommand/domain/vehicle_id.hpp>

#include <cstdint>

namespace aerocommand::domain {

// Finite degrees normalized to [0, 360); throws std::invalid_argument otherwise.
[[nodiscard]] double normalize_degrees(double degrees);

class GeoPosition final {
  public:
    // Altitude is meters above a fixed local datum, with zero as the ground floor.
    // Longitude accepts [-180, 180] and stores [-180, 180), canonicalizing +180 to -180.
    GeoPosition(double latitude_degrees, double longitude_degrees, double altitude_meters);
    [[nodiscard]] double latitude_degrees() const noexcept { return latitude_degrees_; }
    [[nodiscard]] double longitude_degrees() const noexcept { return longitude_degrees_; }
    [[nodiscard]] double altitude_meters() const noexcept { return altitude_meters_; }
    friend bool operator==(const GeoPosition &, const GeoPosition &) = default;

  private:
    double latitude_degrees_;
    double longitude_degrees_;
    double altitude_meters_;
};

class Attitude final {
  public:
    // Roll [-180, 180], pitch [-90, 90]; yaw is normalized to [0, 360).
    Attitude(double roll_degrees, double pitch_degrees, double yaw_degrees);
    [[nodiscard]] double roll_degrees() const noexcept { return roll_degrees_; }
    [[nodiscard]] double pitch_degrees() const noexcept { return pitch_degrees_; }
    [[nodiscard]] double yaw_degrees() const noexcept { return yaw_degrees_; }
    friend bool operator==(const Attitude &, const Attitude &) = default;

  private:
    double roll_degrees_;
    double pitch_degrees_;
    double yaw_degrees_;
};

class Velocity final {
  public:
    // m/s; ground speed >= 0, vertical speed positive upward. Heading clockwise from north.
    Velocity(double ground_speed_mps, double vertical_speed_mps, double heading_degrees);
    [[nodiscard]] double ground_speed_mps() const noexcept { return ground_speed_mps_; }
    [[nodiscard]] double vertical_speed_mps() const noexcept { return vertical_speed_mps_; }
    [[nodiscard]] double heading_degrees() const noexcept { return heading_degrees_; }
    friend bool operator==(const Velocity &, const Velocity &) = default;

  private:
    double ground_speed_mps_;
    double vertical_speed_mps_;
    double heading_degrees_;
};

class Battery final {
  public:
    explicit Battery(double percentage);
    [[nodiscard]] double percentage() const noexcept { return percentage_; }
    // Nonnegative percentage points, not a fraction of the remaining charge.
    [[nodiscard]] Battery discharged(double percentage_points) const;
    friend bool operator==(const Battery &, const Battery &) = default;

  private:
    double percentage_;
};

enum class FlightMode : std::uint8_t { Idle, Climb, Cruise, GentleTurn, Descent, Landed };
enum class SystemStatus : std::uint8_t { Standby, Active, Completed };

// A validated value snapshot. Its components can only be replaced by constructing a new snapshot.
class AircraftState final {
  public:
    AircraftState(VehicleId id, GeoPosition position, Attitude attitude, Velocity velocity,
                  Battery battery, double temperature_celsius, int gps_satellites,
                  FlightMode flight_mode, SystemStatus system_status);

    [[nodiscard]] VehicleId id() const noexcept { return id_; }
    [[nodiscard]] const GeoPosition &position() const noexcept { return position_; }
    [[nodiscard]] const Attitude &attitude() const noexcept { return attitude_; }
    [[nodiscard]] const Velocity &velocity() const noexcept { return velocity_; }
    [[nodiscard]] Battery battery() const noexcept { return battery_; }
    [[nodiscard]] double temperature_celsius() const noexcept { return temperature_celsius_; }
    [[nodiscard]] int gps_satellites() const noexcept { return gps_satellites_; }
    [[nodiscard]] FlightMode flight_mode() const noexcept { return flight_mode_; }
    [[nodiscard]] SystemStatus system_status() const noexcept { return system_status_; }
    friend bool operator==(const AircraftState &, const AircraftState &) = default;

  private:
    VehicleId id_;
    GeoPosition position_;
    Attitude attitude_;
    Velocity velocity_;
    Battery battery_;
    double temperature_celsius_;
    int gps_satellites_;
    FlightMode flight_mode_;
    SystemStatus system_status_;
};

} // namespace aerocommand::domain
