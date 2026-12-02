#include <aerocommand/domain/motion.hpp>

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <chrono>
#include <cmath>
#include <limits>
#include <stdexcept>

using namespace aerocommand::domain;
using namespace std::chrono_literals;

TEST_CASE("Motion advances altitude with upward-positive vertical speed", "[domain][motion]") {
    const GeoPosition origin{39.0, 32.0, 100.0};
    const auto climbed = advance_position(origin, Velocity{0.0, 2.5, 0.0}, 4s);
    CHECK(climbed.altitude_meters() == Catch::Approx(110.0));
    CHECK(climbed.latitude_degrees() == origin.latitude_degrees());
    CHECK(climbed.longitude_degrees() == origin.longitude_degrees());
    CHECK(advance_position(origin, Velocity{0.0, -2.5, 0.0}, 4s).altitude_meters() ==
          Catch::Approx(90.0));
    CHECK(advance_position(origin, Velocity{0.0, -100.0, 0.0}, 2s).altitude_meters() == 0.0);
}

TEST_CASE("Cardinal motion covers one kilometer with the expected angular displacement",
          "[domain][motion]") {
    const GeoPosition origin{0.0, 0.0, 100.0};
    const auto north = advance_position(origin, Velocity{100.0, 0.0, 0.0}, 10s);
    CHECK(north.latitude_degrees() == Catch::Approx(0.00899321606).epsilon(0).margin(1e-10));
    CHECK(north.longitude_degrees() == Catch::Approx(0.0).epsilon(0).margin(1e-10));
    const auto east = advance_position(origin, Velocity{100.0, 0.0, 90.0}, 10s);
    CHECK(east.longitude_degrees() == Catch::Approx(0.00899321606).epsilon(0).margin(1e-10));
    CHECK(east.latitude_degrees() == Catch::Approx(0.0).epsilon(0).margin(1e-10));
    const auto south = advance_position(origin, Velocity{100.0, 0.0, 180.0}, 10s);
    CHECK(south.latitude_degrees() == Catch::Approx(-0.00899321606).epsilon(0).margin(1e-10));
    CHECK(south.longitude_degrees() == Catch::Approx(0.0).epsilon(0).margin(1e-10));
    const auto west = advance_position(origin, Velocity{100.0, 0.0, 270.0}, 10s);
    CHECK(west.longitude_degrees() == Catch::Approx(-0.00899321606).epsilon(0).margin(1e-10));
    CHECK(west.latitude_degrees() == Catch::Approx(0.0).epsilon(0).margin(1e-10));
}

TEST_CASE("Motion wraps longitude across the dateline in both directions", "[domain][motion]") {
    const auto east =
        advance_position(GeoPosition{0.0, 179.999, 0.0}, Velocity{100.0, 0.0, 90.0}, 10s);
    CHECK(east.longitude_degrees() == Catch::Approx(-179.99200678394).epsilon(0).margin(1e-9));
    const auto west =
        advance_position(GeoPosition{0.0, -179.999, 0.0}, Velocity{100.0, 0.0, 270.0}, 10s);
    CHECK(west.longitude_degrees() == Catch::Approx(179.99200678394).epsilon(0).margin(1e-9));
    const GeoPosition dateline{0.0, 180.0, 0.0};
    CHECK(advance_position(dateline, Velocity{0.0, 0.0, 0.0}, 100ms) == dateline);
    CHECK(advance_position(dateline, Velocity{1.0, 0.0, 0.0}, 0s).longitude_degrees() == -180.0);
}

TEST_CASE("Submeter polar steps preserve distance and meridian direction", "[domain][motion]") {
    // 0.1 m on the model sphere is 0.00000089932160591873 degrees.
    constexpr double angular_step = 0.00000089932160591873;
    for (const double latitude : {-90.0, 90.0}) {
        for (const double heading : {0.0, 90.0, 180.0, 270.0}) {
            const auto moved = advance_position(GeoPosition{latitude, 10.0, 0.0},
                                                Velocity{1.0, 0.0, heading}, 100ms);
            CHECK(std::abs(moved.latitude_degrees()) ==
                  Catch::Approx(90.0 - angular_step).epsilon(0).margin(1e-10));
        }
    }
    const auto toward_north =
        advance_position(GeoPosition{89.999999, 10.0, 0.0}, Velocity{1.0, 0.0, 0.0}, 100ms);
    CHECK(toward_north.latitude_degrees() ==
          Catch::Approx(89.999999 + angular_step).epsilon(0).margin(1e-10));
    CHECK(toward_north.longitude_degrees() == Catch::Approx(10.0).epsilon(0).margin(1e-8));
    const auto toward_south =
        advance_position(GeoPosition{-89.999999, 10.0, 0.0}, Velocity{1.0, 0.0, 180.0}, 100ms);
    CHECK(toward_south.latitude_degrees() ==
          Catch::Approx(-89.999999 - angular_step).epsilon(0).margin(1e-10));
    CHECK(toward_south.longitude_degrees() == Catch::Approx(10.0).epsilon(0).margin(1e-8));
    // Crossing a pole changes the meridian by 180 degrees, using the input meridian as reference.
    const auto crossed =
        advance_position(GeoPosition{89.999999, 10.0, 0.0}, Velocity{1.0, 0.0, 0.0}, 1s);
    CHECK(crossed.latitude_degrees() ==
          Catch::Approx(180.0 - 89.999999 - 10.0 * angular_step).epsilon(0).margin(1e-10));
    CHECK(crossed.longitude_degrees() == Catch::Approx(-170.0).epsilon(0).margin(1e-8));
}

TEST_CASE("Motion remains finite at and near the poles", "[domain][motion]") {
    for (const double latitude : {-90.0, -89.999, 89.999, 90.0}) {
        const auto moved =
            advance_position(GeoPosition{latitude, 0.0, 0.0}, Velocity{100.0, 0.0, 90.0}, 10s);
        CHECK(std::isfinite(moved.latitude_degrees()));
        CHECK(std::isfinite(moved.longitude_degrees()));
        CHECK(std::abs(moved.latitude_degrees()) <= 90.0);
        CHECK(moved.longitude_degrees() >= -180.0);
        CHECK(moved.longitude_degrees() < 180.0);
    }
}

TEST_CASE("Zero duration is an exact no-op and invalid durations are rejected",
          "[domain][motion]") {
    const GeoPosition origin{39.0, 32.0, 100.0};
    const Velocity velocity{20.0, 2.0, 45.0};
    CHECK(advance_position(origin, velocity, 0s) == origin);
    for (const double seconds : {-0.1, std::numeric_limits<double>::infinity(),
                                 std::numeric_limits<double>::quiet_NaN()}) {
        CHECK_THROWS_AS(advance_position(origin, velocity, std::chrono::duration<double>{seconds}),
                        std::invalid_argument);
    }
    CHECK_THROWS_AS(
        advance_position(origin, velocity,
                         std::chrono::duration<double>{std::numeric_limits<double>::max()}),
        std::invalid_argument);
}
