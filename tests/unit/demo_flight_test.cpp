#include <aerocommand/domain/demo_flight.hpp>

#include "test_aircraft_id.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <array>
#include <chrono>
#include <cmath>
#include <numbers>

using namespace aerocommand::domain;
using namespace std::chrono_literals;

namespace {
DemoFlight make_flight() {
    const auto id = test_aircraft_id(7);
    return {id, GeoPosition{39.0, 32.0, 0.0}};
}

void advance_to(DemoFlight &flight, std::chrono::milliseconds elapsed) {
    REQUIRE(elapsed <= DemoFlight::duration);
    for (int step = 0; step < 950 && flight.elapsed() < elapsed; ++step) {
        flight.step();
    }
    REQUIRE(flight.elapsed() == elapsed);
}
} // namespace

TEST_CASE("Simulation advances exactly one hundred milliseconds per step", "[domain][simulation]") {
    auto flight = make_flight();
    CHECK(flight.elapsed() == 0ms);
    CHECK(flight.state().flight_mode() == FlightMode::Idle);
    const auto initial_position = flight.state().position();
    flight.step();
    CHECK(flight.elapsed() == 100ms);
    CHECK(flight.state().position() == initial_position);
    CHECK(flight.state().battery().percentage() < 100.0);
    CHECK(flight.state().system_status() == SystemStatus::Standby);
    for (int tick = 1; tick < 10; ++tick) {
        flight.step();
    }
    CHECK(flight.elapsed() == 1s);
}

TEST_CASE("Demo transitions at exact documented tick boundaries", "[domain][simulation]") {
    struct Transition {
        std::chrono::seconds time;
        FlightMode before;
        FlightMode after;
    };
    const std::array transitions{Transition{5s, FlightMode::Idle, FlightMode::Climb},
                                 Transition{25s, FlightMode::Climb, FlightMode::Cruise},
                                 Transition{55s, FlightMode::Cruise, FlightMode::GentleTurn},
                                 Transition{75s, FlightMode::GentleTurn, FlightMode::Descent},
                                 Transition{95s, FlightMode::Descent, FlightMode::Landed}};
    auto flight = make_flight();
    for (const auto &transition : transitions) {
        advance_to(flight, transition.time - DemoFlight::timestep);
        CHECK(flight.state().flight_mode() == transition.before);
        flight.step();
        CHECK(flight.elapsed() == transition.time);
        CHECK(flight.state().flight_mode() == transition.after);
    }
    CHECK(flight.state().system_status() == SystemStatus::Completed);
}

TEST_CASE("Demo climbs forty meters cruises turns and returns to its initial height",
          "[domain][simulation]") {
    auto flight = make_flight();
    advance_to(flight, 5s);
    CHECK(flight.state().position().altitude_meters() == 0.0);
    CHECK(flight.state().velocity().vertical_speed_mps() == 2.0);
    CHECK(flight.state().attitude().pitch_degrees() > 0.0);
    advance_to(flight, 25s);
    CHECK(flight.state().position().altitude_meters() == Catch::Approx(40.0));
    CHECK(flight.state().position().longitude_degrees() > 32.0);
    CHECK(flight.state().velocity().ground_speed_mps() == 20.0);
    advance_to(flight, 65s);
    CHECK(flight.state().position().altitude_meters() == Catch::Approx(40.0));
    CHECK(flight.state().velocity().heading_degrees() == Catch::Approx(120.0));
    CHECK(flight.state().attitude().roll_degrees() > 0.0);
    CHECK(flight.state().attitude().roll_degrees() < 10.0);
    advance_to(flight, 85s);
    CHECK(flight.state().position().altitude_meters() == Catch::Approx(20.0));
    CHECK(flight.state().velocity().heading_degrees() == 150.0);
    CHECK(flight.state().attitude().pitch_degrees() < 0.0);
    advance_to(flight, 95s);
    CHECK(flight.state().position().altitude_meters() == 0.0);
    CHECK(flight.state().velocity().ground_speed_mps() == 0.0);
    CHECK(flight.state().velocity().vertical_speed_mps() == 0.0);
}

