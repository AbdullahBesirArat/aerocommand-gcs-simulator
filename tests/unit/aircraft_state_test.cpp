#include <aerocommand/domain/aircraft_state.hpp>

#include "test_aircraft_id.hpp"

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include <cmath>
#include <limits>
#include <stdexcept>

using namespace aerocommand::domain;

namespace {
constexpr double infinity = std::numeric_limits<double>::infinity();
constexpr double not_a_number = std::numeric_limits<double>::quiet_NaN();

AircraftState snapshot(double temperature = 22.0, int satellites = 12,
                       FlightMode mode = FlightMode::Idle,
                       SystemStatus status = SystemStatus::Standby) {
    const auto id = test_aircraft_id();
    return {id,
            GeoPosition{39.0, 32.0, 0.0},
            Attitude{0.0, 0.0, 90.0},
            Velocity{0.0, 0.0, 90.0},
            Battery{100.0},
            temperature,
            satellites,
            mode,
            status};
}
} // namespace

TEST_CASE("Latitude accepts its endpoints and rejects out-of-range or non-finite values",
          "[domain][state]") {
    CHECK(GeoPosition{-90.0, 0.0, 0.0}.latitude_degrees() == -90.0);
    CHECK(GeoPosition{90.0, 0.0, 0.0}.latitude_degrees() == 90.0);
    for (const double latitude : {-90.001, 90.001, infinity, -infinity, not_a_number}) {
        CHECK_THROWS_AS((GeoPosition{latitude, 0.0, 0.0}), std::invalid_argument);
    }
}

TEST_CASE("Longitude accepts its endpoints and rejects out-of-range or non-finite values",
          "[domain][state]") {
    CHECK(GeoPosition{0.0, -180.0, 0.0}.longitude_degrees() == -180.0);
    CHECK(GeoPosition{0.0, 180.0, 0.0}.longitude_degrees() == -180.0);
    CHECK(GeoPosition{0.0, 180.0, 0.0} == GeoPosition{0.0, -180.0, 0.0});
    for (const double longitude : {-180.001, 180.001, infinity, -infinity, not_a_number}) {
        CHECK_THROWS_AS((GeoPosition{0.0, longitude, 0.0}), std::invalid_argument);
    }
}

TEST_CASE("Altitude is finite and cannot be below the datum floor", "[domain][state]") {
    CHECK(GeoPosition{0.0, 0.0, 100.0}.altitude_meters() == 100.0);
    for (const double altitude : {-0.001, infinity, -infinity, not_a_number}) {
        CHECK_THROWS_AS((GeoPosition{0.0, 0.0, altitude}), std::invalid_argument);
    }
}

TEST_CASE("Angles normalize consistently into a half-open full turn", "[domain][state]") {
    CHECK(normalize_degrees(-90.0) == 270.0);
    CHECK(normalize_degrees(450.0) == 90.0);
    CHECK(normalize_degrees(-720.0) == 0.0);
    CHECK(normalize_degrees(360.0) == 0.0);
    CHECK(normalize_degrees(-0.0) == 0.0);
    CHECK(!std::signbit(normalize_degrees(-0.0)));
    for (const double angle : {-1e-15, 359.999, 1e100, -1e100}) {
        CHECK(normalize_degrees(angle) >= 0.0);
        CHECK(normalize_degrees(angle) < 360.0);
    }
    for (const double angle : {infinity, -infinity, not_a_number}) {
        CHECK_THROWS_AS(normalize_degrees(angle), std::invalid_argument);
    }
}

TEST_CASE("Attitude validates roll and pitch and normalizes yaw", "[domain][state]") {
    const Attitude attitude{-180.0, 90.0, -30.0};
    CHECK(attitude.roll_degrees() == -180.0);
    CHECK(attitude.pitch_degrees() == 90.0);
    CHECK(attitude.yaw_degrees() == 330.0);
    CHECK_NOTHROW((Attitude{180.0, -90.0, 0.0}));
    for (const double roll : {-180.001, 180.001, infinity, not_a_number}) {
        CHECK_THROWS_AS((Attitude{roll, 0.0, 0.0}), std::invalid_argument);
    }
    for (const double pitch : {-90.001, 90.001, infinity, not_a_number}) {
        CHECK_THROWS_AS((Attitude{0.0, pitch, 0.0}), std::invalid_argument);
    }
    CHECK_THROWS_AS((Attitude{0.0, 0.0, not_a_number}), std::invalid_argument);
}

TEST_CASE("Velocity validates finite speeds and normalizes heading", "[domain][state]") {
    const Velocity velocity{12.0, -2.0, 450.0};
    CHECK(velocity.ground_speed_mps() == 12.0);
    CHECK(velocity.vertical_speed_mps() == -2.0);
    CHECK(velocity.heading_degrees() == 90.0);
    for (const double speed : {-0.001, infinity, not_a_number}) {
        CHECK_THROWS_AS((Velocity{speed, 0.0, 0.0}), std::invalid_argument);
    }
    CHECK_THROWS_AS((Velocity{1.0, infinity, 0.0}), std::invalid_argument);
    CHECK_THROWS_AS((Velocity{1.0, not_a_number, 0.0}), std::invalid_argument);
    CHECK_THROWS_AS((Velocity{1.0, 0.0, infinity}), std::invalid_argument);
}

TEST_CASE("Battery validates bounds and clamps discharge at empty", "[domain][state]") {
    CHECK(Battery{0.0}.percentage() == 0.0);
    CHECK(Battery{100.0}.percentage() == 100.0);
    for (const double percentage : {-0.001, 100.001, infinity, not_a_number}) {
        CHECK_THROWS_AS(Battery{percentage}, std::invalid_argument);
    }
    const Battery battery{60.0};
    CHECK(battery.discharged(0.25).percentage() == Catch::Approx(59.75));
    CHECK(battery.discharged(100.0).percentage() == 0.0);
    CHECK(battery.percentage() == 60.0);
    for (const double amount : {-1.0, infinity, not_a_number}) {
        CHECK_THROWS_AS(battery.discharged(amount), std::invalid_argument);
    }
}

TEST_CASE("Aircraft snapshots preserve identity and reject invalid sensor data",
          "[domain][state]") {
    const auto state = snapshot();
    CHECK(state.id().value() == 1);
    CHECK(state.temperature_celsius() == 22.0);
    CHECK(state.gps_satellites() == 12);
    CHECK(state == snapshot());
    CHECK_NOTHROW(snapshot(-273.15, 0));
    CHECK_NOTHROW(snapshot(20.0, 64));
    for (const double temperature : {-273.151, infinity, not_a_number}) {
        CHECK_THROWS_AS(snapshot(temperature), std::invalid_argument);
    }
    CHECK_THROWS_AS(snapshot(20.0, -1), std::invalid_argument);
    CHECK_THROWS_AS(snapshot(20.0, 65), std::invalid_argument);
    // Deliberately manufacture non-enumerator values to test defensive rejection.
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    CHECK_THROWS_AS(snapshot(20.0, 12, static_cast<FlightMode>(255)), std::invalid_argument);
    // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
    CHECK_THROWS_AS(snapshot(20.0, 12, FlightMode::Idle, static_cast<SystemStatus>(255)),
                    std::invalid_argument);
}
