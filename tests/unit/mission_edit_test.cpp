#include "test_mission.hpp"
#include <aerocommand/domain/validation_error.hpp>
#include <catch2/catch_test_macros.hpp>
#include <limits>
#include <type_traits>

namespace {
using namespace aerocommand::domain;
Waypoint point(std::uint32_t id) {
    return {test_waypoint_id(id), {static_cast<double>(id), 0, 40}, 15, WaypointAction::Pass};
}
Mission original() {
    return {test_mission_id(), "Original", {point(1), point(2), point(3)}};
}
} // namespace

TEST_CASE("Immutable mission edits preserve originals and stable identities") {
    const auto baseline = original();
    auto edited = baseline.with_waypoint_added(point(4));
    CHECK(baseline == original());
    REQUIRE(edited.waypoints().size() == 4);
    CHECK(edited.waypoints().back().id() == test_waypoint_id(4));
    const Waypoint updated{test_waypoint_id(2), {10, 20, 80}, 20, WaypointAction::Hold};
    edited = edited.with_waypoint_updated(updated);
    CHECK(edited.waypoints()[1] == updated);
    edited = edited.with_waypoint_removed(test_waypoint_id(4));
    CHECK(edited.waypoints().size() == 3);
    CHECK(edited.with_name("Renamed").name() == "Renamed");
    CHECK(baseline.name() == "Original");
}

TEST_CASE("Immutable mission reorder uses final zero based destination") {
    const auto baseline = original();
    auto moved = baseline.with_waypoint_moved(test_waypoint_id(1), 2);
    CHECK(moved.waypoints()[2].id() == test_waypoint_id(1));
    CHECK(moved.with_waypoint_moved(test_waypoint_id(1), 0) == baseline);
    moved = baseline.with_waypoint_moved(test_waypoint_id(3), 1);
    CHECK(moved.waypoints()[1].id() == test_waypoint_id(3));
    CHECK(baseline.with_waypoint_moved(test_waypoint_id(2), 1) == baseline);
}

TEST_CASE("Rejected immutable edits leave the entire original mission equal") {
    const auto baseline = original();
    CHECK_THROWS_AS(baseline.with_waypoint_added(point(2)), ValidationError);
    CHECK_THROWS_AS(baseline.with_waypoint_updated(point(4)), ValidationError);
    CHECK_THROWS_AS(baseline.with_waypoint_removed(test_waypoint_id(4)), ValidationError);
    CHECK_THROWS_AS(baseline.with_waypoint_moved(test_waypoint_id(4), 0), ValidationError);
    CHECK_THROWS_AS(baseline.with_waypoint_moved(test_waypoint_id(1), 3), ValidationError);
    CHECK_THROWS_AS(baseline.with_name(""), ValidationError);
    CHECK(baseline == original());
}

TEST_CASE("Domain editing respects capacity and permits removing the final waypoint") {
    std::vector<Waypoint> points;
    for (std::uint32_t id = 1; id <= 256; ++id) {
        points.emplace_back(test_waypoint_id(id), GeoPosition{0, 0, 40}, 15, WaypointAction::Pass);
    }
    const Mission maximum{test_mission_id(), "Maximum", points};
    CHECK_THROWS_AS(
        maximum.with_waypoint_added({test_waypoint_id(257), {0, 0, 40}, 15, WaypointAction::Pass}),
        ValidationError);
    CHECK(maximum.waypoints() == points);
    const Mission single{test_mission_id(), "Single", {point(1)}};
    CHECK(single.with_waypoint_removed(test_waypoint_id(1)).waypoints().empty());
}

