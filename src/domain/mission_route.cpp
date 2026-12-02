#include <aerocommand/domain/geodesy.hpp>
#include <aerocommand/domain/mission_route.hpp>
#include <algorithm>
#include <cmath>
#include <numbers>

namespace aerocommand::domain {
double surface_distance_meters(const GeoPosition &from, const GeoPosition &to) {
    constexpr double radians_per_degree = std::numbers::pi / 180.0;
    const double latitude_delta =
        (to.latitude_degrees() - from.latitude_degrees()) * radians_per_degree;
    const double longitude_delta =
        std::remainder(to.longitude_degrees() - from.longitude_degrees(), 360.0) *
        radians_per_degree;
    const double sin_latitude = std::sin(latitude_delta / 2);
    const double sin_longitude = std::sin(longitude_delta / 2);
    const double haversine = std::clamp(
        sin_latitude * sin_latitude + std::cos(from.latitude_degrees() * radians_per_degree) *
                                          std::cos(to.latitude_degrees() * radians_per_degree) *
                                          sin_longitude * sin_longitude,
        0.0, 1.0);
    return 2 * earth_radius_meters * std::atan2(std::sqrt(haversine), std::sqrt(1 - haversine));
}

std::vector<RouteSegment> route_segments(const Mission &mission) {
    const auto &points = mission.waypoints();
    std::vector<RouteSegment> result;
    if (!points.empty()) {
        result.reserve(points.size() - 1);
    }
    for (std::size_t i = 1; i < points.size(); ++i) {
        result.push_back({points[i - 1].id(), points[i].id(),
                          surface_distance_meters(points[i - 1].position(), points[i].position())});
    }
    return result;
}

double total_route_distance_meters(const Mission &mission) {
    double total = 0;
    for (const auto &segment : route_segments(mission)) {
        total += segment.distance_meters;
    }
    return total;
}
} // namespace aerocommand::domain