TEST_CASE("Scripted turn bends the actual trajectory rather than only the reported heading",
          "[domain][simulation]") {
    auto flight = make_flight();
    advance_to(flight, 55s);
    const auto start = flight.state().position();
    advance_to(flight, 75s);
    const auto end = flight.state().position();
    // Independent local-plane oracle: integrate a 20 m/s, 3 deg/s turn from east to 150 deg.
    // A 5 cm tolerance allows spherical projection and discrete midpoint-step error.
    constexpr double meters_per_degree = 111194.92664455874;
    const double north_meters =
        (end.latitude_degrees() - start.latitude_degrees()) * meters_per_degree;
    const double mean_latitude = (start.latitude_degrees() + end.latitude_degrees()) / 2.0;
    const double east_meters = (end.longitude_degrees() - start.longitude_degrees()) *
                               meters_per_degree *
                               std::cos(mean_latitude * std::numbers::pi / 180.0);
    CHECK(north_meters == Catch::Approx(-190.9859317).epsilon(0).margin(0.05));
    CHECK(east_meters == Catch::Approx(330.7973373).epsilon(0).margin(0.05));
}

TEST_CASE("Every demo tick is repeatable and obeys sensor and attitude bounds",
          "[domain][simulation]") {
    auto first = make_flight();
    auto second = make_flight();
    CHECK(first.state() == second.state());
    double previous_battery = 100.0;
    for (int tick = 1; tick <= 950; ++tick) {
        first.step();
        second.step();
        REQUIRE(first.elapsed() == 100ms * tick);
        REQUIRE(first.elapsed() == second.elapsed());
        REQUIRE(first.state() == second.state());
        const auto &state = first.state();
        CHECK(state.id().value() == 7);
        CHECK(state.battery().percentage() <= previous_battery);
        CHECK(state.battery().percentage() >= 0.0);
        CHECK(state.temperature_celsius() >= 21.5);
        CHECK(state.temperature_celsius() <= 26.5);
        CHECK(state.gps_satellites() == 12);
        const auto expected_status = tick < 50    ? SystemStatus::Standby
                                     : tick < 950 ? SystemStatus::Active
                                                  : SystemStatus::Completed;
        CHECK(state.system_status() == expected_status);
        CHECK(std::abs(state.attitude().roll_degrees()) < 10.0);
        CHECK(std::abs(state.attitude().pitch_degrees()) < 10.0);
        CHECK(state.attitude().yaw_degrees() == state.velocity().heading_degrees());
        CHECK(state.position().altitude_meters() >= 0.0);
        CHECK(state.position().altitude_meters() <= 40.000001);
        previous_battery = state.battery().percentage();
    }
    CHECK(first.completed());
    CHECK(second.completed());
    CHECK(first.state().battery().percentage() == Catch::Approx(96.375));
}

TEST_CASE("Completed demos stop and independent instances keep their own state",
          "[domain][simulation]") {
    auto flight = make_flight();
    const auto untouched = make_flight();
    advance_to(flight, DemoFlight::duration);
    const auto final_state = flight.state();
    for (int tick = 0; tick < 10; ++tick) {
        flight.step();
    }
    CHECK(flight.completed());
    CHECK(flight.elapsed() == 95s);
    CHECK(flight.state() == final_state);
    CHECK(untouched.elapsed() == 0ms);
    CHECK(untouched.state().battery().percentage() == 100.0);
}

TEST_CASE("Demo preserves a caller-supplied identity and altitude datum offset",
          "[domain][simulation]") {
    const auto id = test_aircraft_id(99);
    DemoFlight flight{id, GeoPosition{-20.0, -179.999, 100.0}};
    advance_to(flight, 25s);
    CHECK(flight.state().position().altitude_meters() == Catch::Approx(140.0));
    advance_to(flight, 95s);
    CHECK(flight.state().position().altitude_meters() == 100.0);
    CHECK(flight.state().id() == id);
}
