#include "telemetry_view_model.hpp"
#include <QMetaProperty>
#include <array>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>

using aerocommand::application::TelemetryFreshness;
using aerocommand::application::TelemetrySnapshot;
using aerocommand::presentation::TelemetryViewModel;

TEST_CASE("ViewModel exposes read-only physical measurements and metadata") {
    std::array<unsigned, 22> notifications{};
    TelemetryViewModel model;
    const std::array notify_signals = {&TelemetryViewModel::telemetryStateChanged,
                                       &TelemetryViewModel::hasTelemetryChanged,
                                       &TelemetryViewModel::errorChanged,
                                       &TelemetryViewModel::aircraftIdChanged,
                                       &TelemetryViewModel::sequenceChanged,
                                       &TelemetryViewModel::simulationTimeChanged,
                                       &TelemetryViewModel::latitudeChanged,
                                       &TelemetryViewModel::longitudeChanged,
                                       &TelemetryViewModel::altitudeChanged,
                                       &TelemetryViewModel::groundSpeedChanged,
                                       &TelemetryViewModel::verticalSpeedChanged,
                                       &TelemetryViewModel::headingChanged,
                                       &TelemetryViewModel::rollChanged,
                                       &TelemetryViewModel::pitchChanged,
                                       &TelemetryViewModel::yawChanged,
                                       &TelemetryViewModel::batteryChanged,
                                       &TelemetryViewModel::temperatureChanged,
                                       &TelemetryViewModel::gpsSatellitesChanged,
                                       &TelemetryViewModel::flightModeChanged,
                                       &TelemetryViewModel::systemStatusChanged,
                                       &TelemetryViewModel::validPacketsChanged,
                                       &TelemetryViewModel::invalidPacketsChanged};
    for (std::size_t i = 0; i < notify_signals.size(); ++i) {
        QObject::connect(&model, notify_signals[i], &model, [&, i] { ++notifications[i]; });
    }
    CHECK(model.telemetryState() == QStringLiteral("Waiting"));
    CHECK(!model.hasTelemetry());
    TelemetrySnapshot snapshot;
    auto &p = snapshot.packet.emplace();
    p.aircraft_id = 42;
    p.metadata = {17, 12345678};
    p.latitude_e7 = 411234567;
    p.longitude_e7 = -291234567;
    p.altitude_mm = 123450;
    p.ground_speed_mmps = 12340;
    p.vertical_speed_mmps = -2340;
    p.heading_cd = 12345;
    p.roll_cd = -1234;
    p.pitch_cd = 2345;
    p.yaw_cd = 34567;
    p.battery_permille = 876;
    p.temperature_cd = -1234;
    p.gps_satellites = 12;
    p.flight_mode = aerocommand::telemetry::FlightMode::GentleTurn;
    p.system_status = aerocommand::telemetry::SystemStatus::Active;
    snapshot.freshness = TelemetryFreshness::Live;
    snapshot.valid_packets = 3;
    snapshot.invalid_packets = 2;
    model.refresh(snapshot);
    CHECK(model.hasTelemetry());
    CHECK(model.telemetryState() == QStringLiteral("Live"));
    CHECK(model.aircraftId() == 42);
    CHECK(model.sequence() == 17);
    CHECK(model.simulationTime() == Catch::Approx(12.345678));
    CHECK(model.latitude() == Catch::Approx(41.1234567));
    CHECK(model.longitude() == Catch::Approx(-29.1234567));
    CHECK(model.altitude() == Catch::Approx(123.45));
    CHECK(model.groundSpeed() == Catch::Approx(12.34));
    CHECK(model.verticalSpeed() == Catch::Approx(-2.34));
    CHECK(model.heading() == Catch::Approx(123.45));
    CHECK(model.roll() == Catch::Approx(-12.34));
    CHECK(model.pitch() == Catch::Approx(23.45));
    CHECK(model.yaw() == Catch::Approx(345.67));
    CHECK(model.battery() == Catch::Approx(87.6));
    CHECK(model.temperature() == Catch::Approx(-12.34));
    CHECK(model.gpsSatellites() == 12);
    CHECK(model.flightMode() == QStringLiteral("GentleTurn"));
    CHECK(model.systemStatus() == QStringLiteral("Active"));
    CHECK(model.validPackets() == 3);
    CHECK(model.invalidPackets() == 2);
    for (std::size_t i = 0; i < notifications.size(); ++i) {
        CHECK(notifications[i] == (i == 2 ? 0 : 1));
    }
    const auto before = notifications;
    model.refresh(snapshot);
    CHECK(notifications == before);
    snapshot.freshness = TelemetryFreshness::Stopped;
    snapshot.error = "Receiver failed";
    model.refresh(snapshot);
    CHECK(notifications[0] == 2);
    CHECK(notifications[2] == 1);
    for (std::size_t i = 1; i < notifications.size(); ++i) {
        if (i != 2) {
            CHECK(notifications[i] == before[i]);
        }
    }
    const auto stopped = notifications;
    model.refresh(snapshot);
    CHECK(notifications == stopped);
    const auto *meta = model.metaObject();
    for (int i = meta->propertyOffset(); i < meta->propertyCount(); ++i) {
        CHECK(meta->property(i).isReadable());
        CHECK(!meta->property(i).isWritable());
        CHECK(meta->property(i).hasNotifySignal());
    }
}

