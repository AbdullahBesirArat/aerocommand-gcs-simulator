#pragma once
#include <QGeoCoordinate>
#include <QList>
#include <QObject>
#include <QtQml/qqmlregistration.h>

namespace aerocommand::presentation {
// One completed presentation snapshot, already converted to physical units.
struct PositionObservation {
    bool hasTelemetry{};
    quint32 aircraftId{};
    quint32 sequence{};
    double latitude{};
    double longitude{};
    double heading{};
};

class NavigationViewModel : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(NavigationViewModel)
    QML_UNCREATABLE("Created by the Ground Control composition root")
    Q_PROPERTY(bool hasPosition READ hasPosition NOTIFY positionChanged)
    Q_PROPERTY(QGeoCoordinate currentCoordinate READ currentCoordinate NOTIFY positionChanged)
    Q_PROPERTY(QGeoCoordinate originCoordinate READ originCoordinate NOTIFY positionChanged)
    Q_PROPERTY(quint32 aircraftId READ aircraftId NOTIFY positionChanged)
    Q_PROPERTY(double heading READ heading NOTIFY positionChanged)
    Q_PROPERTY(QList<QGeoCoordinate> trailCoordinates READ trailCoordinates NOTIFY trailChanged)
    Q_PROPERTY(int trailPointCount READ trailPointCount NOTIFY trailChanged)
  public:
    static constexpr int trailCapacity = 1024;
    explicit NavigationViewModel(QObject *parent = nullptr) : QObject{parent} {}
    Q_INVOKABLE QGeoCoordinate offsetCoordinate(const QGeoCoordinate &origin, double east,
                                                double north) const;
    void observe(const PositionObservation &observation);
    [[nodiscard]] bool hasPosition() const { return current_.isValid(); }
    [[nodiscard]] QGeoCoordinate currentCoordinate() const { return current_; }
    [[nodiscard]] QGeoCoordinate originCoordinate() const { return origin_; }
    [[nodiscard]] quint32 aircraftId() const { return aircraftId_; }
    [[nodiscard]] double heading() const { return heading_; }
    [[nodiscard]] const QList<QGeoCoordinate> &trailCoordinates() const { return trail_; }
    [[nodiscard]] int trailPointCount() const { return static_cast<int>(trail_.size()); }
  signals:
    void positionChanged();
    void trailChanged();

  private:
    QGeoCoordinate current_;
    QGeoCoordinate origin_;
    QList<QGeoCoordinate> trail_;
    quint32 aircraftId_{};
    quint32 sequence_{};
    double heading_{};
};
} // namespace aerocommand::presentation
