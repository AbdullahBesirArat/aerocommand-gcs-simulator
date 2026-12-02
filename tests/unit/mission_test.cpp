#include "test_mission.hpp"
#include <aerocommand/domain/mission.hpp>
#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <stdexcept>
#include <type_traits>

namespace {
using namespace aerocommand::domain;
Waypoint point(std::uint32_t id = 1) {
    return {test_waypoint_id(id), {39, 32, 20}, 10, WaypointAction::Pass};
}
} // namespace

TEST_CASE("Mission and waypoint identities reject zero and compare by value") {
    static_assert(!std::is_default_constructible_v<MissionId>);
    static_assert(!std::is_default_constructible_v<WaypointId>);
    static_assert(!std::is_convertible_v<MissionId, WaypointId>);
    static_assert(!std::is_convertible_v<WaypointId, MissionId>);
    static_assert(!std::is_convertible_v<std::uint32_t, MissionId>);
    static_assert(!std::is_convertible_v<std::uint32_t, WaypointId>);
    CHECK(!(MissionId::from_value(0).has_value()));
    CHECK(!(WaypointId::from_value(0).has_value()));
    CHECK(test_mission_id(1) == test_mission_id(1));
    CHECK(test_mission_id(1) < test_mission_id(2));
    CHECK(test_waypoint_id(1) < test_waypoint_id(2));
    CHECK(test_waypoint_id(1) == test_waypoint_id(1));
    CHECK(test_mission_id(UINT32_MAX).value() == UINT32_MAX);
    CHECK(test_waypoint_id(UINT32_MAX).value() == UINT32_MAX);
}

TEST_CASE("Waypoints accept boundary coordinates and canonicalize the positive dateline") {
    for (const double latitude : {-90.0, 90.0}) {
        for (const double longitude : {-180.0, 180.0, 179.999999, -179.999999}) {
            const Waypoint value{
                test_waypoint_id(1), {latitude, longitude, 0}, 0, WaypointAction::Hold};
            CHECK(value.position().latitude_degrees() == latitude);
            CHECK(value.position().longitude_degrees() == (longitude == 180 ? -180 : longitude));
        }
    }
    const Waypoint maximum{test_waypoint_id(1),
                           {0, 0, maximum_waypoint_altitude_meters},
                           maximum_waypoint_speed_mps,
                           WaypointAction::Pass};
    CHECK(maximum.position().altitude_meters() == 10000);
    CHECK(maximum.target_speed_mps() == 100);
}

TEST_CASE("Waypoints reject invalid coordinates altitude speed and action") {
    const auto id = test_waypoint_id(1);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double infinity = std::numeric_limits<double>::infinity();
    for (const double value : {nan, infinity, -infinity, -90.001, 90.001}) {
        CHECK_THROWS_AS((Waypoint{id, {value, 0, 0}, 0, WaypointAction::Pass}),
                        std::invalid_argument);
    }
    for (const double value : {nan, infinity, -infinity, -180.001, 180.001}) {
        CHECK_THROWS_AS((Waypoint{id, {0, value, 0}, 0, WaypointAction::Pass}),
                        std::invalid_argument);
    }
    for (const double value : {nan, infinity, -infinity, -0.001, 10000.001}) {
        CHECK_THROWS_AS((Waypoint{id, {0, 0, value}, 0, WaypointAction::Pass}),
                        std::invalid_argument);
    }
    for (const double value : {nan, infinity, -infinity, -0.001, 100.001}) {
        CHECK_THROWS_AS((Waypoint{id, {0, 0, 0}, value, WaypointAction::Pass}),
                        std::invalid_argument);
    }
    // Deliberately unrecognized fixed-underlying enum value: verify semantic rejection.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    const auto invalidAction = static_cast<WaypointAction>(255);
    CHECK_THROWS_AS((Waypoint{id, {0, 0, 0}, 0, invalidAction}), std::invalid_argument);
}

TEST_CASE("Mission name policy is bounded nonblank and excludes ASCII controls") {
    const auto id = test_mission_id(1);
    for (const std::string &name : {std::string{}, std::string{"   "}, std::string{"A\nB"},
                                    std::string{"A\0B", 3}, std::string(81, 'A')}) {
        CHECK_THROWS_AS((Mission{id, name, {}}), std::invalid_argument);
    }
    CHECK(Mission{id, std::string(80, 'A'), {}}.name().size() == 80);
    CHECK(Mission{id, "A", {}}.name() == "A");
    for (unsigned int byte = 0; byte < 32; ++byte) {
        CHECK_THROWS_AS((Mission{id, std::string{"A"} + static_cast<char>(byte) + "B", {}}),
                        std::invalid_argument);
    }
    CHECK_THROWS_AS((Mission{id,
                             std::string{"A\x7f"
                                         "B"},
                             {}}),
                    std::invalid_argument);
}

TEST_CASE("Mission names preserve multibyte bytes without claiming Unicode validation") {
    const auto id = test_mission_id(1);
    const std::string name{"A\xc3\xa9 Route"};
    CHECK(Mission{id, name, {}}.name() == name);
    std::string maximum;
    for (int i = 0; i < 40; ++i) {
        maximum += "\xc3\xa9";
    }
    REQUIRE(maximum.size() == 80);
    CHECK(Mission{id, maximum, {}}.name() == maximum);
    CHECK_THROWS_AS((Mission{id, maximum + "A", {}}), std::invalid_argument);
}

TEST_CASE("Empty single and ordered missions retain value ownership without sorting IDs") {
    const auto id = test_mission_id(1);
    CHECK(Mission{id, "Empty", {}}.waypoints().empty());
    CHECK(Mission{id, "Single", {point()}}.waypoints().size() == 1);
    std::vector<Waypoint> input{point(30), point(10), point(20)};
    const Mission mission{id, "Ordered", input};
    input.clear();
    REQUIRE(mission.waypoints().size() == 3);
    CHECK(mission.waypoints()[0].id().value() == 30);
    CHECK(mission.waypoints()[1].id().value() == 10);
    CHECK(mission.waypoints()[2].id().value() == 20);
}

TEST_CASE("Mission rejects duplicate identities including different geographic values") {
    const auto id = test_mission_id(1);
    CHECK_THROWS_AS((Mission{id, "Duplicate", {point(1), point(1)}}), std::invalid_argument);
    const Waypoint different{test_waypoint_id(1), {40, 33, 30}, 15, WaypointAction::Hold};
    CHECK_THROWS_AS((Mission{id, "Duplicate", {point(1), different}}), std::invalid_argument);
}

TEST_CASE("Mission accepts exactly 256 points and rejects 257") {
    std::vector<Waypoint> points;
    for (std::uint32_t id = 1; id <= 256; ++id) {
        points.push_back(point(id));
        if (id == 255) {
            CHECK(Mission{test_mission_id(1), "Near maximum", points}.waypoints().size() == 255);
        }
    }
    CHECK(Mission{test_mission_id(1), "Maximum", points}.waypoints().size() == 256);
    auto duplicate = points;
    duplicate.back() = point(1);
    CHECK_THROWS_AS((Mission{test_mission_id(1), "Maximum duplicate", duplicate}),
                    std::invalid_argument);
    points.push_back(point(257));
    CHECK_THROWS_AS((Mission{test_mission_id(1), "Too many", points}), std::invalid_argument);
}
