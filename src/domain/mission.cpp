#include <aerocommand/domain/mission.hpp>
#include <aerocommand/domain/validation_error.hpp>
#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <unordered_set>
#include <utility>

namespace aerocommand::domain {
Waypoint::Waypoint(WaypointId id, GeoPosition position, double target_speed_mps,
                   WaypointAction action)
    : id_{id}, position_{position}, target_speed_mps_{target_speed_mps}, action_{action} {
    if (position.altitude_meters() > maximum_waypoint_altitude_meters) {
        throw ValidationError{ValidationErrorCode::InvalidAltitude,
                              "Waypoint altitude exceeds the synthetic 10000 m limit"};
    }
    if (!std::isfinite(target_speed_mps) || target_speed_mps < 0 ||
        target_speed_mps > maximum_waypoint_speed_mps) {
        throw ValidationError{ValidationErrorCode::InvalidSpeed,
                              "Waypoint speed must be finite and in [0, 100] m/s"};
    }
    switch (action) {
    case WaypointAction::Pass:
    case WaypointAction::Hold:
        break;
    default:
        throw ValidationError{ValidationErrorCode::InvalidAction, "Unknown waypoint action"};
    }
}

Mission::Mission(MissionId id, std::string name, std::vector<Waypoint> waypoints)
    : id_{id}, name_{std::move(name)}, waypoints_{std::move(waypoints)} {
    if (name_.empty() || name_.size() > maximum_mission_name_bytes ||
        std::any_of(name_.begin(), name_.end(),
                    [](unsigned char character) { return character < 32 || character == 127; }) ||
        std::all_of(name_.begin(), name_.end(), [](char character) { return character == ' '; })) {
        throw ValidationError{
            ValidationErrorCode::InvalidMissionName,
            "Mission name requires 1..80 bytes, nonblank, without ASCII controls"};
    }
    if (waypoints_.size() > maximum_mission_waypoints) {
        throw ValidationError{ValidationErrorCode::WaypointLimitReached,
                              "Mission exceeds 256 waypoints"};
    }
    std::unordered_set<std::uint32_t> ids;
    for (const auto &waypoint : waypoints_) {
        if (!ids.insert(waypoint.id().value()).second) {
            throw ValidationError{ValidationErrorCode::DuplicateWaypointId,
                                  "Waypoint IDs must be unique within a mission"};
        }
    }
}

Mission Mission::with_waypoint_added(Waypoint waypoint) const {
    auto points = waypoints_;
    points.push_back(waypoint);
    return {id_, name_, std::move(points)};
}

Mission Mission::with_waypoint_updated(Waypoint waypoint) const {
    auto points = waypoints_;
    const auto found = std::find_if(points.begin(), points.end(), [&](const Waypoint &point) {
        return point.id() == waypoint.id();
    });
    if (found == points.end()) {
        throw ValidationError{ValidationErrorCode::WaypointNotFound, "Waypoint not found"};
    }
    *found = waypoint;
    return {id_, name_, std::move(points)};
}

Mission Mission::with_waypoint_removed(WaypointId id) const {
    auto points = waypoints_;
    const auto found = std::find_if(points.begin(), points.end(),
                                    [&](const Waypoint &point) { return point.id() == id; });
    if (found == points.end()) {
        throw ValidationError{ValidationErrorCode::WaypointNotFound, "Waypoint not found"};
    }
    points.erase(found);
    return {id_, name_, std::move(points)};
}

Mission Mission::with_waypoint_moved(WaypointId id, std::size_t destination) const {
    const auto found = std::find_if(waypoints_.begin(), waypoints_.end(),
                                    [&](const Waypoint &point) { return point.id() == id; });
    if (found == waypoints_.end()) {
        throw ValidationError{ValidationErrorCode::WaypointNotFound, "Waypoint not found"};
    }
    if (destination >= waypoints_.size()) {
        throw ValidationError{ValidationErrorCode::InvalidMove, "Destination row outside mission"};
    }
    const auto source = static_cast<std::size_t>(found - waypoints_.begin());
    if (source == destination) {
        return *this;
    }
    auto points = waypoints_;
    auto point = points[source];
    points.erase(points.begin() + static_cast<std::ptrdiff_t>(source));
    points.insert(points.begin() + static_cast<std::ptrdiff_t>(destination), point);
    return {id_, name_, std::move(points)};
}

Mission Mission::with_name(std::string name) const {
    return {id_, std::move(name), waypoints_};
}
} // namespace aerocommand::domain
