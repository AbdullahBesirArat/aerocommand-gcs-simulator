#include "../unit/test_mission.hpp"
#include "mission_editor_view_model.hpp"
#include <QPersistentModelIndex>
#include <QtTest/QAbstractItemModelTester>
#include <QtTest/QSignalSpy>
#include <catch2/catch_test_macros.hpp>
#include <limits>

namespace {
using namespace aerocommand;
struct EditorFixture {
    application::MissionEditor application{application::demonstration_mission_definition()};
    presentation::MissionViewModel mission;
    presentation::MissionEditorViewModel editor{application, mission};
    QAbstractItemModelTester tester{&mission,
                                    QAbstractItemModelTester::FailureReportingMode::Fatal};
};
} // namespace

TEST_CASE("Editor selection survives reset reorder and clears on remove or revert") {
    EditorFixture fixture;
    auto &editor = fixture.editor;
    editor.setEditingEnabled(true);
    REQUIRE(editor.selectWaypoint(101));
    const QPersistentModelIndex index{fixture.mission.index(0, 0)};
    REQUIRE(editor.moveSelectedWaypoint(4));
    CHECK(editor.selectedWaypointId() == 101);
    CHECK(editor.selectedSequence() == 5);
    CHECK(!(index.isValid()));
    REQUIRE(editor.updateSelectedWaypoint(40, 33, 50, 20, 1));
    CHECK(editor.selectedLatitude() == 40);
    CHECK(editor.selectedAction() == 1);
    REQUIRE(editor.removeSelectedWaypoint());
    CHECK(!(editor.hasSelection()));
    REQUIRE(editor.selectWaypoint(102));
    REQUIRE(editor.revert());
    CHECK(!(editor.hasSelection()));
    CHECK(!(editor.dirty()));
    CHECK(fixture.mission.rowCount() == 5);
}

TEST_CASE("Editor notifies meaningful changes without resetting failed or no op edits") {
    EditorFixture fixture;
    auto &editor = fixture.editor;
    editor.setEditingEnabled(true);
    QSignalSpy resets{&fixture.mission, &QAbstractItemModel::modelReset};
    QSignalSpy states{&editor, &presentation::MissionEditorViewModel::stateChanged};
    QSignalSpy errors{&editor, &presentation::MissionEditorViewModel::errorChanged};
    REQUIRE(editor.renameMission("Local"));
    CHECK(editor.dirty());
    CHECK(states.count() == 1);
    REQUIRE(editor.renameMission("Local"));
    CHECK(resets.count() == 1);
    CHECK(!(editor.renameMission("")));
    CHECK(errors.count() == 1);
    CHECK(resets.count() == 1);
    CHECK(editor.dirty());
    REQUIRE(editor.renameMission("Aero Demo Route"));
    CHECK(!(editor.dirty()));
    CHECK(states.count() == 2);
    CHECK(errors.count() == 2);
    CHECK(resets.count() == 2);
}

TEST_CASE("Editor mode defaults cancel failure retention and successful one shot placement") {
    EditorFixture fixture;
    auto &editor = fixture.editor;
    CHECK(!(editor.addWaypointAt(39, 32)));
    CHECK(fixture.mission.rowCount() == 5);
    editor.setEditingEnabled(true);
    CHECK(!(editor.addWaypointAt(39, 32)));
    editor.beginAddWaypoint();
    CHECK(editor.addWaypointMode());
    CHECK(!(editor.addWaypointAt(91, 32)));
    CHECK(editor.addWaypointMode());
    CHECK(!(editor.dirty()));
    REQUIRE(editor.addWaypointAt(39, 32));
    CHECK(!(editor.addWaypointMode()));
    CHECK(editor.selectedWaypointId() == 1);
    CHECK(editor.selectedAltitude() == 40);
    CHECK(editor.selectedSpeed() == 15);
    CHECK(editor.selectedAction() == 0);
    editor.beginAddWaypoint();
    editor.cancelAddWaypoint();
    CHECK(!(editor.addWaypointMode()));
    editor.beginAddWaypoint();
    editor.setEditingEnabled(false);
    CHECK(!(editor.addWaypointMode()));
    CHECK(!(editor.hasSelection()));
    CHECK(editor.dirty());
}

