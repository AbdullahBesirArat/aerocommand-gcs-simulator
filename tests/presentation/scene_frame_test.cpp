#include "scene3d/scene_frame_math.hpp"
#include <QQuaternion>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

using aerocommand::presentation::attitude_to_euler;
using aerocommand::presentation::GeographicPosition;
using aerocommand::presentation::scene_position;

TEST_CASE("Scene frame uses metres east, up, and negative north") {
    constexpr double latitude = 39;
    constexpr double longitude = 32;
    constexpr double degrees = 100 * 180 / (6371000 * std::numbers::pi);
    constexpr GeographicPosition origin{latitude, longitude};
    CHECK(scene_position(origin, 0, origin) == QVector3D{});
    const auto north = scene_position({latitude + degrees, longitude}, 30, origin);
    CHECK(north == QVector3D{0, 30, -100});
    const auto east = scene_position(
        {latitude, longitude + degrees / std::cos(latitude * std::numbers::pi / 180)}, 0, origin);
    CHECK(east.x() == Catch::Approx(100));
    CHECK(east.z() == 0);
    CHECK(scene_position({0, -179.999}, 0, {0, 180}).x() == Catch::Approx(111.195).margin(.001));
}

TEST_CASE("Synthetic terrain coordinates round-trip through the scene frame") {
    using aerocommand::presentation::geographic_position;
    constexpr GeographicPosition origin{39, 179.99};
    const auto corner = geographic_position({3000, -3000}, origin);
    CHECK(scene_position(corner, 0, origin) == QVector3D{3000, 0, 3000});
}

TEST_CASE("Camera altitude respects terrain clearance and orbit resumes from the paused angle") {
    using aerocommand::presentation::clamp_camera_height;
    using aerocommand::presentation::orbit_angle;
    CHECK(clamp_camera_height({2, 12, 5}, 17) == QVector3D{2, 17, 5});
    CHECK(clamp_camera_height({2, 18, 5}, 17) == QVector3D{2, 18, 5});
    CHECK(orbit_angle(359.75, .05, false) == Catch::Approx(.25));
    CHECK(orbit_angle(359.75, .05, true) == 359.75);
    CHECK(orbit_angle(.25, .02, false) == Catch::Approx(.45));
}

TEST_CASE("Scene attitude maps telemetry pitch, clockwise heading, and right bank") {
    CHECK(attitude_to_euler(17, 12, 90) == QVector3D{12, -90, -17});
}

TEST_CASE("Chase offset follows the aircraft tail for cardinal headings and north wrap") {
    using aerocommand::presentation::chase_offset;
    for (const double heading : {0, 90, 150, 180, 270, 359, 360}) {
        CAPTURE(heading);
        const auto yaw = attitude_to_euler(0, 0, heading).y();
        const auto tail = QQuaternion::fromAxisAndAngle(0, 1, 0, yaw).rotatedVector({0, 0, 16});
        CHECK((chase_offset(heading) - QVector3D(0, 5, 0) - tail).length() < .0001F);
    }
}
