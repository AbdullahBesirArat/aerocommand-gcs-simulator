#include "scene_frame.hpp"
#include "scene_frame_math.hpp"

namespace aerocommand::presentation {
QVector3D SceneFrame::position(const QGeoCoordinate &coordinate, double altitude,
                               const QGeoCoordinate &origin) const {
    if (!coordinate.isValid() || !origin.isValid() || !std::isfinite(altitude))
        return {};
    return scene_position({coordinate.latitude(), coordinate.longitude()}, altitude,
                          {origin.latitude(), origin.longitude()});
}

QVector3D SceneFrame::chaseOffset(double heading) const {
    return chase_offset(heading);
}

QVector3D SceneFrame::clampCameraHeight(QVector3D position, float floor) const {
    return clamp_camera_height(position, floor);
}

double SceneFrame::orbitAngle(double current, double elapsed, bool paused) const {
    return orbit_angle(current, elapsed, paused);
}

QQuaternion SceneFrame::interpolateRotation(const QQuaternion &from, const QQuaternion &to,
                                            double progress) const {
    return QQuaternion::slerp(from, to, static_cast<float>(progress));
}

QVector3D SceneFrame::attitude(double roll, double pitch, double heading) const {
    return attitude_to_euler(roll, pitch, heading);
}

QList<QVector3D> SceneFrame::route(const MissionViewModel *mission,
                                   const QGeoCoordinate &origin) const {
    QList<QVector3D> points;
    if (!mission || !origin.isValid())
        return points;
    const auto coordinates = mission->routeCoordinates();
    points.reserve(coordinates.size());
    for (qsizetype i = 0; i < coordinates.size(); ++i) {
        const auto altitude =
            mission->data(mission->index(static_cast<int>(i), 0), MissionViewModel::AltitudeRole)
                .toDouble();
        points.append(position(coordinates[i], altitude, origin));
    }
    return points;
}
} // namespace aerocommand::presentation
