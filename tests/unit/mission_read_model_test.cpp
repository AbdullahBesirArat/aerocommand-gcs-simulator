#include "test_mission.hpp"
#include <aerocommand/application/mission_read_model.hpp>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace aerocommand;

TEST_CASE("Mission application read snapshot preserves physical values order and incoming legs") {
    const application::MissionReadModel snapshot{
        domain::Mission{test_mission_id(7),
                        "Read route",
                        {{test_waypoint_id(90), {0, 0, 20}, 10, domain::WaypointAction::Pass},
                         {test_waypoint_id(2), {0.001, 0, 40}, 0, domain::WaypointAction::Hold}}}};
    CHECK(snapshot.mission_id() == 7);
    CHECK(snapshot.name() == "Read route");
    REQUIRE(snapshot.waypoints().size() == 2);
    CHECK(snapshot.waypoints()[0].id == 90);
    CHECK(snapshot.waypoints()[0].sequence == 1);
    CHECK(snapshot.waypoints()[0].segment_distance_meters == 0);
    CHECK(snapshot.waypoints()[0].action_text == "PASS");
    CHECK(snapshot.waypoints()[1].id == 2);
    CHECK(snapshot.waypoints()[1].sequence == 2);
    CHECK(snapshot.waypoints()[1].latitude_degrees == 0.001);
    CHECK(snapshot.waypoints()[1].longitude_degrees == 0);
    CHECK(snapshot.waypoints()[1].altitude_meters == 40);
    CHECK(snapshot.waypoints()[1].target_speed_mps == 0);
    CHECK(snapshot.waypoints()[1].action_text == "HOLD");
    CHECK(snapshot.total_distance_meters() ==
          Catch::Approx(111.19492664455873).epsilon(0).margin(1e-7));
    CHECK(snapshot.waypoints()[1].segment_distance_meters == snapshot.total_distance_meters());
}

TEST_CASE("Demonstration mission is deterministic and independently value owned") {
    const auto first = application::demonstration_mission();
    const auto second = application::demonstration_mission();
    CHECK(first.name() == "Aero Demo Route");
    REQUIRE(first.waypoints().size() == 5);
    REQUIRE(second.waypoints().size() == 5);
    CHECK(first.total_distance_meters() == second.total_distance_meters());
    for (std::size_t i = 0; i < 5; ++i) {
        CHECK(first.waypoints()[i].id == 101 + i);
        CHECK(first.waypoints()[i].sequence == i + 1);
        CHECK(first.waypoints()[i].latitude_degrees == second.waypoints()[i].latitude_degrees);
        CHECK(first.waypoints()[i].longitude_degrees == second.waypoints()[i].longitude_degrees);
    }
    CHECK(first.waypoints()[4].action_text == "HOLD");
    CHECK(first.total_distance_meters() > 2000);
    CHECK(first.total_distance_meters() < 3000);
    // Independently calculated with unit-vector cross/dot atan2 for the five fixed points.
    CHECK(first.total_distance_meters() ==
          Catch::Approx(2203.173589213612).epsilon(0).margin(1e-6));
    const application::MissionReadModel empty{domain::Mission{test_mission_id(2), "Empty", {}}};
    CHECK(empty.waypoints().empty());
    CHECK(empty.total_distance_meters() == 0);
}
