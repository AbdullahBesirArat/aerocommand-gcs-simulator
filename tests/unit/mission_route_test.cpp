#include "test_mission.hpp"
#include <aerocommand/domain/mission_route.hpp>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <utility>

namespace {
using namespace aerocommand::domain;
Waypoint point(std::uint32_t id, GeoPosition coordinate) {
    return {test_waypoint_id(id), coordinate, 10, WaypointAction::Pass};
}
Mission mission(std::vector<Waypoint> points) {
    return {test_mission_id(1), "Distance vectors", std::move(points)};
}
} // namespace

TEST_CASE("Mission route zero and one points have no invented segments") {
    for (const auto &value : {mission({}), mission({point(1, {39, 32, 20})})}) {
        CHECK(route_segments(value).empty());
        CHECK(total_route_distance_meters(value) == 0);
    }
}

TEST_CASE("Surface distance matches analytic equatorial and meridional arc vectors") {
    // R * pi/180 * 0.001, computed independently; altitude never contributes.
    CHECK(surface_distance_meters({0, 0, 0}, {0.001, 0, 1000}) ==
          Catch::Approx(111.19492664455873).epsilon(0).margin(1e-7));
    CHECK(surface_distance_meters({0, 0, 1000}, {0, 0.001, 0}) ==
          Catch::Approx(111.19492664455873).epsilon(0).margin(1e-7));
    CHECK(surface_distance_meters({39, 32, 0}, {39, 32, 10000}) == 0);
}

TEST_CASE("Mission dateline distance takes the short 0.2 degree equatorial arc") {
    const GeoPosition from{0, 179.9, 0};
    const GeoPosition to{0, -179.9, 0};
    CHECK(surface_distance_meters(from, to) ==
          Catch::Approx(22238.98532891175).epsilon(0).margin(1e-6));
    CHECK(surface_distance_meters(to, from) ==
          Catch::Approx(22238.98532891175).epsilon(0).margin(1e-6));
    CHECK(surface_distance_meters({0, -180, 0}, {0, 180, 0}) == 0);
}

TEST_CASE("Mission polar high latitude and antipodal distances remain finite") {
    // Spherical cosine-law reference for (89N,0) -> (89N,90), independent of haversine.
    CHECK(surface_distance_meters({89, 0, 0}, {89, 90, 0}) ==
          Catch::Approx(157249.38127194397).epsilon(0).margin(1e-5));
    CHECK(surface_distance_meters({90, -180, 0}, {90, 90, 0}) ==
          Catch::Approx(0).epsilon(0).margin(1e-8));
    CHECK(surface_distance_meters({-90, -180, 0}, {-90, 90, 0}) ==
          Catch::Approx(0).epsilon(0).margin(1e-8));
    CHECK(surface_distance_meters({90, 0, 0}, {-90, 0, 0}) ==
          Catch::Approx(20015086.79602057).epsilon(0).margin(1e-6));
    // Equatorial arc R * pi/180 * 179.999, independently checked with unit-vector atan2.
    CHECK(surface_distance_meters({0, 0, 0}, {0, 179.999, 0}) ==
          Catch::Approx(20014975.601093926).epsilon(0).margin(0.001));
    for (const auto &position : {GeoPosition{89.999999, 179.999999, 0},
                                 GeoPosition{-89.999999, -179.999999, 0}, GeoPosition{0, 180, 0}}) {
        const double distance = surface_distance_meters({0, 0, 0}, position);
        CHECK(std::isfinite(distance));
        CHECK(distance >= 0);
    }
}

TEST_CASE("Mission surface distance is symmetric for normal dateline and high latitude points") {
    for (const auto &pair : {std::pair{GeoPosition{39, 32, 20}, GeoPosition{39.004, 32.006, 40}},
                             std::pair{GeoPosition{10, 179.9, 0}, GeoPosition{10, -179.9, 0}},
                             std::pair{GeoPosition{89, 0, 0}, GeoPosition{89, 90, 0}}}) {
        CHECK(surface_distance_meters(pair.first, pair.second) ==
              Catch::Approx(surface_distance_meters(pair.second, pair.first))
                  .epsilon(0)
                  .margin(1e-6));
    }
}

TEST_CASE("Mission segments preserve order and total uses only explicit consecutive legs") {
    const auto value = mission({point(30, {0, 0, 0}), point(10, {0.001, 0, 100}),
                                point(20, {0.001, 0, 200}), point(5, {0, 0, 0})});
    const auto segments = route_segments(value);
    REQUIRE(segments.size() == 3);
    CHECK(segments[0].from.value() == 30);
    CHECK(segments[0].to.value() == 10);
    CHECK(segments[1].from.value() == 10);
    CHECK(segments[1].to.value() == 20);
    CHECK(segments[1].distance_meters == 0);
    CHECK(segments[2].to.value() == 5);
    CHECK(total_route_distance_meters(value) ==
          Catch::Approx(222.38985328911746).epsilon(0).margin(1e-7));
    CHECK(total_route_distance_meters(value) ==
          Catch::Approx(segments[0].distance_meters + segments[1].distance_meters +
                        segments[2].distance_meters)
              .epsilon(0)
              .margin(1e-7));
}
