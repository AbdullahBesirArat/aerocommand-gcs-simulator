#pragma once

#include <aerocommand/domain/vehicle_id.hpp>

#include <cstdint>
#include <stdexcept>

// Fixtures use the same validated factory as production, without unchecked optional access.
inline aerocommand::domain::VehicleId test_aircraft_id(std::uint32_t value = 1) {
    const auto id = aerocommand::domain::VehicleId::from_value(value);
    if (!id.has_value()) {
        throw std::invalid_argument{"Invalid aircraft identity in test fixture"};
    }
    return *id;
}
