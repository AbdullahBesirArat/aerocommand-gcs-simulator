#pragma once

#include <aerocommand/domain/aircraft_state.hpp>
#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace aerocommand::domain {
class MissionId final {
  public:
    [[nodiscard]] static constexpr std::optional<MissionId>
    from_value(std::uint32_t value) noexcept {
        return value == 0 ? std::nullopt : std::optional<MissionId>{MissionId{value}};
    }
    [[nodiscard]] constexpr std::uint32_t value() const noexcept { return value_; }
    friend constexpr auto operator<=>(MissionId, MissionId) noexcept = default;

  private:
    explicit constexpr MissionId(std::uint32_t value) noexcept : value_{value} {}
    std::uint32_t value_;
};

class WaypointId final {
  public:
    [[nodiscard]] static constexpr std::optional<WaypointId>
    from_value(std::uint32_t value) noexcept {
        return value == 0 ? std::nullopt : std::optional<WaypointId>{WaypointId{value}};
    }
    [[nodiscard]] constexpr std::uint32_t value() const noexcept { return value_; }
    friend constexpr auto operator<=>(WaypointId, WaypointId) noexcept = default;

  private:
    explicit constexpr WaypointId(std::uint32_t value) noexcept : value_{value} {}
    std::uint32_t value_;
};

// Definition annotations only: no execution, hold duration, or aircraft commands.
enum class WaypointAction : std::uint8_t { Pass, Hold };
inline constexpr double maximum_waypoint_altitude_meters = 10000.0;
inline constexpr double maximum_waypoint_speed_mps = 100.0;
inline constexpr std::size_t maximum_mission_waypoints = 256;
inline constexpr std::size_t maximum_mission_name_bytes = 80;

class Waypoint final {
  public:
    Waypoint(WaypointId id, GeoPosition position, double target_speed_mps, WaypointAction action);
    [[nodiscard]] WaypointId id() const noexcept { return id_; }
    [[nodiscard]] const GeoPosition &position() const noexcept { return position_; }
    [[nodiscard]] double target_speed_mps() const noexcept { return target_speed_mps_; }
    [[nodiscard]] WaypointAction action() const noexcept { return action_; }
    friend bool operator==(const Waypoint &, const Waypoint &) = default;

  private:
    WaypointId id_;
    GeoPosition position_;
    double target_speed_mps_;
    WaypointAction action_;
};

class Mission final {
  public:
    // Empty/single-point missions are valid. Name length is bytes, not Unicode code points.
    Mission(MissionId id, std::string name, std::vector<Waypoint> waypoints);
    [[nodiscard]] MissionId id() const noexcept { return id_; }
    [[nodiscard]] const std::string &name() const noexcept { return name_; }
    [[nodiscard]] const std::vector<Waypoint> &waypoints() const noexcept { return waypoints_; }
    [[nodiscard]] Mission with_waypoint_added(Waypoint waypoint) const;
    [[nodiscard]] Mission with_waypoint_updated(Waypoint waypoint) const;
    [[nodiscard]] Mission with_waypoint_removed(WaypointId id) const;
    // Destination is the final zero-based row. Same-position moves are successful no-ops.
    [[nodiscard]] Mission with_waypoint_moved(WaypointId id, std::size_t destination) const;
    [[nodiscard]] Mission with_name(std::string name) const;
    friend bool operator==(const Mission &, const Mission &) = default;

  private:
    MissionId id_;
    std::string name_;
    std::vector<Waypoint> waypoints_;
};
} // namespace aerocommand::domain