TEST_CASE("Editor rejects unrepresentable QML identifiers indices and actions safely") {
    EditorFixture fixture;
    auto &editor = fixture.editor;
    editor.setEditingEnabled(true);
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    for (double value : {0.0, -1.0, 1.5, nan, inf, 4294967296.0}) {
        CHECK(!(editor.selectWaypoint(value)));
        CHECK(!(editor.hasSelection()));
        CHECK(!(editor.errorMessage().isEmpty()));
    }
    REQUIRE(editor.selectWaypoint(101));
    const auto before = fixture.application.current();
    for (double value : {-1.0, 2.0, 0.5, nan, inf, 1e30}) {
        CHECK(!(editor.updateSelectedWaypoint(39, 32, 40, 15, value)));
        CHECK(fixture.application.current() == before);
    }
    for (double value : {-1.0, 5.0, 0.5, nan, inf, 1e30}) {
        CHECK(!(editor.moveSelectedWaypoint(value)));
        CHECK(fixture.application.current() == before);
    }
}

TEST_CASE("Editor replacement keeps uint32 max identity and cleans adopted baseline") {
    EditorFixture fixture;
    auto &editor = fixture.editor;
    editor.setEditingEnabled(true);
    REQUIRE(editor.replaceBaseline(domain::Mission{
        test_mission_id(2),
        "Maximum ID",
        {{test_waypoint_id(UINT32_MAX), {39, 32, 40}, 15, domain::WaypointAction::Pass}}}));
    REQUIRE(editor.selectWaypoint(UINT32_MAX));
    CHECK(editor.selectedWaypointId() == UINT32_MAX);
    REQUIRE(editor.addWaypoint(40, 32, 40, 15, 0));
    CHECK(editor.selectedWaypointId() == 1);
    CHECK(editor.dirty());
    REQUIRE(editor.revert());
    CHECK(fixture.mission.rowCount() == 1);
    CHECK(!(editor.hasSelection()));
    CHECK(!(editor.dirty()));
    REQUIRE(editor.resetDemo());
    CHECK(fixture.mission.rowCount() == 5);
    CHECK(!(editor.dirty()));
}

TEST_CASE("Audit successful actions dismiss errors while failed edits preserve selected fields") {
    EditorFixture fixture;
    auto &editor = fixture.editor;
    editor.setEditingEnabled(true);
    REQUIRE(editor.selectWaypoint(101));
    const auto latitude = editor.selectedLatitude();
    const auto speed = editor.selectedSpeed();
    CHECK(!(editor.updateSelectedWaypoint(91, 32, 40, 15, 0)));
    CHECK(editor.selectedWaypointId() == 101);
    CHECK(editor.selectedLatitude() == latitude);
    CHECK(editor.selectedSpeed() == speed);
    REQUIRE(editor.renameMission("Valid"));
    CHECK(editor.errorCode() == 0);
    editor.beginAddWaypoint();
    CHECK(!(editor.addWaypointAt(91, 32)));
    CHECK(editor.errorCode() != 0);
    editor.cancelAddWaypoint();
    CHECK(editor.errorCode() == 0);
    CHECK(!(editor.addWaypointMode()));
    CHECK(!(editor.renameMission("")));
    REQUIRE(editor.revert());
    CHECK(editor.errorCode() == 0);
    CHECK(!(editor.hasSelection()));
    REQUIRE(editor.selectWaypoint(102));
    CHECK(!(editor.renameMission("")));
    REQUIRE(editor.replaceBaseline(domain::Mission{test_mission_id(2), "B", {}}));
    CHECK(editor.errorCode() == 0);
    CHECK(!(editor.hasSelection()));
    REQUIRE(editor.addWaypoint(39, 32, 40, 15, 0));
    REQUIRE(editor.revert());
    CHECK(fixture.mission.missionName() == "B");
    CHECK(fixture.mission.rowCount() == 0);
    REQUIRE(editor.resetDemo());
    CHECK(editor.errorCode() == 0);
    CHECK(!(editor.hasSelection()));
    CHECK(!(editor.dirty()));
    CHECK(fixture.application.current() == application::demonstration_mission_definition());
}

TEST_CASE("Audit model reset count is zero for exact update reorder rename selection and adoption "
          "no ops") {
    EditorFixture fixture;
    auto &editor = fixture.editor;
    editor.setEditingEnabled(true);
    QSignalSpy resets{&fixture.mission, &QAbstractItemModel::modelReset};
    REQUIRE(editor.selectWaypoint(101));
    REQUIRE(editor.updateSelectedWaypoint(editor.selectedLatitude(), editor.selectedLongitude(),
                                          editor.selectedAltitude(), editor.selectedSpeed(),
                                          editor.selectedAction()));
    REQUIRE(editor.moveSelectedWaypoint(0));
    REQUIRE(editor.renameMission(fixture.mission.missionName()));
    REQUIRE(editor.replaceBaseline(fixture.application.current()));
    REQUIRE(editor.revert());
    REQUIRE(editor.resetDemo());
    CHECK(resets.count() == 0);
    CHECK(!(editor.dirty()));
}
