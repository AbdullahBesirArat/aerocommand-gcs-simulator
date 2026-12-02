#include "../unit/test_mission.hpp"
#include "mission_view_model.hpp"
#include <QMetaProperty>
#include <QPersistentModelIndex>
#include <QtTest/QAbstractItemModelTester>
#include <QtTest/QSignalSpy>
#include <catch2/catch_test_macros.hpp>
#include <cmath>

namespace {
using aerocommand::presentation::MissionViewModel;
using namespace aerocommand;
application::MissionReadModel single(std::uint32_t missionId = 2) {
    return application::MissionReadModel{domain::Mission{
        test_mission_id(missionId),
        "Single route",
        {{test_waypoint_id(UINT32_MAX), {10, 180, 25}, 12, domain::WaypointAction::Hold}}}};
}
} // namespace

TEST_CASE("Mission presentation starts empty and safely handles invalid model queries") {
    MissionViewModel model;
    QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::Fatal};
    CHECK(!(model.hasMission()));
    CHECK(model.missionId() == 0);
    CHECK(model.missionName().isEmpty());
    CHECK(model.rowCount() == 0);
    CHECK(model.totalDistanceMeters() == 0);
    CHECK(model.routeCoordinates().isEmpty());
    CHECK(!(model.data({}, MissionViewModel::WaypointIdRole).isValid()));
    CHECK(!(model.index(-1, 0).isValid()));
    CHECK(!(model.index(0, 0).isValid()));
    model.clear();
}

TEST_CASE("Mission presentation exposes stable physical waypoint roles in domain order") {
    MissionViewModel model;
    QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::Fatal};
    const auto snapshot = application::demonstration_mission();
    model.replace(snapshot);
    CHECK(model.hasMission());
    CHECK(model.missionId() == 1);
    CHECK(model.missionName() == "Aero Demo Route");
    REQUIRE(model.rowCount() == 5);
    CHECK(model.totalDistanceMeters() == snapshot.total_distance_meters());
    const auto roles = model.roleNames();
    CHECK(roles == QHash<int, QByteArray>{
                       {MissionViewModel::WaypointIdRole, "waypointId"},
                       {MissionViewModel::SequenceRole, "sequence"},
                       {MissionViewModel::CoordinateRole, "geoCoordinate"},
                       {MissionViewModel::LatitudeRole, "latitude"},
                       {MissionViewModel::LongitudeRole, "longitude"},
                       {MissionViewModel::AltitudeRole, "altitude"},
                       {MissionViewModel::SpeedRole, "speed"},
                       {MissionViewModel::ActionRole, "actionText"},
                       {MissionViewModel::SegmentDistanceRole, "segmentDistanceMeters"},
                       {MissionViewModel::CumulativeDistanceRole, "cumulativeDistanceMeters"}});
    double cumulativeDistance = 0;
    for (int i = 0; i < 5; ++i) {
        const auto index = model.index(i, 0);
        const auto &point = snapshot.waypoints()[static_cast<std::size_t>(i)];
        CHECK(model.data(index, MissionViewModel::WaypointIdRole).toUInt() == point.id);
        CHECK(model.data(index, MissionViewModel::SequenceRole).toUInt() == point.sequence);
        CHECK(model.data(index, MissionViewModel::LatitudeRole).toDouble() ==
              point.latitude_degrees);
        CHECK(model.data(index, MissionViewModel::LongitudeRole).toDouble() ==
              point.longitude_degrees);
        CHECK(model.data(index, MissionViewModel::AltitudeRole).toDouble() ==
              point.altitude_meters);
        CHECK(model.data(index, MissionViewModel::SpeedRole).toDouble() == point.target_speed_mps);
        CHECK(model.data(index, MissionViewModel::ActionRole).toString() ==
              QString::fromStdString(point.action_text));
        CHECK(model.data(index, MissionViewModel::SegmentDistanceRole).toDouble() ==
              point.segment_distance_meters);
        cumulativeDistance += point.segment_distance_meters;
        CHECK(model.data(index, MissionViewModel::CumulativeDistanceRole).toDouble() ==
              cumulativeDistance);
        CHECK(model.data(index, MissionViewModel::CoordinateRole).value<QGeoCoordinate>() ==
              model.routeCoordinates()[i]);
        CHECK(model.rowCount(index) == 0);
    }
    MissionViewModel other;
    other.replace(single());
    CHECK(!(model.data(other.index(0, 0), MissionViewModel::WaypointIdRole).isValid()));
    CHECK(!(model.data(model.index(0, 0), 99999).isValid()));
    CHECK(!(model.index(5, 0).isValid()));
    CHECK(!(model.index(0, 1).isValid()));
}

