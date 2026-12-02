#pragma once

#include <QPointF>
#include <QVector3D>
#include <aerocommand/domain/geodesy.hpp>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace aerocommand::presentation {
struct GeographicPosition {
    double latitude;
    double longitude;
};

inline GeographicPosition geographic_position(QPointF eastNorth, GeographicPosition origin) {
    constexpr double radians = std::numbers::pi / 180;
    constexpr double metersPerDegree = domain::earth_radius_meters * radians;
    const double latitude = origin.latitude + eastNorth.y() / metersPerDegree;
    const double longitude =
        origin.longitude +
        eastNorth.x() / (metersPerDegree * std::cos((latitude + origin.latitude) * .5 * radians));
    return {latitude, std::remainder(longitude, 360.0)};
}

inline QVector3D scene_position(GeographicPosition position, double altitude,
                                GeographicPosition origin) {
    constexpr double radians = std::numbers::pi / 180;
    constexpr double metersPerDegree = domain::earth_radius_meters * radians;
    const double east = std::remainder(position.longitude - origin.longitude, 360.0) *
                        metersPerDegree *
                        std::cos((position.latitude + origin.latitude) * .5 * radians);
    const double north = (position.latitude - origin.latitude) * metersPerDegree;
    return {static_cast<float>(east), static_cast<float>(altitude), static_cast<float>(-north)};
}

inline QVector3D chase_offset(double heading) {
    const auto radians = heading * std::numbers::pi / 180;
    return {static_cast<float>(-16 * std::sin(radians)), 5,
            static_cast<float>(16 * std::cos(radians))};
}

inline QVector3D clamp_camera_height(QVector3D position, float floor) {
    position.setY(std::max(position.y(), floor));
    return position;
}

inline double orbit_angle(double current, double elapsed, bool paused) {
    return paused ? current : std::fmod(current + 10 * std::clamp(elapsed, 0.0, .05), 360.0);
}

inline QVector3D attitude_to_euler(double roll, double pitch, double heading) {
    return {static_cast<float>(pitch), static_cast<float>(-heading), static_cast<float>(-roll)};
}
} // namespace aerocommand::presentation
