#pragma once
#include <aerocommand/domain/mission.hpp>
#include <vector>

namespace aerocommand::domain {
struct RouteSegment {
    WaypointId from;
    WaypointId to;
    double distance_meters;
};
// Horizontal great-circle distance. Altitude is metadata and never contributes.
[[nodiscard]] double surface_distance_meters(const GeoPosition &from, const GeoPosition &to);
// Exactly N-1 ordered segments for N>0; no session-origin or implicit closure leg.
[[nodiscard]] std::vector<RouteSegment> route_segments(const Mission &mission);
[[nodiscard]] double total_route_distance_meters(const Mission &mission);
} // namespace aerocommand::domain