TEST_CASE("ViewModel emits notifications only for changed values") {
    TelemetryViewModel model;
    int altitude_changes = 0;
    int sequence_changes = 0;
    int state_changes = 0;
    QObject::connect(&model, &TelemetryViewModel::altitudeChanged, &model,
                     [&] { ++altitude_changes; });
    QObject::connect(&model, &TelemetryViewModel::sequenceChanged, &model,
                     [&] { ++sequence_changes; });
    QObject::connect(&model, &TelemetryViewModel::telemetryStateChanged, &model,
                     [&] { ++state_changes; });
    TelemetrySnapshot snapshot;
    snapshot.packet.emplace().altitude_mm = 1000;
    snapshot.packet->metadata.sequence = 7;
    snapshot.freshness = TelemetryFreshness::Live;
    model.refresh(snapshot);
    model.refresh(snapshot);
    CHECK(altitude_changes == 1);
    CHECK(sequence_changes == 1);
    CHECK(state_changes == 1);
    snapshot.packet->altitude_mm = 2000;
    model.refresh(snapshot);
    CHECK(altitude_changes == 2);
    CHECK(sequence_changes == 1);
    ++snapshot.packet->metadata.sequence;
    model.refresh(snapshot);
    CHECK(sequence_changes == 2);
    CHECK(altitude_changes == 2);
    snapshot.freshness = TelemetryFreshness::Stale;
    model.refresh(snapshot);
    CHECK(state_changes == 2);
    CHECK(model.altitude() == 2.0);
    snapshot.freshness = TelemetryFreshness::Stopped;
    snapshot.error = "Receive failed";
    model.refresh(snapshot);
    CHECK(model.telemetryState() == QStringLiteral("Stopped"));
    CHECK(model.error() == QStringLiteral("Receive failed"));
    CHECK(model.hasTelemetry());
    CHECK(model.altitude() == 2.0);
}

TEST_CASE("ViewModel preserves uint32 identities and bounds presentation diagnostics") {
    TelemetryViewModel model;
    TelemetrySnapshot snapshot;
    auto &p = snapshot.packet.emplace();
    p.aircraft_id = UINT32_MAX;
    p.metadata = {UINT32_MAX, UINT64_MAX};
    snapshot.freshness = TelemetryFreshness::Stopped;
    snapshot.error = "<b>" + std::string(600, 'x') + "</b>";
    model.refresh(snapshot);
    CHECK(model.aircraftId() == UINT32_MAX);
    CHECK(model.sequence() == UINT32_MAX);
    CHECK(model.property("aircraftId").toULongLong() == UINT32_MAX);
    CHECK(model.property("sequence").toULongLong() == UINT32_MAX);
    CHECK(std::isfinite(model.simulationTime()));
    CHECK(model.simulationTime() == Catch::Approx(18446744073709.551).epsilon(1e-12));
    CHECK(model.error().size() == 512);
    CHECK(model.error().startsWith(QStringLiteral("<b>")));
}

TEST_CASE("ViewModel maps every supported flight mode and system status") {
    TelemetryViewModel model;
    TelemetrySnapshot snapshot;
    snapshot.packet.emplace();
    using aerocommand::telemetry::FlightMode;
    using aerocommand::telemetry::SystemStatus;
    const std::pair<FlightMode, QString> modes[] = {
        {FlightMode::Idle, "Idle"},       {FlightMode::Climb, "Climb"},
        {FlightMode::Cruise, "Cruise"},   {FlightMode::GentleTurn, "GentleTurn"},
        {FlightMode::Descent, "Descent"}, {FlightMode::Landed, "Landed"}};
    for (const auto &[mode, label] : modes) {
        snapshot.packet->flight_mode = mode;
        model.refresh(snapshot);
        CHECK(model.flightMode() == label);
    }
    const std::pair<SystemStatus, QString> statuses[] = {{SystemStatus::Standby, "Standby"},
                                                         {SystemStatus::Active, "Active"},
                                                         {SystemStatus::Completed, "Completed"}};
    for (const auto &[status, label] : statuses) {
        snapshot.packet->system_status = status;
        model.refresh(snapshot);
        CHECK(model.systemStatus() == label);
    }
}
