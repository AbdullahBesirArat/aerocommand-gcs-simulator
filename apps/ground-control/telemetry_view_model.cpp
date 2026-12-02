#include "telemetry_view_model.hpp"
#include <QThread>
#include <stdexcept>

namespace aerocommand::presentation {
namespace {
QString label(application::TelemetryFreshness state) {
    switch (state) {
    case application::TelemetryFreshness::Waiting:
        return QStringLiteral("Waiting");
    case application::TelemetryFreshness::Live:
        return QStringLiteral("Live");
    case application::TelemetryFreshness::Stale:
        return QStringLiteral("Stale");
    case application::TelemetryFreshness::Stopped:
        return QStringLiteral("Stopped");
    }
    throw std::logic_error{"Unknown freshness state"};
}
QString label(telemetry::FlightMode mode) {
    switch (mode) {
    case telemetry::FlightMode::Idle:
        return QStringLiteral("Idle");
    case telemetry::FlightMode::Climb:
        return QStringLiteral("Climb");
    case telemetry::FlightMode::Cruise:
        return QStringLiteral("Cruise");
    case telemetry::FlightMode::GentleTurn:
        return QStringLiteral("GentleTurn");
    case telemetry::FlightMode::Descent:
        return QStringLiteral("Descent");
    case telemetry::FlightMode::Landed:
        return QStringLiteral("Landed");
    }
    throw std::logic_error{"Unknown flight mode"};
}
QString label(telemetry::SystemStatus status) {
    switch (status) {
    case telemetry::SystemStatus::Standby:
        return QStringLiteral("Standby");
    case telemetry::SystemStatus::Active:
        return QStringLiteral("Active");
    case telemetry::SystemStatus::Completed:
        return QStringLiteral("Completed");
    }
    throw std::logic_error{"Unknown system status"};
}
} // namespace
double TelemetryViewModel::packetAgeMs() const {
    if (!receivedAt_) {
        return -1;
    }
    const auto age = application::ReceiptClock::now() - *receivedAt_;
    return std::chrono::duration<double, std::milli>(age).count();
}

void TelemetryViewModel::refresh(const application::TelemetrySnapshot &snapshot) {
    Q_ASSERT(QThread::currentThread() == thread());
    receivedAt_ = snapshot.received_at;
    if (const auto value = label(snapshot.freshness); telemetryState_ != value) {
        telemetryState_ = value;
        emit telemetryStateChanged();
    }
    if (const auto value = snapshot.packet.has_value(); hasTelemetry_ != value) {
        hasTelemetry_ = value;
        emit hasTelemetryChanged();
    }
    // Bound diagnostics at the presentation boundary; never interpret them as rich content.
    if (const auto value = QString::fromStdString(snapshot.error).left(512); error_ != value) {
        error_ = value;
        emit errorChanged();
    }
    if (const auto value = snapshot.valid_packets; validPackets_ != value) {
        validPackets_ = value;
        emit validPacketsChanged();
    }
    if (const auto value = snapshot.invalid_packets; invalidPackets_ != value) {
        invalidPackets_ = value;
        emit invalidPacketsChanged();
    }
    if (!snapshot.packet) {
        emit snapshotApplied();
        return;
    }
    const auto &p = *snapshot.packet;
    if (const auto value = p.aircraft_id; aircraftId_ != value) {
        aircraftId_ = value;
        emit aircraftIdChanged();
    }
    if (const auto value = p.metadata.sequence; sequence_ != value) {
        sequence_ = value;
        emit sequenceChanged();
    }
    if (const auto value = static_cast<double>(p.metadata.simulation_time_us) / 1e6;
        simulationTime_ != value) {
        simulationTime_ = value;
        emit simulationTimeChanged();
    }
    if (const auto value = p.latitude_e7 / 1e7; latitude_ != value) {
        latitude_ = value;
        emit latitudeChanged();
    }
    if (const auto value = p.longitude_e7 / 1e7; longitude_ != value) {
        longitude_ = value;
        emit longitudeChanged();
    }
    if (const auto value = p.altitude_mm / 1000.0; altitude_ != value) {
        altitude_ = value;
        emit altitudeChanged();
    }
    if (const auto value = p.ground_speed_mmps / 1000.0; groundSpeed_ != value) {
        groundSpeed_ = value;
        emit groundSpeedChanged();
    }
    if (const auto value = p.vertical_speed_mmps / 1000.0; verticalSpeed_ != value) {
        verticalSpeed_ = value;
        emit verticalSpeedChanged();
    }
    if (const auto value = p.heading_cd / 100.0; heading_ != value) {
        heading_ = value;
        emit headingChanged();
    }
    if (const auto value = p.roll_cd / 100.0; roll_ != value) {
        roll_ = value;
        emit rollChanged();
    }
    if (const auto value = p.pitch_cd / 100.0; pitch_ != value) {
        pitch_ = value;
        emit pitchChanged();
    }
    if (const auto value = p.yaw_cd / 100.0; yaw_ != value) {
        yaw_ = value;
        emit yawChanged();
    }
    if (const auto value = p.battery_permille / 10.0; battery_ != value) {
        battery_ = value;
        emit batteryChanged();
    }
    if (const auto value = p.temperature_cd / 100.0; temperature_ != value) {
        temperature_ = value;
        emit temperatureChanged();
    }
    if (const auto value = p.gps_satellites; gpsSatellites_ != value) {
        gpsSatellites_ = value;
        emit gpsSatellitesChanged();
    }
    if (const auto value = label(p.flight_mode); flightMode_ != value) {
        flightMode_ = value;
        emit flightModeChanged();
    }
    if (const auto value = label(p.system_status); systemStatus_ != value) {
        systemStatus_ = value;
        emit systemStatusChanged();
    }
    emit snapshotApplied();
}
} // namespace aerocommand::presentation
