#pragma once

#include <QVector3D>
#include <QtQmlIntegration/qqmlintegration.h>
#include <QtQuick3D/QQuick3DGeometry>

namespace aerocommand::presentation {
class ScenePolylineGeometry : public QQuick3DGeometry {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(QList<QVector3D> points READ points WRITE setPoints NOTIFY polylineChanged)
    Q_PROPERTY(float width READ width WRITE setWidth NOTIFY polylineChanged)

    Q_PROPERTY(QVector3D exclusionCenter READ exclusionCenter WRITE setExclusionCenter NOTIFY
                   polylineChanged)
    Q_PROPERTY(
        float exclusionRadius READ exclusionRadius WRITE setExclusionRadius NOTIFY polylineChanged)

  public:
    static constexpr qsizetype pointLimit = 2000;
    explicit ScenePolylineGeometry(QQuick3DObject *parent = nullptr);
    QList<QVector3D> points() const { return points_; }
    float width() const { return width_; }
    void setPoints(const QList<QVector3D> &points);
    void setWidth(float width);
    QVector3D exclusionCenter() const { return exclusionCenter_; }
    float exclusionRadius() const { return exclusionRadius_; }
    void setExclusionCenter(QVector3D center);
    void setExclusionRadius(float radius);

  signals:
    void polylineChanged();

  private:
    void rebuild();
    QList<QVector3D> points_;
    QVector3D exclusionCenter_;
    float exclusionRadius_ = 0;
    float width_ = .45F;
};
} // namespace aerocommand::presentation
