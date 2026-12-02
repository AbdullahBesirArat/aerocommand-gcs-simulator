#include "polyline_geometry.hpp"
#include "mesh.hpp"
#include <cmath>

namespace aerocommand::presentation {
ScenePolylineGeometry::ScenePolylineGeometry(QQuick3DObject *parent) : QQuick3DGeometry(parent) {}

void ScenePolylineGeometry::setPoints(const QList<QVector3D> &points) {
    const auto bounded = points.first(qMin(pointLimit, points.size()));
    if (points_ != bounded) {
        points_ = bounded;
        rebuild();
    }
}

void ScenePolylineGeometry::setWidth(float width) {
    if (!std::isfinite(width))
        return;
    width = qBound(.01F, width, 20.0F);
    if (width_ != width) {
        width_ = width;
        rebuild();
    }
}

void ScenePolylineGeometry::setExclusionCenter(QVector3D center) {
    if (exclusionCenter_ != center) {
        exclusionCenter_ = center;
        if (exclusionRadius_ > 0)
            rebuild();
    }
}

void ScenePolylineGeometry::setExclusionRadius(float radius) {
    if (std::isfinite(radius) && radius >= 0 && exclusionRadius_ != radius) {
        exclusionRadius_ = radius;
        rebuild();
    }
}

void ScenePolylineGeometry::rebuild() {
    Mesh mesh;
    const auto finite = [](QVector3D v) {
        return std::isfinite(v.x()) && std::isfinite(v.y()) && std::isfinite(v.z());
    };
    const auto append = [&](QVector3D a, QVector3D b) {
        if (!finite(a) || !finite(b) || a == b)
            return;
        const auto forward = (b - a).normalized();
        const QVector3D reference =
            std::abs(forward.y()) < .95F ? QVector3D{0, 1, 0} : QVector3D{1, 0, 0};
        const auto side = QVector3D::normal(forward, reference) * (width_ / 2);
        const auto up = QVector3D::normal(side, forward) * (width_ / 2);
        const std::array offsets{side + up, side - up, -side - up, -side + up};
        for (std::size_t face = 0; face < offsets.size(); ++face) {
            const auto c = offsets[face];
            const auto next = offsets[(face + 1) % offsets.size()];
            mesh.quad(a + c, a + next, b + next, b + c);
        }
    };
    for (qsizetype i = 1; i < points_.size(); ++i) {
        const auto a = points_[i - 1];
        const auto b = points_[i];
        const auto delta = b - a;
        const float length = delta.length();
        if (exclusionRadius_ > 0 && length > 0 && finite(a) && finite(b)) {
            const auto direction = delta / length;
            const auto fromCenter = a - exclusionCenter_;
            const auto projected = QVector3D::dotProduct(fromCenter, direction);
            const auto radius = exclusionRadius_ + width_;
            const auto distanceSquared = (fromCenter - direction * projected).lengthSquared();
            if (distanceSquared < radius * radius) {
                const auto halfChord = std::sqrt(radius * radius - distanceSquared);
                const auto enter = -projected - halfChord;
                const auto exit = -projected + halfChord;
                if (enter < length && exit > 0) {
                    if (enter > 0)
                        append(a, a + direction * enter);
                    if (exit < length)
                        append(a + direction * exit, b);
                    continue;
                }
            }
        }
        append(a, b);
    }
    mesh.upload(*this);
    update();
    emit polylineChanged();
}
} // namespace aerocommand::presentation
