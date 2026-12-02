#include "test_mission.hpp"
#include <aerocommand/application/mission_editor.hpp>
#include <catch2/catch_test_macros.hpp>
#include <functional>
#include <limits>

namespace {
using namespace aerocommand;
using application::MissionEditError;
using application::MissionEditor;
using application::WaypointInput;
WaypointInput fields(double latitude = 39) {
    return {latitude, 32, 40, 15, 0};
}
void unchanged(MissionEditor &editor, const std::function<application::MissionEditResult()> &edit,
               MissionEditError error) {
    // An independent value is necessary: an alias would hide partial failed mutation.
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
    const auto before = editor.current();
    const auto distance = editor.snapshot().total_distance_meters();
    const bool dirty = editor.is_dirty();
    // Independent row values must survive the command to detect any partial snapshot edit.
    // NOLINTNEXTLINE(performance-unnecessary-copy-initialization)
    const auto read_before = editor.snapshot().waypoints();
    auto expected_baseline = editor;
    REQUIRE(expected_baseline.revert().success());
    const auto result = edit();
    CHECK(!(result.success()));
    CHECK(!(result.changed));
    CHECK(result.error == error);
    CHECK(editor.current() == before);
    CHECK(editor.snapshot().total_distance_meters() == distance);
    CHECK(editor.is_dirty() == dirty);
    REQUIRE(editor.snapshot().waypoints().size() == read_before.size());
    for (std::size_t i = 0; i < read_before.size(); ++i) {
        const auto &left = read_before[i];
        const auto &right = editor.snapshot().waypoints()[i];
        CHECK(left.id == right.id);
        CHECK(left.sequence == right.sequence);
        CHECK(left.latitude_degrees == right.latitude_degrees);
        CHECK(left.longitude_degrees == right.longitude_degrees);
        CHECK(left.altitude_meters == right.altitude_meters);
        CHECK(left.target_speed_mps == right.target_speed_mps);
        CHECK(left.action_text == right.action_text);
        CHECK(left.segment_distance_meters == right.segment_distance_meters);
    }
    auto actual_baseline = editor;
    REQUIRE(actual_baseline.revert().success());
    CHECK(actual_baseline.current() == expected_baseline.current());
}
} // namespace

TEST_CASE("Mission editor owns baseline and performs validated local operations") {
    const auto baseline = application::demonstration_mission_definition();
    MissionEditor editor{baseline};
    CHECK(!(editor.is_dirty()));
    REQUIRE(editor.add_waypoint(fields()).success());
    CHECK(editor.is_dirty());
    CHECK(editor.current().waypoints().back().id().value() == 1);
    REQUIRE(editor.update_waypoint(1, fields(40)).success());
    CHECK(editor.current().waypoints().back().position().latitude_degrees() == 40);
    REQUIRE(editor.move_waypoint(1, 0).success());
    CHECK(editor.current().waypoints().front().id().value() == 1);
    REQUIRE(editor.rename_mission("Local route").success());
    CHECK(editor.snapshot().name() == "Local route");
    REQUIRE(editor.remove_waypoint(1).success());
    REQUIRE(editor.revert().success());
    CHECK(editor.current() == baseline);
    CHECK(!(editor.is_dirty()));
}

