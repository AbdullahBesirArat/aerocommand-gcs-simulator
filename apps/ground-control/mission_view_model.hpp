#pragma once
#include <QAbstractListModel>
#include <QGeoCoordinate>
#include <QList>
#include <QtQml/qqmlregistration.h>
#include <aerocommand/application/mission_read_model.hpp>
#include <cstdint>
#include <optional>

namespace aerocommand::presentation {
class MissionViewModel : public QAbstractListModel {
    Q_OBJECT
    QML_NAMED_ELEMENT(MissionViewModel)
    QML_UNCREATABLE("Owned by the Ground Control composition root")
    Q_PROPERTY(bool hasMission READ hasMission NOTIFY missionChanged)
    Q_PROPERTY(quint32 missionId READ missionId NOTIFY missionChanged)
    Q_PROPERTY(QString missionName READ missionName NOTIFY missionChanged)
    Q_PROPERTY(int waypointCount READ rowCount NOTIFY missionChanged)
    Q_PROPERTY(double totalDistanceMeters READ totalDistanceMeters NOTIFY missionChanged)
    Q_PROPERTY(QList<QGeoCoordinate> routeCoordinates READ routeCoordinates NOTIFY missionChanged)
  public:
    enum Role : std::uint16_t {
        WaypointIdRole = Qt::UserRole + 1,
        SequenceRole,
        CoordinateRole,
        LatitudeRole,
        LongitudeRole,
        AltitudeRole,
        SpeedRole,
        ActionRole,
        SegmentDistanceRole,
        CumulativeDistanceRole
    };
    explicit MissionViewModel(QObject *parent = nullptr) : QAbstractListModel{parent} {}
    // C++ loading boundary only: not invokable or writable from QML.
    void replace(application::MissionReadModel snapshot);
    void clear();
    [[nodiscard]] bool hasMission() const { return snapshot_.has_value(); }
    [[nodiscard]] quint32 missionId() const { return snapshot_ ? snapshot_->mission_id() : 0; }
    [[nodiscard]] QString missionName() const;
    [[nodiscard]] double totalDistanceMeters() const;
    [[nodiscard]] QList<QGeoCoordinate> routeCoordinates() const { return route_; }
    [[nodiscard]] int rowCount(const QModelIndex &parent = {}) const override;
    [[nodiscard]] QVariant data(const QModelIndex &index, int role) const override;
    [[nodiscard]] QHash<int, QByteArray> roleNames() const override;
  signals:
    void missionChanged();

  private:
    std::optional<application::MissionReadModel> snapshot_;
    QList<QGeoCoordinate> route_;
    QList<double> cumulativeDistances_;
};
} // namespace aerocommand::presentation
