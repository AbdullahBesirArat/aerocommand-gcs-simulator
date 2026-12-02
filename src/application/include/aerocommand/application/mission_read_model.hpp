#pragma once
#include <aerocommand/domain/mission.hpp>
#include <cstdint>
#include <string>
#include <vector>

namespace aerocommand::application {
struct WaypointReadRow {
    std::uint32_t id;
    std::uint32_t sequence; // 1-based display order, independent of stable identity.
    double latitude_degrees;
    double longitude_degrees;
    double altitude_meters;
    double target_speed_mps;
    std::string action_text;
    double segment_distance_meters; // Incoming leg, zero for the first waypoint.
};

// Value-owned immutable read snapshot; only constructible from a validated mission.
class MissionReadModel final {
  public:
    explicit MissionReadModel(const domain::Mission &mission);
    [[nodiscard]] std::uint32_t mission_id() const noexcept { return mission_id_; }
    [[nodiscard]] const std::string &name() const noexcept { return name_; }
    [[nodiscard]] const std::vector<WaypointReadRow> &waypoints() const noexcept {
        return waypoints_;
    }
    [[nodiscard]] double total_distance_meters() const noexcept { return total_distance_meters_; }

  private:
    std::uint32_t mission_id_;
    std::string name_;
    std::vector<WaypointReadRow> waypoints_;
    double total_distance_meters_{};
};
// Fixed route definition only, never linked to simulator execution or commands.
[[nodiscard]] MissionReadModel demonstration_mission();
[[nodiscard]] domain::Mission demonstration_mission_definition();
} // namespace aerocommand::application