TEST_CASE("Mission editor failures preserve exact state and structured field errors") {
    MissionEditor editor{application::demonstration_mission_definition()};
    const double nan = std::numeric_limits<double>::quiet_NaN();
    const double inf = std::numeric_limits<double>::infinity();
    for (const auto &[input, error] : std::vector<std::pair<WaypointInput, MissionEditError>>{
             {{91, 0, 40, 15, 0}, MissionEditError::InvalidLatitude},
             {{nan, 0, 40, 15, 0}, MissionEditError::InvalidLatitude},
             {{inf, 0, 40, 15, 0}, MissionEditError::InvalidLatitude},
             {{0, 181, 40, 15, 0}, MissionEditError::InvalidLongitude},
             {{0, nan, 40, 15, 0}, MissionEditError::InvalidLongitude},
             {{0, 0, -1, 15, 0}, MissionEditError::InvalidAltitude},
             {{0, 0, 10001, 15, 0}, MissionEditError::InvalidAltitude},
             {{0, 0, inf, 15, 0}, MissionEditError::InvalidAltitude},
             {{0, 0, 40, -1, 0}, MissionEditError::InvalidSpeed},
             {{0, 0, 40, 101, 0}, MissionEditError::InvalidSpeed},
             {{0, 0, 40, nan, 0}, MissionEditError::InvalidSpeed},
             {{0, 0, 40, 15, 2}, MissionEditError::InvalidAction}}) {
        unchanged(editor, [&] { return editor.add_waypoint(input); }, error);
        unchanged(editor, [&] { return editor.update_waypoint(101, input); }, error);
    }
    for (const auto &name : std::vector<std::string>{"", "  ", std::string(81, 'a'), "bad\nname"}) {
        unchanged(
            editor, [&] { return editor.rename_mission(name); },
            MissionEditError::InvalidMissionName);
    }
    unchanged(
        editor, [&] { return editor.remove_waypoint(0); }, MissionEditError::InvalidWaypointId);
    unchanged(
        editor, [&] { return editor.update_waypoint(999, fields()); },
        MissionEditError::WaypointNotFound);
    unchanged(
        editor, [&] { return editor.remove_waypoint(999); }, MissionEditError::WaypointNotFound);
    unchanged(editor, [&] { return editor.move_waypoint(101, -1); }, MissionEditError::InvalidMove);
    unchanged(editor, [&] { return editor.move_waypoint(101, 5); }, MissionEditError::InvalidMove);
    unchanged(
        editor, [&] { return editor.move_waypoint(999, 0); }, MissionEditError::WaypointNotFound);
    REQUIRE(editor.rename_mission("Dirty").success());
    unchanged(
        editor, [&] { return editor.rename_mission(""); }, MissionEditError::InvalidMissionName);
}

TEST_CASE("Dirty state clears on value round trips and true no ops") {
    MissionEditor editor{
        domain::Mission{test_mission_id(),
                        "Roundtrip",
                        {{test_waypoint_id(1), {0, 0, 40}, 10, domain::WaypointAction::Pass},
                         {test_waypoint_id(2), {1, 0, 40}, 10, domain::WaypointAction::Pass}}}};
    CHECK(!(editor.move_waypoint(1, 0).changed));
    CHECK(!(editor.rename_mission("Roundtrip").changed));
    CHECK(!(editor.is_dirty()));
    REQUIRE(editor.update_waypoint(1, {0, 0, 40, 20, 0}).success());
    CHECK(editor.is_dirty());
    REQUIRE(editor.update_waypoint(1, {0, 0, 40, 10, 0}).success());
    CHECK(!(editor.is_dirty()));
    REQUIRE(editor.update_waypoint(1, {2, 0, 40, 10, 0}).success());
    CHECK(editor.is_dirty());
    REQUIRE(editor.update_waypoint(1, {0, 0, 40, 10, 0}).success());
    CHECK(!(editor.is_dirty()));
    REQUIRE(editor.move_waypoint(1, 1).success());
    CHECK(editor.is_dirty());
    REQUIRE(editor.move_waypoint(1, 0).success());
    CHECK(!(editor.is_dirty()));
}

TEST_CASE("Replacing mission installs a clean baseline and revert restores that baseline") {
    MissionEditor editor{application::demonstration_mission_definition()};
    REQUIRE(editor.rename_mission("Edited").success());
    const domain::Mission replacement{test_mission_id(2), "New baseline", {}};
    REQUIRE(editor.replace_baseline(replacement).success());
    CHECK(!(editor.is_dirty()));
    REQUIRE(editor.add_waypoint(fields()).success());
    CHECK(editor.is_dirty());
    REQUIRE(editor.revert().success());
    CHECK(editor.current() == replacement);
    CHECK(!(editor.is_dirty()));
    REQUIRE(editor.rename_mission("Adopted").success());
    const auto adopted = editor.current();
    CHECK(!(editor.replace_baseline(adopted).changed));
    CHECK(!(editor.is_dirty()));
    CHECK(!(editor.revert().changed));
}

