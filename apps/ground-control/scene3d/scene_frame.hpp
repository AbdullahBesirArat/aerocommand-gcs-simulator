#pragma once

#include "../mission_view_model.hpp"
#include <QGeoCoordinate>
#include <QObject>
#include <QQuaternion>
#include <QVector3D>
#include <QtQmlIntegration/qqmlintegration.h>

namespace aerocommand::presentation {
class SceneFrame : public QObject {
    Q_OBJECT
    QML_ELEMENT

  public:
    using QObject::QObject;
    Q_INVOKABLE QVector3D position(const QGeoCoordinate &coordinate, double altitude,
                                   const QGeoCoordinate &origin) const;
    Q_INVOKABLE QVector3D chaseOffset(double heading) const;
    Q_INVOKABLE QVector3D clampCameraHeight(QVector3D position, float floor) const;
    Q_INVOKABLE double orbitAngle(double current, double elapsed, bool paused) const;
    Q_INVOKABLE QQuaternion interpolateRotation(const QQuaternion &from, const QQuaternion &to,
                                                double progress) const;
    Q_INVOKABLE QVector3D attitude(double roll, double pitch, double heading) const;
    Q_INVOKABLE QList<QVector3D> route(const MissionViewModel *mission,
                                       const QGeoCoordinate &origin) const;
};
} // namespace aerocommand::presentation
