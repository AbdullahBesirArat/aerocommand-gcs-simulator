#include <aerocommand/domain/geodesy.hpp>
#include <aerocommand/domain/motion.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>
#include <stdexcept>

namespace aerocommand::domain {

GeoPosition advance_position(const GeoPosition &position, const Velocity &velocity,
                             std::chrono::duration<double> dt) {
    const double seconds = dt.count();
    if (!std::isfinite(seconds) || seconds < 0.0) {
        throw std::invalid_argument{"Motion timestep must be finite and nonnegative"};
    }
    if (seconds == 0.0) {
        return position;
    }
    const double distance_meters = velocity.ground_speed_mps() * seconds;
    const double altitude_meters =
        position.altitude_meters() + velocity.vertical_speed_mps() * seconds;
    if (!std::isfinite(distance_meters) || !std::isfinite(altitude_meters)) {
        throw std::invalid_argument{"Motion exceeds finite numeric range"};
    }
    if (distance_meters == 0.0) {
        return {position.latitude_degrees(), position.longitude_degrees(),
                std::max(0.0, altitude_meters)};
    }

    constexpr double radians_per_degree = std::numbers::pi / 180.0;
    const double arc = std::fmod(distance_meters / earth_radius_meters, 2.0 * std::numbers::pi);
    const double latitude = position.latitude_degrees() * radians_per_degree;
    const double longitude = position.longitude_degrees() * radians_per_degree;
    const double bearing = velocity.heading_degrees() * radians_per_degree;
    const double sin_latitude = std::sin(latitude);
    const double cos_latitude = std::cos(latitude);
    const double sin_longitude = std::sin(longitude);
    const double cos_longitude = std::cos(longitude);
    const double sin_bearing = std::sin(bearing);
    const double cos_bearing = std::cos(bearing);
    const double sin_arc = std::sin(arc);
    const double cos_arc = std::cos(arc);

    // Rotate the unit position toward its north/east tangent by arc radians.
    // atan2(z, hypot(x, y)) retains short-step precision near poles; asin(z) does not.
    // At an exact pole, the supplied longitude defines the reference meridian.
    const double north_component = cos_bearing * sin_arc;
    const double east_component = sin_bearing * sin_arc;
    const double radial_component = cos_latitude * cos_arc - sin_latitude * north_component;
    const double x = radial_component * cos_longitude - east_component * sin_longitude;
    const double y = radial_component * sin_longitude + east_component * cos_longitude;
    const double z = sin_latitude * cos_arc + cos_latitude * north_component;
    const double next_latitude = std::atan2(z, std::hypot(x, y)) / radians_per_degree;
    const double next_longitude = std::atan2(y, x) / radians_per_degree;
    // atan2 returns [-180, 180]; GeoPosition canonicalizes the positive endpoint.
    return {next_latitude, next_longitude, std::max(0.0, altitude_meters)};
}

} // namespace aerocommand::domain
