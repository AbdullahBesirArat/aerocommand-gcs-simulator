#pragma once
#include <aerocommand/application/mission_read_model.hpp>
#include <cstdint>

namespace aerocommand::application {
enum class MissionEditError : std::uint8_t {
    None,
    InvalidMissionName,
    InvalidWaypointId,
    DuplicateWaypointId,
    InvalidLatitude,
    InvalidLongitude,
    InvalidAltitude,
    InvalidSpeed,
    InvalidAction,
    WaypointNotFound,
    WaypointLimitReached,
    InvalidMove,
    EditingDisabled
};
struct MissionEditResult {
    MissionEditError error{MissionEditError::None};
    bool changed{}; // Current mission value changed; not merely a command received.
    [[nodiscard]] bool success() const noexcept { return error == MissionEditError::None; }
};
struct WaypointInput {
    double latitude;
    double longitude;
    double altitude;
    double speed;
    int action;
};
inline constexpr double default_waypoint_altitude_meters = 40;
inline constexpr double default_waypoint_speed_mps = 15;
inline constexpr int default_waypoint_action = static_cast<int>(domain::WaypointAction::Pass);

class MissionEditor final {
  public:
    explicit MissionEditor(domain::Mission baseline);
    [[nodiscard]] const domain::Mission &current() const noexcept { return current_; }
    [[nodiscard]] const MissionReadModel &snapshot() const noexcept { return snapshot_; }
    [[nodiscard]] bool is_dirty() const { return current_ != baseline_; }
    [[nodiscard]] MissionEditResult add_waypoint(WaypointInput input);
    [[nodiscard]] MissionEditResult update_waypoint(std::uint32_t id, WaypointInput input);
    [[nodiscard]] MissionEditResult remove_waypoint(std::uint32_t id);
    [[nodiscard]] MissionEditResult move_waypoint(std::uint32_t id, int destination);
    [[nodiscard]] MissionEditResult rename_mission(std::string name);
    [[nodiscard]] MissionEditResult revert();
    // A supplied, already validated definition becomes the new clean baseline.
    [[nodiscard]] MissionEditResult replace_baseline(domain::Mission mission);

  private:
    [[nodiscard]] MissionEditResult commit(domain::Mission candidate);
    template <class Operation> MissionEditResult execute(Operation &&operation);
    domain::Mission baseline_;
    domain::Mission current_;
    MissionReadModel snapshot_;
};
} // namespace aerocommand::application