TEST_CASE("Smallest free positive ID allocation is deterministic with uint32 maximum") {
    const domain::Mission mission{
        test_mission_id(),
        "Sparse",
        {{test_waypoint_id(UINT32_MAX), {0, 0, 40}, 15, domain::WaypointAction::Pass},
         {test_waypoint_id(1), {0, 0, 40}, 15, domain::WaypointAction::Pass},
         {test_waypoint_id(3), {0, 0, 40}, 15, domain::WaypointAction::Pass}}};
    MissionEditor left{mission};
    MissionEditor right{mission};
    for (std::uint32_t expected : {2U, 4U, 5U}) {
        REQUIRE(left.add_waypoint(fields()).success());
        REQUIRE(right.add_waypoint(fields()).success());
        CHECK(left.current().waypoints().back().id().value() == expected);
        CHECK(left.current() == right.current());
    }
    REQUIRE(left.remove_waypoint(2).success());
    REQUIRE(left.add_waypoint(fields()).success());
    CHECK(left.current().waypoints().back().id().value() == 2);
}

TEST_CASE("Application capacity rejects waypoint 257 and empty missions remain valid") {
    MissionEditor editor{domain::Mission{test_mission_id(), "Maximum", {}}};
    for (std::uint32_t id = 1; id <= 256; ++id) {
        REQUIRE(editor.add_waypoint(fields()).success());
        CHECK(editor.current().waypoints().back().id().value() == id);
    }
    unchanged(
        editor, [&] { return editor.add_waypoint(fields()); },
        MissionEditError::WaypointLimitReached);
    for (std::uint32_t id = 1; id <= 256; ++id) {
        REQUIRE(editor.remove_waypoint(id).success());
    }
    CHECK(editor.current().waypoints().empty());
    CHECK(!(editor.is_dirty()));
}

TEST_CASE("Read route updates for geometry edits but physical waypoint fields keep distance") {
    MissionEditor editor{application::demonstration_mission_definition()};
    const auto distance = editor.snapshot().total_distance_meters();
    const auto first = editor.snapshot().waypoints().front();
    REQUIRE(editor.rename_mission("Name only").success());
    CHECK(editor.snapshot().total_distance_meters() == distance);
    for (const auto &input : std::vector<WaypointInput>{
             {first.latitude_degrees, first.longitude_degrees, 90, first.target_speed_mps, 0},
             {first.latitude_degrees, first.longitude_degrees, 90, 20, 0},
             {first.latitude_degrees, first.longitude_degrees, 90, 20, 1}}) {
        REQUIRE(editor.update_waypoint(first.id, input).success());
        CHECK(editor.snapshot().total_distance_meters() == distance);
    }
    REQUIRE(editor.update_waypoint(first.id, fields(40)).success());
    CHECK(editor.snapshot().total_distance_meters() != distance);
    auto last = editor.snapshot().total_distance_meters();
    REQUIRE(editor.add_waypoint(fields(41)).success());
    CHECK(editor.snapshot().total_distance_meters() > last);
    REQUIRE(editor.remove_waypoint(1).success());
    CHECK(editor.snapshot().total_distance_meters() == last);
    REQUIRE(editor.revert().success());
    REQUIRE(editor.move_waypoint(101, 2).success());
    CHECK(editor.snapshot().total_distance_meters() != distance);
}

