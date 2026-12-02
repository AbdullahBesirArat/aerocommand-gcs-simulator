#include <aerocommand/domain/vehicle_id.hpp>

#include <catch2/catch_test_macros.hpp>

#include <cstdint>
#include <limits>
#include <type_traits>

using aerocommand::domain::VehicleId;

static_assert(!std::is_default_constructible_v<VehicleId>);
static_assert(!std::is_convertible_v<std::uint32_t, VehicleId>);
static_assert(VehicleId::from_value(1).value().value() == 1);

TEST_CASE("Zero is not a vehicle identity", "[domain][identity]") {
    REQUIRE(VehicleId::from_value(0) == std::nullopt);
}

TEST_CASE("Valid identity boundaries preserve their values", "[domain][identity]") {
    for (const auto value : {std::uint32_t{1}, std::numeric_limits<std::uint32_t>::max()}) {
        const auto id = VehicleId::from_value(value);
        REQUIRE(id.has_value());
        if (id.has_value()) {
            CHECK(id->value() == value);
        }
    }
}

TEST_CASE("Vehicle identities compare by value", "[domain][identity]") {
    CHECK(VehicleId::from_value(42) == VehicleId::from_value(42));
    CHECK(VehicleId::from_value(42) != VehicleId::from_value(43));
}
