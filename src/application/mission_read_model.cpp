#include <aerocommand/application/mission_read_model.hpp>
#include <aerocommand/domain/mission_route.hpp>
#include <stdexcept>

namespace aerocommand::application {
namespace {
domain::WaypointId demonstration_waypoint_id(std::uint32_t value) {
    const auto id = domain::WaypointId::from_value(value);
    if (!id.has_value()) {
        throw std::logic_error{"Invalid built-in demonstration waypoint ID"};
    }
    return *id;
}
} // namespace
MissionReadModel::MissionReadModel(const domain::Mission &mission)
    : mission_id_{mission.id().value()}, name_{mission.name()} {
    const auto segments = domain::route_segments(mission);
    waypoints_.reserve(mission.waypoints().size());
    for (std::size_t i = 0; i < mission.waypoints().size(); ++i) {
        const auto &point = mission.waypoints()[i];
        const double distance = i == 0 ? 0 : segments[i - 1].distance_meters;
        total_distance_meters_ += distance;
        waypoints_.push_back(
            {point.id().value(), static_cast<std::uint32_t>(i + 1),
             point.position().latitude_degrees(), point.position().longitude_degrees(),
             point.position().altitude_meters(), point.target_speed_mps(),
             point.action() == domain::WaypointAction::Pass ? "PASS" : "HOLD", distance});
    }
}

domain::Mission demonstration_mission_definition() {
    using namespace domain;
    // Literal nonzero IDs are checked by the same factories as all domain input.
    const auto id = MissionId::from_value(1);
    if (!id.has_value()) {
        throw std::logic_error{"Invalid built-in demonstration mission ID"};
    }
    return Mission{
        *id,
        "Aero Demo Route",
        {{demonstration_waypoint_id(101), {39.001, 32.000, 20}, 10, WaypointAction::Pass},
         {demonstration_waypoint_id(102), {39.004, 32.006, 40}, 15, WaypointAction::Pass},
         {demonstration_waypoint_id(103), {39.002, 32.011, 40}, 15, WaypointAction::Pass},
         {demonstration_waypoint_id(104), {38.997, 32.009, 25}, 10, WaypointAction::Pass},
         {demonstration_waypoint_id(105), {38.997, 32.003, 20}, 0, WaypointAction::Hold}}};
}
MissionReadModel demonstration_mission() {
    return MissionReadModel{demonstration_mission_definition()};
}
} // namespace aerocommand::application