TEST_CASE("Audit allocator finds gaps for empty dense sparse and maximum identities") {
    for (const auto &[ids, expected] :
         std::vector<std::pair<std::vector<std::uint32_t>, std::uint32_t>>{
             {{}, 1},
             {{1}, 2},
             {{1, 3}, 2},
             {{2, 3}, 1},
             {{1, 2, 3, 4}, 5},
             {{UINT32_MAX}, 1},
             {{1, UINT32_MAX, 3}, 2}}) {
        std::vector<domain::Waypoint> points;
        for (auto id : ids)
            points.emplace_back(test_waypoint_id(id), domain::GeoPosition{0, 0, 40}, 15,
                                domain::WaypointAction::Pass);
        MissionEditor editor{domain::Mission{test_mission_id(), "ID audit", points}};
        REQUIRE(editor.add_waypoint(fields()).success());
        CHECK(editor.current().waypoints().back().id().value() == expected);
        REQUIRE(editor.remove_waypoint(expected).success());
        CHECK(!(editor.is_dirty()));
        CHECK(editor.current().waypoints() == points);
    }
}

TEST_CASE("Audit no ops and identical baseline adoption preserve cached snapshot storage") {
    MissionEditor editor{application::demonstration_mission_definition()};
    const auto *rows = editor.snapshot().waypoints().data();
    const auto first = editor.snapshot().waypoints().front();
    CHECK(!(editor
                .update_waypoint(first.id, {first.latitude_degrees, first.longitude_degrees,
                                            first.altitude_meters, first.target_speed_mps, 0})
                .changed));
    CHECK(!(editor.move_waypoint(first.id, 0).changed));
    CHECK(!(editor.rename_mission("Aero Demo Route").changed));
    CHECK(!(editor.revert().changed));
    CHECK(!(editor.replace_baseline(editor.current()).changed));
    CHECK(editor.snapshot().waypoints().data() == rows);
    REQUIRE(editor.rename_mission("Adopted").success());
    const auto *adopted_rows = editor.snapshot().waypoints().data();
    CHECK(editor.is_dirty());
    CHECK(!(editor.replace_baseline(editor.current()).changed));
    CHECK(!(editor.is_dirty()));
    CHECK(editor.snapshot().waypoints().data() == adopted_rows);
    REQUIRE(editor.add_waypoint(fields()).success());
    REQUIRE(editor.revert().success());
    CHECK(editor.snapshot().name() == "Adopted");
}

TEST_CASE("Audit failed dirty edits preserve owned current baseline and complete read rows") {
    const auto baseline = application::demonstration_mission_definition();
    MissionEditor editor{baseline};
    REQUIRE(editor.rename_mission("Dirty").success());
    const auto verify = [&](const std::function<application::MissionEditResult()> &command,
                            MissionEditError error) {
        const auto *rows = editor.snapshot().waypoints().data();
        const auto result_name = editor.snapshot().name();
        unchanged(editor, command, error);
        CHECK(editor.snapshot().waypoints().data() == rows);
        CHECK(editor.snapshot().name() == result_name);
        CHECK(editor.is_dirty());
    };
    verify([&] { return editor.rename_mission(""); }, MissionEditError::InvalidMissionName);
    verify([&] { return editor.add_waypoint({91, 0, 40, 15, 0}); },
           MissionEditError::InvalidLatitude);
    verify([&] { return editor.add_waypoint({0, 181, 40, 15, 0}); },
           MissionEditError::InvalidLongitude);
    verify([&] { return editor.add_waypoint({0, 0, 10001, 15, 0}); },
           MissionEditError::InvalidAltitude);
    verify([&] { return editor.add_waypoint({0, 0, 40, 101, 0}); }, MissionEditError::InvalidSpeed);
    verify([&] { return editor.add_waypoint({0, 0, 40, 15, 2}); }, MissionEditError::InvalidAction);
    verify([&] { return editor.update_waypoint(999, fields()); },
           MissionEditError::WaypointNotFound);
    verify([&] { return editor.remove_waypoint(999); }, MissionEditError::WaypointNotFound);
    verify([&] { return editor.move_waypoint(101, 999); }, MissionEditError::InvalidMove);
    REQUIRE(editor.revert().success());
    CHECK(editor.current() == baseline);
    CHECK(!(editor.is_dirty()));
}
