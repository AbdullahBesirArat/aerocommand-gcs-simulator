#include <aerocommand/application/mission_editor.hpp>
#include <aerocommand/domain/validation_error.hpp>
#include <algorithm>
#include <stdexcept>
#include <type_traits>
#include <utility>

namespace aerocommand::application {
namespace {
MissionEditError translate(domain::ValidationErrorCode code) {
    using domain::ValidationErrorCode;
    switch (code) {
    case ValidationErrorCode::InvalidLatitude:
        return MissionEditError::InvalidLatitude;
    case ValidationErrorCode::InvalidLongitude:
        return MissionEditError::InvalidLongitude;
    case ValidationErrorCode::InvalidAltitude:
        return MissionEditError::InvalidAltitude;
    case ValidationErrorCode::InvalidSpeed:
        return MissionEditError::InvalidSpeed;
    case ValidationErrorCode::InvalidAction:
        return MissionEditError::InvalidAction;
    case ValidationErrorCode::InvalidMissionName:
        return MissionEditError::InvalidMissionName;
    case ValidationErrorCode::DuplicateWaypointId:
        return MissionEditError::DuplicateWaypointId;
    case ValidationErrorCode::WaypointLimitReached:
        return MissionEditError::WaypointLimitReached;
    case ValidationErrorCode::WaypointNotFound:
        return MissionEditError::WaypointNotFound;
    case ValidationErrorCode::InvalidMove:
        return MissionEditError::InvalidMove;
    }
    throw std::logic_error{"Unhandled domain validation code"};
}
domain::Waypoint make_waypoint(domain::WaypointId id, WaypointInput input) {
    domain::WaypointAction action;
    switch (input.action) {
    case static_cast<int>(domain::WaypointAction::Pass):
        action = domain::WaypointAction::Pass;
        break;
    case static_cast<int>(domain::WaypointAction::Hold):
        action = domain::WaypointAction::Hold;
        break;
    default:
        throw domain::ValidationError{domain::ValidationErrorCode::InvalidAction,
                                      "Unknown waypoint action"};
    }
    return {id, {input.latitude, input.longitude, input.altitude}, input.speed, action};
}
domain::WaypointId available_id(const domain::Mission &mission) {
    // At most 256 IDs are occupied. One of 1..257 is necessarily free, even if UINT32_MAX exists.
    for (std::uint32_t value = 1; value <= domain::maximum_mission_waypoints + 1; ++value) {
        if (std::none_of(
                mission.waypoints().begin(), mission.waypoints().end(),
                [value](const domain::Waypoint &point) { return point.id().value() == value; })) {
            const auto id = domain::WaypointId::from_value(value);
            if (id.has_value()) {
                return *id;
            }
            throw std::logic_error{"Allocator emitted zero"};
        }
    }
    throw std::logic_error{"Validated mission exceeded allocator bound"};
}
} // namespace

MissionEditor::MissionEditor(domain::Mission baseline)
    : baseline_{std::move(baseline)}, current_{baseline_}, snapshot_{current_} {}

MissionEditResult MissionEditor::commit(domain::Mission candidate) {
    if (candidate == current_) {
        return {};
    }
    MissionReadModel next{candidate}; // All allocations occur before replacing either owned value.
    static_assert(std::is_nothrow_move_assignable_v<domain::Mission>);
    static_assert(std::is_nothrow_move_assignable_v<MissionReadModel>);
    current_ = std::move(candidate);
    snapshot_ = std::move(next);
    return {MissionEditError::None, true};
}
template <class Operation> MissionEditResult MissionEditor::execute(Operation &&operation) {
    try {
        return commit(std::forward<Operation>(operation)());
    } catch (const domain::ValidationError &error) {
        return {translate(error.code()), false};
    }
}
MissionEditResult MissionEditor::add_waypoint(WaypointInput input) {
    return execute(
        [&] { return current_.with_waypoint_added(make_waypoint(available_id(current_), input)); });
}
MissionEditResult MissionEditor::update_waypoint(std::uint32_t value, WaypointInput input) {
    const auto id = domain::WaypointId::from_value(value);
    if (!id) {
        return {MissionEditError::InvalidWaypointId, false};
    }
    return execute([&] { return current_.with_waypoint_updated(make_waypoint(*id, input)); });
}
MissionEditResult MissionEditor::remove_waypoint(std::uint32_t value) {
    const auto id = domain::WaypointId::from_value(value);
    if (!id) {
        return {MissionEditError::InvalidWaypointId, false};
    }
    return execute([&] { return current_.with_waypoint_removed(*id); });
}
// External commands carry a stable ID and a signed final row; both are checked separately.
// NOLINTNEXTLINE(bugprone-easily-swappable-parameters)
MissionEditResult MissionEditor::move_waypoint(std::uint32_t value, int destination) {
    const auto id = domain::WaypointId::from_value(value);
    if (!id) {
        return {MissionEditError::InvalidWaypointId, false};
    }
    if (destination < 0) {
        return {MissionEditError::InvalidMove, false};
    }
    return execute(
        [&] { return current_.with_waypoint_moved(*id, static_cast<std::size_t>(destination)); });
}
MissionEditResult MissionEditor::rename_mission(std::string name) {
    return execute([&] { return current_.with_name(std::move(name)); });
}
MissionEditResult MissionEditor::revert() {
    return execute([&] { return baseline_; });
}
MissionEditResult MissionEditor::replace_baseline(domain::Mission mission) {
    const bool changed = current_ != mission;
    if (!changed) {
        // Adopting the same current value changes only the baseline, not its cached read state.
        baseline_ = std::move(mission);
        return {};
    }
    auto baseline = mission;
    MissionReadModel next{mission};
    current_ = std::move(mission);
    baseline_ = std::move(baseline);
    snapshot_ = std::move(next);
    return {MissionEditError::None, changed};
}
} // namespace aerocommand::application
