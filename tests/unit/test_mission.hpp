#pragma once
#include <aerocommand/domain/mission.hpp>
#include <cstdint>
#include <stdexcept>

// Match the existing aircraft fixture: every optional factory result is checked.
inline aerocommand::domain::MissionId test_mission_id(std::uint32_t value = 1) {
    const auto id = aerocommand::domain::MissionId::from_value(value);
    if (!id.has_value()) {
        throw std::invalid_argument{"Invalid mission identity in test fixture"};
    }
    return *id;
}
inline aerocommand::domain::WaypointId test_waypoint_id(std::uint32_t value = 1) {
    const auto id = aerocommand::domain::WaypointId::from_value(value);
    if (!id.has_value()) {
        throw std::invalid_argument{"Invalid waypoint identity in test fixture"};
    }
    return *id;
}
