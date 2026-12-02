#pragma once
#include <QObject>
#include <QString>
#include <QtQml/qqmlregistration.h>
#include <aerocommand/application/live_telemetry.hpp>

namespace aerocommand::presentation {
class TelemetryViewModel : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(TelemetryViewModel)
    QML_UNCREATABLE("Created by the Ground Control composition root")
    Q_PROPERTY(QString telemetryState READ telemetryState NOTIFY telemetryStateChanged)
    Q_PROPERTY(bool hasTelemetry READ hasTelemetry NOTIFY hasTelemetryChanged)
    Q_PROPERTY(QString error READ error NOTIFY errorChanged)
    Q_PROPERTY(quint32 aircraftId READ aircraftId NOTIFY aircraftIdChanged)
    Q_PROPERTY(quint32 sequence READ sequence NOTIFY sequenceChanged)
    Q_PROPERTY(double simulationTime READ simulationTime NOTIFY simulationTimeChanged)
    Q_PROPERTY(double latitude READ latitude NOTIFY latitudeChanged)
    Q_PROPERTY(double longitude READ longitude NOTIFY longitudeChanged)
    Q_PROPERTY(double altitude READ altitude NOTIFY altitudeChanged)
    Q_PROPERTY(double groundSpeed READ groundSpeed NOTIFY groundSpeedChanged)
    Q_PROPERTY(double verticalSpeed READ verticalSpeed NOTIFY verticalSpeedChanged)
    Q_PROPERTY(double heading READ heading NOTIFY headingChanged)
    Q_PROPERTY(double roll READ roll NOTIFY rollChanged)
    Q_PROPERTY(double pitch READ pitch NOTIFY pitchChanged)
    Q_PROPERTY(double yaw READ yaw NOTIFY yawChanged)
    Q_PROPERTY(double battery READ battery NOTIFY batteryChanged)
    Q_PROPERTY(double temperature READ temperature NOTIFY temperatureChanged)
    Q_PROPERTY(int gpsSatellites READ gpsSatellites NOTIFY gpsSatellitesChanged)
    Q_PROPERTY(QString flightMode READ flightMode NOTIFY flightModeChanged)
    Q_PROPERTY(QString systemStatus READ systemStatus NOTIFY systemStatusChanged)
    Q_PROPERTY(quint64 validPackets READ validPackets NOTIFY validPacketsChanged)
    Q_PROPERTY(quint64 invalidPackets READ invalidPackets NOTIFY invalidPacketsChanged)
  public:
    explicit TelemetryViewModel(QObject *parent = nullptr) : QObject{parent} {}
    void refresh(const application::TelemetrySnapshot &snapshot);
    Q_INVOKABLE double packetAgeMs() const;
    [[nodiscard]] QString telemetryState() const { return telemetryState_; }
    [[nodiscard]] bool hasTelemetry() const { return hasTelemetry_; }
    [[nodiscard]] QString error() const { return error_; }
    [[nodiscard]] quint32 aircraftId() const { return aircraftId_; }
    [[nodiscard]] quint32 sequence() const { return sequence_; }
    [[nodiscard]] double simulationTime() const { return simulationTime_; }
    [[nodiscard]] double latitude() const { return latitude_; }
    [[nodiscard]] double longitude() const { return longitude_; }
    [[nodiscard]] double altitude() const { return altitude_; }
    [[nodiscard]] double groundSpeed() const { return groundSpeed_; }
    [[nodiscard]] double verticalSpeed() const { return verticalSpeed_; }
    [[nodiscard]] double heading() const { return heading_; }
    [[nodiscard]] double roll() const { return roll_; }
    [[nodiscard]] double pitch() const { return pitch_; }
    [[nodiscard]] double yaw() const { return yaw_; }
    [[nodiscard]] double battery() const { return battery_; }
    [[nodiscard]] double temperature() const { return temperature_; }
    [[nodiscard]] int gpsSatellites() const { return gpsSatellites_; }
    [[nodiscard]] QString flightMode() const { return flightMode_; }
    [[nodiscard]] QString systemStatus() const { return systemStatus_; }
    [[nodiscard]] quint64 validPackets() const { return validPackets_; }
    [[nodiscard]] quint64 invalidPackets() const { return invalidPackets_; }
  signals:
    void telemetryStateChanged();
    void hasTelemetryChanged();
    void errorChanged();
    void aircraftIdChanged();
    void sequenceChanged();
    void simulationTimeChanged();
    void latitudeChanged();
    void longitudeChanged();
    void altitudeChanged();
    void groundSpeedChanged();
    void verticalSpeedChanged();
    void headingChanged();
    void rollChanged();
    void pitchChanged();
    void yawChanged();
    void batteryChanged();
    void temperatureChanged();
    void gpsSatellitesChanged();
    void flightModeChanged();
    void systemStatusChanged();
    void validPacketsChanged();
    void invalidPacketsChanged();
    // Published after every field from the snapshot has been applied.
    void snapshotApplied();

  private:
    QString telemetryState_{QStringLiteral("Waiting")};
    bool hasTelemetry_{false};
    QString error_;
    quint32 aircraftId_{0};
    quint32 sequence_{0};
    double simulationTime_{0};
    double latitude_{0};
    double longitude_{0};
    double altitude_{0};
    double groundSpeed_{0};
    double verticalSpeed_{0};
    double heading_{0};
    double roll_{0};
    double pitch_{0};
    double yaw_{0};
    double battery_{0};
    double temperature_{0};
    int gpsSatellites_{0};
    QString flightMode_;
    QString systemStatus_;
    std::optional<application::ReceiptClock::time_point> receivedAt_;
    quint64 validPackets_{0};
    quint64 invalidPackets_{0};
};
} // namespace aerocommand::presentation