TEST_CASE("Mission model replacement notifies coherent state and invalidates old rows") {
    MissionViewModel model;
    QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::Fatal};
    QSignalSpy resetSignals{&model, &QAbstractItemModel::modelReset};
    QSignalSpy changeSignals{&model, &MissionViewModel::missionChanged};
    model.replace(application::demonstration_mission());
    const QPersistentModelIndex old{model.index(4, 0)};
    int resets = 0;
    int changed = 0;
    QObject::connect(&model, &QAbstractItemModel::modelReset, &model, [&] {
        ++resets;
        CHECK(model.missionId() == 2);
        CHECK(model.rowCount() == 1);
        CHECK(model.routeCoordinates().size() == 1);
        CHECK(model.data(model.index(0, 0), MissionViewModel::WaypointIdRole).toUInt() ==
              UINT32_MAX);
    });
    const auto connection =
        QObject::connect(&model, &MissionViewModel::missionChanged, &model, [&] {
            ++changed;
            CHECK(model.missionName() == "Single route");
        });
    model.replace(single());
    CHECK(!(old.isValid()));
    CHECK(resets == 1);
    CHECK(changed == 1);
    QObject::disconnect(connection);
    QObject::disconnect(&model, &QAbstractItemModel::modelReset, &model, nullptr);
    model.clear();
    CHECK(resetSignals.count() == 3);
    CHECK(changeSignals.count() == 3);
    CHECK(!(model.hasMission()));
    CHECK(model.rowCount() == 0);
    CHECK(model.missionId() == 0);
    CHECK(model.missionName().isEmpty());
    CHECK(model.totalDistanceMeters() == 0);
    CHECK(model.routeCoordinates().isEmpty());
    model.replace(
        application::MissionReadModel{domain::Mission{test_mission_id(3), "Loaded empty", {}}});
    CHECK(model.hasMission());
    CHECK(model.rowCount() == 0);
    CHECK(model.totalDistanceMeters() == 0);
    model.replace(single(UINT32_MAX));
    CHECK(model.missionId() == UINT32_MAX);
    CHECK(model.rowCount() == 1);
    CHECK(model.data(model.index(0, 0), MissionViewModel::WaypointIdRole).toUInt() == UINT32_MAX);
    CHECK(resetSignals.count() == 5);
    CHECK(changeSignals.count() == 5);
    model.clear();
    model.clear();
    CHECK(resetSignals.count() == 6);
    CHECK(changeSignals.count() == 6);
}

TEST_CASE("Mission presentation rejects edits and exposes only read only properties") {
    MissionViewModel model;
    model.replace(single());
    const auto index = model.index(0, 0);
    CHECK(!(model.flags(index).testFlag(Qt::ItemIsEditable)));
    CHECK(!(model.flags(index).testFlag(Qt::ItemIsDragEnabled)));
    CHECK(!(model.flags(index).testFlag(Qt::ItemIsDropEnabled)));
    CHECK(!(model.setData(index, 42, MissionViewModel::AltitudeRole)));
    CHECK(!(model.removeRows(0, 1)));
    CHECK(!(model.insertRows(0, 1)));
    CHECK(model.data(index, MissionViewModel::AltitudeRole).toDouble() == 25);
    for (const char *name : {"hasMission", "missionId", "missionName", "waypointCount",
                             "totalDistanceMeters", "routeCoordinates"}) {
        const auto property =
            model.metaObject()->property(model.metaObject()->indexOfProperty(name));
        CHECK(property.isValid());
        CHECK(!(property.isWritable()));
        CHECK(property.hasNotifySignal());
    }
    CHECK(model.metaObject()->indexOfMethod("replace()") == -1);
    CHECK(model.metaObject()->indexOfMethod("clear()") == -1);
}

TEST_CASE("Maximum mission presentation retains all 256 identities coordinates and roles") {
    std::vector<domain::Waypoint> points;
    points.reserve(256);
    for (std::uint32_t i = 0; i < 256; ++i) {
        points.emplace_back(test_waypoint_id(i + 1), domain::GeoPosition{39 + i / 100000.0, 32, 20},
                            10, domain::WaypointAction::Pass);
    }
    MissionViewModel model;
    QAbstractItemModelTester tester{&model, QAbstractItemModelTester::FailureReportingMode::Fatal};
    model.replace(application::MissionReadModel{
        domain::Mission{test_mission_id(1), "Maximum", std::move(points)}});
    REQUIRE(model.rowCount() == 256);
    REQUIRE(model.routeCoordinates().size() == 256);
    CHECK(std::isfinite(model.totalDistanceMeters()));
    for (int i = 0; i < 256; ++i) {
        CHECK(model.data(model.index(i, 0), MissionViewModel::WaypointIdRole).toInt() == i + 1);
        CHECK(model.data(model.index(i, 0), MissionViewModel::SequenceRole).toInt() == i + 1);
        CHECK(model.routeCoordinates()[i] == QGeoCoordinate{39 + i / 100000.0, 32});
    }
}