TEST_CASE("Mission value equality includes identity name order and all waypoint fields") {
    const auto baseline = original();
    CHECK(baseline == original());
    CHECK(baseline != Mission{test_mission_id(2), "Original", baseline.waypoints()});
    CHECK(baseline != baseline.with_name("Other"));
    CHECK(baseline != baseline.with_waypoint_moved(test_waypoint_id(1), 2));
    CHECK(point(1) != Waypoint{test_waypoint_id(9), point(1).position(), 15, WaypointAction::Pass});
    for (const auto &replacement :
         std::vector<Waypoint>{{test_waypoint_id(1), {2, 0, 40}, 15, WaypointAction::Pass},
                               {test_waypoint_id(1), {1, 1, 40}, 15, WaypointAction::Pass},
                               {test_waypoint_id(1), {1, 0, 41}, 15, WaypointAction::Pass},
                               {test_waypoint_id(1), {1, 0, 40}, 16, WaypointAction::Pass},
                               {test_waypoint_id(1), {1, 0, 40}, 15, WaypointAction::Hold}}) {
        CHECK(baseline != baseline.with_waypoint_updated(replacement));
    }
}

TEST_CASE("Audit geographic validation preserves legacy bounds and invalid argument catches") {
    static_assert(std::is_base_of_v<std::invalid_argument, ValidationError>);
    for (double altitude : {0.0, -0.0, 10000.0, 10001.0, std::numeric_limits<double>::max()}) {
        const GeoPosition position{-90, 180, altitude};
        CHECK(position.latitude_degrees() == -90);
        CHECK(position.longitude_degrees() == -180);
        CHECK(position.altitude_meters() == altitude);
    }
    for (double bad :
         {std::numeric_limits<double>::quiet_NaN(), std::numeric_limits<double>::infinity(),
          -std::numeric_limits<double>::infinity()}) {
        CHECK_THROWS_AS((GeoPosition{bad, 0, 0}), std::invalid_argument);
        CHECK_THROWS_AS((GeoPosition{0, bad, 0}), std::invalid_argument);
        CHECK_THROWS_AS((GeoPosition{0, 0, bad}), std::invalid_argument);
    }
    CHECK_THROWS_AS((GeoPosition{90.0001, 0, 0}), std::invalid_argument);
    CHECK_THROWS_AS((GeoPosition{-90.0001, 0, 0}), std::invalid_argument);
    CHECK_THROWS_AS((GeoPosition{0, 180.0001, 0}), std::invalid_argument);
    CHECK_THROWS_AS((GeoPosition{0, -180.0001, 0}), std::invalid_argument);
    CHECK_THROWS_AS((GeoPosition{0, 0, -0.001}), std::invalid_argument);
    const auto baseline = original();
    CHECK_THROWS_AS(baseline.with_name(""), std::invalid_argument);
    CHECK_THROWS_AS((Waypoint{test_waypoint_id(), {0, 0, 10001}, 15, WaypointAction::Pass}),
                    std::invalid_argument);
    CHECK_THROWS_AS((Waypoint{test_waypoint_id(), {0, 0, 0}, 101, WaypointAction::Pass}),
                    std::invalid_argument);
}

TEST_CASE("Audit reorder covers every source destination pair and rejects out of range") {
    const auto baseline = original().with_waypoint_added(point(4));
    for (std::size_t source = 0; source < 4; ++source) {
        for (std::size_t destination = 0; destination < 4; ++destination) {
            const auto id = baseline.waypoints()[source].id();
            const auto moved = baseline.with_waypoint_moved(id, destination);
            CHECK(moved.waypoints()[destination].id() == id);
            auto expected = baseline.waypoints();
            const auto copy = expected[source];
            expected.erase(expected.begin() + static_cast<std::ptrdiff_t>(source));
            expected.insert(expected.begin() + static_cast<std::ptrdiff_t>(destination), copy);
            CHECK(moved.waypoints() == expected);
            CHECK(moved.with_waypoint_moved(id, source) == baseline);
        }
    }
    for (std::size_t invalid :
         {std::size_t{4}, std::size_t{5}, std::numeric_limits<std::size_t>::max()}) {
        CHECK_THROWS_AS(baseline.with_waypoint_moved(test_waypoint_id(1), invalid),
                        ValidationError);
        CHECK(baseline == original().with_waypoint_added(point(4)));
    }
}
