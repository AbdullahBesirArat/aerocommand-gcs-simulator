#include "mission_view_model.hpp"
#include <QThread>
#include <utility>

namespace aerocommand::presentation {
void MissionViewModel::replace(application::MissionReadModel snapshot) {
    Q_ASSERT(QThread::currentThread() == thread());
    QList<QGeoCoordinate> route;
    QList<double> cumulativeDistances;
    double distance = 0;
    route.reserve(static_cast<qsizetype>(snapshot.waypoints().size()));
    for (const auto &point : snapshot.waypoints()) {
        distance += point.segment_distance_meters;
        cumulativeDistances.append(distance);
        route.append(QGeoCoordinate{point.latitude_degrees, point.longitude_degrees});
    }
    // Allocate/copy before reset; completed values are installed before either notification.
    beginResetModel();
    snapshot_ = std::move(snapshot);
    route_ = std::move(route);
    cumulativeDistances_ = std::move(cumulativeDistances);
    endResetModel();
    emit missionChanged();
}

void MissionViewModel::clear() {
    Q_ASSERT(QThread::currentThread() == thread());
    if (!snapshot_) {
        return;
    }
    beginResetModel();
    snapshot_.reset();
    route_.clear();
    cumulativeDistances_.clear();
    endResetModel();
    emit missionChanged();
}

QString MissionViewModel::missionName() const {
    return snapshot_ ? QString::fromStdString(snapshot_->name()) : QString{};
}
double MissionViewModel::totalDistanceMeters() const {
    return snapshot_ ? snapshot_->total_distance_meters() : 0;
}
int MissionViewModel::rowCount(const QModelIndex &parent) const {
    return parent.isValid() || !snapshot_ ? 0 : static_cast<int>(snapshot_->waypoints().size());
}
QVariant MissionViewModel::data(const QModelIndex &index, int role) const {
    if (!snapshot_ || !index.isValid() || index.model() != this || index.column() != 0 ||
        index.row() < 0 || index.row() >= rowCount()) {
        return {};
    }
    const auto &point = snapshot_->waypoints()[static_cast<std::size_t>(index.row())];
    switch (role) {
    case WaypointIdRole:
        return point.id;
    case SequenceRole:
        return point.sequence;
    case CoordinateRole:
        return QVariant::fromValue(route_[index.row()]);
    case LatitudeRole:
        return point.latitude_degrees;
    case LongitudeRole:
        return point.longitude_degrees;
    case AltitudeRole:
        return point.altitude_meters;
    case SpeedRole:
        return point.target_speed_mps;
    case ActionRole:
        return QString::fromStdString(point.action_text);
    case SegmentDistanceRole:
        return point.segment_distance_meters;
    case CumulativeDistanceRole:
        return cumulativeDistances_[index.row()];
    default:
        return {};
    }
}
QHash<int, QByteArray> MissionViewModel::roleNames() const {
    return {{WaypointIdRole, "waypointId"},
            {SequenceRole, "sequence"},
            {CoordinateRole, "geoCoordinate"},
            {LatitudeRole, "latitude"},
            {LongitudeRole, "longitude"},
            {AltitudeRole, "altitude"},
            {SpeedRole, "speed"},
            {ActionRole, "actionText"},
            {SegmentDistanceRole, "segmentDistanceMeters"},
            {CumulativeDistanceRole, "cumulativeDistanceMeters"}};
}
} // namespace aerocommand::presentation
