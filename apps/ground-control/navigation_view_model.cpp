#include "navigation_view_model.hpp"
#include "scene3d/scene_frame_math.hpp"
#include <QThread>
#include <cmath>

namespace aerocommand::presentation {
QGeoCoordinate NavigationViewModel::offsetCoordinate(const QGeoCoordinate &origin, double east,
                                                     double north) const {
    if (!origin.isValid()) {
        return {};
    }
    const auto position =
        geographic_position({east, north}, {origin.latitude(), origin.longitude()});
    return {position.latitude, position.longitude};
}

void NavigationViewModel::observe(const PositionObservation &observation) {
    Q_ASSERT(QThread::currentThread() == thread());
    if (!observation.hasTelemetry || observation.aircraftId == 0 ||
        !std::isfinite(observation.latitude) || !std::isfinite(observation.longitude) ||
        observation.latitude < -90 || observation.latitude > 90 || observation.longitude < -180 ||
        observation.longitude > 180 || !std::isfinite(observation.heading) ||
        observation.heading < 0 || observation.heading >= 360) {
        return;
    }
    const QGeoCoordinate coordinate{observation.latitude,
                                    observation.longitude == 180 ? -180 : observation.longitude};
    const bool newAircraft = !hasPosition() || aircraftId_ != observation.aircraftId;
    if (!newAircraft && sequence_ == observation.sequence) {
        return;
    }
    if (newAircraft) {
        aircraftId_ = observation.aircraftId;
        origin_ = coordinate;
        trail_.clear();
    }
    sequence_ = observation.sequence; // Equality only: wrap and arrival order remain valid.
    const bool moved = current_ != coordinate;
    const bool headingChanged = heading_ != observation.heading;
    current_ = coordinate;
    heading_ = observation.heading;
    const bool appended = trail_.isEmpty() || trail_.constLast() != coordinate;
    if (appended) {
        if (trail_.size() == trailCapacity) {
            trail_.removeFirst();
        }
        trail_.append(coordinate);
    }
    // All state is coherent before either notification; no mixed lat/lon observations.
    if (newAircraft || moved || headingChanged) {
        emit positionChanged();
    }
    if (appended) {
        emit trailChanged();
    }
}
} // namespace aerocommand::presentation
