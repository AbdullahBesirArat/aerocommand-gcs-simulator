#include "../unit/test_aircraft_id.hpp"
#include "../unit/test_mission.hpp"
#include "mission_editor_view_model.hpp"
#include "navigation_view_model.hpp"
#include "telemetry_view_model.hpp"
#include <QDir>
#include <QEventLoop>
#include <QImage>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTimer>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>
#include <aerocommand/communication/udp.hpp>
#include <aerocommand/domain/demo_flight.hpp>
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <functional>
#include <memory>

namespace {
using namespace aerocommand;
bool ready(const std::function<bool()> &predicate) {
    if (predicate())
        return true;
    QEventLoop loop;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &loop, [&] {
        if (predicate())
            loop.quit();
    });
    timer.start(10);
    QTimer::singleShot(2000, &loop, &QEventLoop::quit);
    loop.exec();
    return predicate();
}
struct EditScene {
    application::MissionEditor application{application::demonstration_mission_definition()};
    presentation::MissionViewModel mission;
    presentation::MissionEditorViewModel editor{application, mission};
    presentation::NavigationViewModel navigation;
    presentation::TelemetryViewModel telemetry;
    QStringList warnings;
    QQmlEngine engine;
    std::unique_ptr<QObject> root;
    QQuickWindow *window{};
    EditScene() {
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [this](const QList<QQmlError> &errors) {
                             for (const auto &error : errors)
                                 warnings.append(error.toString());
                         });
        QQmlComponent component{&engine};
        component.loadFromModule("AeroCommand", "Main");
        INFO(component.errorString().toStdString());
        REQUIRE(component.isReady());
        root.reset(
            component.createWithInitialProperties({{"mission", QVariant::fromValue(&mission)},
                                                   {"editor", QVariant::fromValue(&editor)},
                                                   {"navigation", QVariant::fromValue(&navigation)},
                                                   {"telemetry", QVariant::fromValue(&telemetry)},
                                                   {"onlineMapEnabled", false}}));
        INFO(component.errorString().toStdString());
        REQUIRE(root != nullptr);
        window = qobject_cast<QQuickWindow *>(root.get());
        REQUIRE(window != nullptr);
        window->show();
        REQUIRE(ready([&] { return named("navigationOverlay")->property("mapReady").toBool(); }));
        editor.setEditingEnabled(true);
        REQUIRE(ready([&] { return root->findChild<QObject *>("missionEditorPanel") != nullptr; }));
        render();
    }
    QObject *named(const char *name) const {
        auto *object = root->findChild<QObject *>(QString::fromUtf8(name));
        REQUIRE(object != nullptr);
        return object;
    }
    QQuickItem *item(const char *name) const {
        auto *result = qobject_cast<QQuickItem *>(named(name));
        REQUIRE(result != nullptr);
        return result;
    }
    void render() {
        bool swapped = false;
        QEventLoop loop;
        QObject::connect(
            window, &QQuickWindow::frameSwapped, &loop,
            [&] {
                swapped = true;
                loop.quit();
            },
            Qt::QueuedConnection);
        QTimer::singleShot(2000, &loop, &QEventLoop::quit);
        window->update();
        loop.exec();
        REQUIRE(swapped);
        INFO(warnings.join('\n').toStdString());
        CHECK(warnings.isEmpty());
    }
    QList<QObject *> markers() const {
        QList<QObject *> result;
        for (auto *marker : named("navigationOverlay")->property("mapItems").value<QObjectList>()) {
            if (marker->objectName().startsWith("missionWaypoint-"))
                result.append(marker);
        }
        return result;
    }
    QObject *marker(std::uint32_t id) const {
        QObject *found = nullptr;
        REQUIRE(ready([&] {
            for (auto *candidate : markers()) {
                if (candidate->property("waypointId").toUInt() == id) {
                    found = candidate;
                    return true;
                }
            }
            return false;
        }));
        return found;
    }
    void checkRoute() {
        REQUIRE(ready([&] { return markers().size() == mission.rowCount(); }));
        CHECK(named("missionRoute")->property("path").value<QList<QGeoCoordinate>>() ==
              mission.routeCoordinates());
        for (const auto *marker : markers()) {
            const int row = marker->property("sequence").toInt() - 1;
            REQUIRE(row >= 0);
            REQUIRE(row < mission.rowCount());
            CHECK(
                marker->property("waypointId").toUInt() ==
                mission.data(mission.index(row, 0), presentation::MissionViewModel::WaypointIdRole)
                    .toUInt());
            CHECK(marker->property("coordinate").value<QGeoCoordinate>() ==
                  mission.routeCoordinates()[row]);
        }
    }
    QPoint mapPoint() const {
        auto *map = item("navigationOverlay");
        return map->mapToScene({map->width() * 0.18, map->height() * 0.7}).toPoint();
    }
    void clickMap() {
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, mapPoint());
        render();
    }
    void panMap() {
        const auto start = mapPoint();
        QTest::mousePress(window, Qt::LeftButton, Qt::NoModifier, start);
        for (int step = 1; step <= 8; ++step)
            QTest::mouseMove(window, start + QPoint{step * 5, step * 3}, 10);
        QTest::mouseRelease(window, Qt::LeftButton, Qt::NoModifier, start + QPoint{40, 24});
        render();
    }
    void reveal(QQuickItem *control) {
        auto *scroll = named("missionEditorScroll");
        auto *flickable =
            qobject_cast<QQuickItem *>(scroll->property("contentItem").value<QObject *>());
        REQUIRE(flickable != nullptr);
        auto *content =
            qobject_cast<QQuickItem *>(flickable->property("contentItem").value<QObject *>());
        REQUIRE(content != nullptr);
        const auto position = control->mapToItem(content, {0, 0});
        const double maximum =
            std::max(0.0, flickable->property("contentHeight").toDouble() - flickable->height());
        flickable->setProperty("contentY", std::clamp(position.y(), 0.0, maximum));
        render();
    }
    void click(const char *name) {
        auto *control = item(name);
        reveal(control);
        const auto center = control->mapToScene({control->width() / 2, control->height() / 2});
        REQUIRE(center.x() >= 0);
        REQUIRE(center.y() >= 0);
        REQUIRE(center.y() < window->height());
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier, center.toPoint());
        render();
    }
    void type(const char *name, const QString &text) {
        click(name);
        QTest::keyClick(window, Qt::Key_A, Qt::ControlModifier);
        QTest::keyClick(window, Qt::Key_Backspace);
        for (const auto character : text) {
            REQUIRE(character.unicode() < 128);
            QTest::keyClick(window, static_cast<char>(character.unicode()));
        }
        CHECK(named(name)->property("text").toString() == text);
    }
    void error() {
        CHECK(editor.errorCode() != 0);
        CHECK(named("missionEditError")->property("visible").toBool());
        CHECK(named("missionEditError")->property("text").toString() == editor.errorMessage());
        CHECK(!(editor.errorMessage().contains("invalid_argument")));
    }
};
} // namespace

TEST_CASE("Actual map clicks require one shot mode and drags never append") {
    EditScene scene;
    scene.editor.setEditingEnabled(false);
    scene.clickMap();
    CHECK(scene.mission.rowCount() == 5);
    scene.editor.setEditingEnabled(true);
    scene.clickMap();
    CHECK(scene.mission.rowCount() == 5);
    scene.panMap();
    CHECK(scene.mission.rowCount() == 5);
    const auto center = scene.named("navigationMap")->property("mapCenter").value<QGeoCoordinate>();
    scene.editor.beginAddWaypoint();
    const auto zoom = scene.named("navigationMap")->property("mapZoom").toDouble();
    const auto controls = scene.item("mapControls")->childItems();
    const auto plus = std::find_if(controls.begin(), controls.end(), [](const auto *control) {
        return control->property("modelData").toString() == "+";
    });
    REQUIRE((plus != controls.end())); // Keep Catch2 from stringifying deprecated Qt iterators.
    auto *zoomButton = *plus;
    QTest::mouseClick(
        scene.window, Qt::LeftButton, Qt::NoModifier,
        zoomButton->mapToScene({zoomButton->width() / 2, zoomButton->height() / 2}).toPoint());
    scene.render();
    CHECK(scene.named("navigationMap")->property("mapZoom").toDouble() == zoom + 1);
    CHECK(scene.mission.rowCount() == 5);
    CHECK(scene.editor.addWaypointMode());
    scene.panMap();
    CHECK(scene.mission.rowCount() == 5);
    CHECK(scene.editor.addWaypointMode());
    CHECK(scene.named("navigationMap")->property("mapCenter").value<QGeoCoordinate>() != center);
    scene.editor.cancelAddWaypoint();
    scene.clickMap();
    CHECK(scene.mission.rowCount() == 5);
    scene.click("mapAddButton");
    REQUIRE(scene.editor.addWaypointMode());
    CHECK(scene.named("mapPlacementPrompt")->property("visible").toBool());
    auto *map = scene.item("navigationOverlay");
    const auto localClick = map->mapFromScene(scene.mapPoint());
    QQmlExpression coordinate{
        QQmlEngine::contextForObject(map), map,
        QStringLiteral("toCoordinate(Qt.point(%1,%2))").arg(localClick.x()).arg(localClick.y())};
    const auto expected = coordinate.evaluate().value<QGeoCoordinate>();
    REQUIRE(!(coordinate.hasError()));
    REQUIRE(expected.isValid());
    scene.clickMap();
    REQUIRE(scene.mission.rowCount() == 6);
    CHECK(!(scene.editor.addWaypointMode()));
    CHECK(scene.editor.selectedAltitude() == 40);
    CHECK(scene.editor.selectedSpeed() == 15);
    CHECK(scene.editor.selectedLatitude() == expected.latitude());
    CHECK(scene.editor.selectedLongitude() == expected.longitude());
    scene.clickMap();
    CHECK(scene.mission.rowCount() == 6);
    scene.checkRoute();
}

TEST_CASE("Actual marker clicks select only and selection remains stable across reorder") {
    EditScene scene;
    const auto before = scene.application.current();
    for (std::uint32_t id : {101U, 102U}) {
        auto *marker = scene.marker(id);
        auto *source = marker->property("sourceItem").value<QQuickItem *>();
        REQUIRE(source != nullptr);
        const auto point = source->mapToScene({source->width() / 2, source->height() / 2});
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, point.toPoint());
        scene.render();
        CHECK(scene.editor.selectedWaypointId() == id);
        CHECK(marker->property("selected").toBool());
        CHECK(scene.application.current() == before);
    }
    scene.editor.beginAddWaypoint();
    auto *source = scene.marker(102)->property("sourceItem").value<QQuickItem *>();
    QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier,
                      source->mapToScene({19, 15}).toPoint());
    CHECK(scene.mission.rowCount() == 5);
    CHECK(scene.editor.selectedWaypointId() == 102);
    scene.click("moveWaypointDownButton");
    CHECK(scene.editor.selectedWaypointId() == 102);
    CHECK(scene.editor.selectedSequence() == 3);
    scene.checkRoute();
    scene.click("removeWaypointButton");
    CHECK(!(scene.editor.hasSelection()));
    scene.checkRoute();
    scene.click("revertMissionButton");
    CHECK(scene.application.current() == before);
    CHECK(!(scene.editor.dirty()));
    scene.checkRoute();
    CHECK(scene.named("missionNameInput")->property("text").toString() ==
          scene.mission.missionName());
}

TEST_CASE("QML form validates bad names numeric text and action without changing state") {
    EditScene scene;
    const auto baseline = scene.application.current();
    for (const auto &name : QStringList{"", QString(81, 'a')}) {
        scene.type("missionNameInput", name);
        scene.click("renameMissionButton");
        scene.error();
        CHECK(scene.application.current() == baseline);
    }
    scene.type("missionNameInput", "Local mission");
    scene.click("renameMissionButton");
    CHECK(scene.mission.missionName() == "Local mission");
    REQUIRE(scene.editor.revert());
    scene.type("waypointLatitudeInput", "39");
    scene.type("waypointLongitudeInput", "32");
    scene.type("waypointAltitudeInput", "40");
    scene.type("waypointSpeedInput", "15");
    for (const auto &[field, text] :
         std::vector<std::pair<const char *, QString>>{{"waypointLatitudeInput", ""},
                                                       {"waypointLatitudeInput", "91"},
                                                       {"waypointLatitudeInput", "NaN"},
                                                       {"waypointLatitudeInput", "Infinity"},
                                                       {"waypointLatitudeInput", "39,5"},
                                                       {"waypointLatitudeInput", "39junk"},
                                                       {"waypointLongitudeInput", "181"},
                                                       {"waypointLongitudeInput", "Infinity"},
                                                       {"waypointAltitudeInput", "-1"},
                                                       {"waypointAltitudeInput", "10001"},
                                                       {"waypointSpeedInput", "-1"},
                                                       {"waypointSpeedInput", "101"}}) {
        scene.type(field, text);
        scene.click("manualAddButton");
        scene.error();
        CHECK(scene.application.current() == baseline);
        scene.type(field, std::string{field}.find("Latitude") != std::string::npos    ? "39"
                          : std::string{field}.find("Longitude") != std::string::npos ? "32"
                          : std::string{field}.find("Altitude") != std::string::npos  ? "40"
                                                                                      : "15");
    }
    scene.named("waypointActionInput")->setProperty("currentIndex", -1);
    scene.click("manualAddButton");
    scene.error();
    CHECK(scene.application.current() == baseline);
    scene.named("waypointActionInput")->setProperty("currentIndex", 1);
    scene.click("manualAddButton");
    CHECK(scene.mission.rowCount() == 6);
    CHECK(scene.editor.selectedAction() == 1);
    scene.type("waypointLatitudeInput", "40");
    scene.click("applyWaypointButton");
    CHECK(scene.editor.selectedLatitude() == 40);
    scene.checkRoute();
    const auto updated = scene.application.current();
    scene.type("waypointAltitudeInput", "NaN");
    scene.click("applyWaypointButton");
    scene.error();
    CHECK(scene.application.current() == updated);
    CHECK(scene.editor.hasSelection());
    CHECK(scene.named("waypointAltitudeInput")->property("text").toString() == "NaN");
}

TEST_CASE("Capacity errors retain map mode and cannot create a 257th marker") {
    EditScene scene;
    std::vector<domain::Waypoint> points;
    for (std::uint32_t id = 1; id <= 256; ++id)
        points.emplace_back(test_waypoint_id(id), domain::GeoPosition{39 + id / 100000.0, 32, 40},
                            15, domain::WaypointAction::Pass);
    REQUIRE(scene.editor.replaceBaseline(domain::Mission{test_mission_id(2), "Maximum", points}));
    scene.checkRoute();
    const auto before = scene.application.current();
    const auto route = scene.mission.routeCoordinates();
    scene.editor.beginAddWaypoint();
    scene.clickMap();
    CHECK(scene.editor.addWaypointMode());
    scene.error();
    CHECK(scene.application.current() == before);
    CHECK(scene.mission.routeCoordinates() == route);
    CHECK(scene.mission.rowCount() == 256);
    CHECK(scene.markers().size() == 256);
    CHECK(!(scene.editor.dirty()));
    scene.editor.cancelAddWaypoint();
}

TEST_CASE("Local edits remain independent of Waiting Live Stale Stopped navigation") {
    EditScene scene;
    QSignalSpy resets{&scene.mission, &QAbstractItemModel::modelReset};
    REQUIRE(scene.editor.renameMission("Local waiting"));
    auto *overlay = scene.named("navigationOverlay");
    const auto initialCenter = overlay->property("center").value<QGeoCoordinate>();
    REQUIRE(scene.editor.selectWaypoint(101));
    REQUIRE(scene.editor.updateSelectedWaypoint(40, 34, 60, 20, 1));
    CHECK(overlay->property("center").value<QGeoCoordinate>() == initialCenter);
    application::TelemetrySnapshot snapshot;
    for (const auto state :
         {application::TelemetryFreshness::Waiting, application::TelemetryFreshness::Live,
          application::TelemetryFreshness::Stale, application::TelemetryFreshness::Stopped}) {
        snapshot.freshness = state;
        scene.telemetry.refresh(snapshot);
        scene.navigation.observe({true, 7, static_cast<quint32>(resets.count()), 39, 32, 15});
        const auto origin = scene.navigation.originCoordinate();
        const auto trail = scene.navigation.trailCoordinates();
        const auto aircraft = scene.navigation.currentCoordinate();
        const auto follow = scene.named("navigationMap")->property("following").toBool();
        REQUIRE(scene.editor.renameMission("Local " + scene.telemetry.telemetryState()));
        CHECK(scene.navigation.originCoordinate() == origin);
        CHECK(scene.navigation.trailCoordinates() == trail);
        CHECK(scene.navigation.currentCoordinate() == aircraft);
        CHECK(scene.named("navigationMap")->property("following").toBool() == follow);
        const auto edits = resets.count();
        for (quint32 sequence = 50; sequence < 55; ++sequence)
            scene.navigation.observe({true, 7, sequence, 39.001, 32.001, 20});
        CHECK(resets.count() == edits);
        CHECK(scene.mission.missionName().startsWith("Local "));
        CHECK(scene.editor.dirty());
        scene.checkRoute();
        scene.render();
    }
}

TEST_CASE("Editor fields controls and scroll path fit every supported resolution") {
    EditScene scene;
    REQUIRE(scene.editor.selectWaypoint(101));
    for (const auto &size :
         {QSize{1280, 720}, QSize{1296, 736}, QSize{1600, 900}, QSize{1920, 1080}}) {
        scene.window->resize(size);
        scene.render();
        for (const char *name : {"attitudeInstrument", "headingInstrument", "navigationMap",
                                 "missionEditorPanel", "telemetryStateIndicator"}) {
            auto *item = scene.item(name);
            const auto top = item->mapToScene({0, 0});
            CHECK(top.x() >= 0);
            CHECK(top.y() >= 0);
            CHECK(top.x() + item->width() <= size.width() + 1);
            CHECK(top.y() + item->height() <= size.height() + 1);
            CHECK(item->height() > 0);
        }
        for (const char *name :
             {"missionNameInput", "waypointLatitudeInput", "waypointLongitudeInput",
              "waypointAltitudeInput", "waypointSpeedInput", "waypointActionInput",
              "manualAddButton", "mapAddButton", "revertMissionButton", "resetDemoButton",
              "applyWaypointButton", "removeWaypointButton", "moveWaypointUpButton",
              "moveWaypointDownButton"}) {
            scene.reveal(scene.item(name));
            const auto center = scene.item(name)->mapToScene(
                {scene.item(name)->width() / 2, scene.item(name)->height() / 2});
            auto *scroll = scene.item("missionEditorScroll");
            const auto local = scroll->mapFromScene(center);
            CHECK(local.y() >= 0);
            CHECK(local.y() < scroll->height());
        }
        scene.type("waypointLatitudeInput", "39");
        CHECK(scene.named("waypointLatitudeInput")->property("activeFocus").toBool());
        QTest::keyClick(scene.window, Qt::Key_Tab);
        CHECK(scene.named("waypointLongitudeInput")->property("activeFocus").toBool());
        const auto directory = qEnvironmentVariable("AEROCOMMAND_RENDER_ARTIFACT_DIR");
        if (!directory.isEmpty()) {
            REQUIRE(QDir{}.mkpath(directory));
            REQUIRE(scene.window->grabWindow().save(
                QDir{directory}.filePath("editor-" + QString::number(size.width()) + "x" +
                                         QString::number(size.height()) + ".png")));
        }
    }
}

TEST_CASE("Live UDP while editing preserves mission and independent camera trail origin") {
    auto receiver = std::make_unique<communication::UdpReceiver>("127.0.0.1", 0);
    const auto port = receiver->local_port();
    application::LiveTelemetryService service{std::move(receiver)};
    communication::UdpSender sender{"127.0.0.1", port};
    domain::DemoFlight flight{test_aircraft_id(), {39, 32, 0}};
    EditScene scene;
    const auto refresh = [&](const application::TelemetrySnapshot &snapshot) {
        scene.telemetry.refresh(snapshot);
        scene.navigation.observe({scene.telemetry.hasTelemetry(), scene.telemetry.aircraftId(),
                                  scene.telemetry.sequence(), scene.telemetry.latitude(),
                                  scene.telemetry.longitude(), scene.telemetry.heading()});
    };
    refresh(service.snapshot());
    CHECK(scene.telemetry.telemetryState() == "Waiting");
    REQUIRE(scene.editor.renameMission("Edited before UDP"));
    scene.editor.beginAddWaypoint();
    QSignalSpy resets{&scene.mission, &QAbstractItemModel::modelReset};
    for (quint32 sequence = 0; sequence < 3; ++sequence) {
        for (int step = 0; step < 100; ++step)
            flight.step();
        sender.send(telemetry::encode(
            telemetry::map_state(flight.state(), {sequence, sequence * 100000ULL})));
        REQUIRE(ready([&] {
            const auto snapshot = service.snapshot();
            if (!snapshot.packet || snapshot.packet->metadata.sequence != sequence)
                return false;
            refresh(snapshot);
            return true;
        }));
        CHECK(scene.telemetry.telemetryState() == "Live");
        CHECK(scene.mission.missionName() == "Edited before UDP");
        CHECK(scene.editor.addWaypointMode());
        CHECK(resets.count() == 0);
        scene.checkRoute();
        scene.render();
    }
    CHECK(scene.navigation.trailPointCount() == 3);
    const auto origin = scene.navigation.originCoordinate();
    const auto trail = scene.navigation.trailCoordinates();
    const auto before =
        scene.named("navigationOverlay")->property("center").value<QGeoCoordinate>();
    REQUIRE(scene.editor.selectWaypoint(101));
    REQUIRE(scene.editor.updateSelectedWaypoint(40, 33, 40, 15, 0));
    CHECK(scene.navigation.originCoordinate() == origin);
    CHECK(scene.navigation.trailCoordinates() == trail);
    CHECK(scene.named("navigationOverlay")->property("center").value<QGeoCoordinate>() == before);
    const auto last = service.snapshot();
    REQUIRE(last.received_at.has_value());
    if (last.received_at) {
        refresh(service.snapshot(*last.received_at + std::chrono::seconds{2}));
    }
    CHECK(scene.telemetry.telemetryState() == "Stale");
    REQUIRE(scene.editor.renameMission("Edited while stale"));
    scene.panMap();
    CHECK(!(scene.named("navigationMap")->property("following").toBool()));
    auto *recenter = scene.item("recenterControl");
    const auto waypointCount = scene.mission.rowCount();
    QTest::mouseClick(
        scene.window, Qt::LeftButton, Qt::NoModifier,
        recenter->mapToScene({recenter->width() / 2, recenter->height() / 2}).toPoint());
    scene.render();
    CHECK(scene.mission.rowCount() == waypointCount);
    CHECK(scene.editor.addWaypointMode());
    CHECK(scene.named("navigationMap")->property("following").toBool());
    scene.panMap();
    const auto panned =
        scene.named("navigationOverlay")->property("center").value<QGeoCoordinate>();
    REQUIRE(scene.editor.revert());
    CHECK(scene.named("navigationOverlay")->property("center").value<QGeoCoordinate>() == panned);
    CHECK(scene.navigation.trailCoordinates() == trail);
    service.stop();
    refresh(service.snapshot());
    CHECK(scene.telemetry.telemetryState() == "Stopped");
    REQUIRE(scene.editor.renameMission("Edited while stopped"));
    CHECK(scene.navigation.originCoordinate() == origin);
    CHECK(scene.navigation.trailCoordinates() == trail);
    scene.checkRoute();
    scene.render();
}

TEST_CASE("Audit double click and rapid clicks cannot duplicate one shot placement") {
    EditScene scene;
    scene.editor.beginAddWaypoint();
    const auto point = scene.mapPoint();
    QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, point);
    QTest::mouseDClick(scene.window, Qt::LeftButton, Qt::NoModifier, point);
    QTest::mouseRelease(scene.window, Qt::LeftButton, Qt::NoModifier, point);
    scene.render();
    CHECK(scene.mission.rowCount() == 6);
    CHECK(!(scene.editor.addWaypointMode()));
    REQUIRE(scene.editor.revert());
    scene.checkRoute(); // Let MapItemView retire the previous placement before arming again.
    scene.render();
    scene.editor.beginAddWaypoint();
    for (int click = 0; click < 5; ++click)
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, point);
    scene.render();
    CHECK(scene.mission.rowCount() == 6);
    CHECK(!(scene.editor.addWaypointMode()));
    scene.checkRoute();
}

TEST_CASE("Audit every map control cancel marker and copyright band excludes placement") {
    EditScene scene;
    scene.navigation.observe({true, 7, 1, 39.001, 32, 0});
    scene.editor.beginAddWaypoint();
    for (auto *control : scene.item("mapControls")->childItems()) {
        if (control->objectName() != "recenterControl" &&
            control->property("modelData").toString().isEmpty())
            continue;
        QTest::mouseClick(
            scene.window, Qt::LeftButton, Qt::NoModifier,
            control->mapToScene({control->width() / 2, control->height() / 2}).toPoint());
        scene.render();
        CHECK(scene.mission.rowCount() == 5);
        CHECK(scene.editor.addWaypointMode());
    }
    auto *source = scene.marker(101)->property("sourceItem").value<QQuickItem *>();
    REQUIRE(source != nullptr);
    const auto camera =
        scene.named("navigationOverlay")->property("center").value<QGeoCoordinate>();
    QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier,
                      source->mapToScene({19, 15}).toPoint());
    CHECK(scene.editor.selectedWaypointId() == 101);
    CHECK(scene.editor.addWaypointMode());
    CHECK(scene.mission.rowCount() == 5);
    CHECK(scene.named("navigationOverlay")->property("center").value<QGeoCoordinate>() == camera);
    scene.click("mapAddButton"); // The same control is CANCEL while placement is armed.
    CHECK(!(scene.editor.addWaypointMode()));
    scene.clickMap();
    CHECK(scene.mission.rowCount() == 5);
    scene.named("navigationMap")->setProperty("backgroundProvider", "aerocommand-unavailable-test");
    scene.named("navigationMap")->setProperty("onlineEnabled", true);
    scene.editor.beginAddWaypoint();
    scene.render();
    auto *viewport = scene.item("mapViewport");
    QTest::mouseClick(
        scene.window, Qt::LeftButton, Qt::NoModifier,
        viewport->mapToScene({viewport->width() / 2, viewport->height() - 10}).toPoint());
    scene.render();
    CHECK(scene.mission.rowCount() == 5);
    CHECK(scene.editor.addWaypointMode());
    auto *background = scene.item("backgroundControl");
    QTest::mouseClick(
        scene.window, Qt::LeftButton, Qt::NoModifier,
        background->mapToScene({background->width() / 2, background->height() / 2}).toPoint());
    CHECK(scene.mission.rowCount() == 5);
    CHECK(scene.editor.addWaypointMode());
}

TEST_CASE("Audit numeric form parsing rejects malformed text and accepts ordinary decimals") {
    EditScene scene;
    const auto baseline = scene.application.current();
    scene.type("waypointLongitudeInput", "32");
    for (const auto &text : QStringList{"", "   ", "abc", "1e309", "NaN", "Infinity", "39,5"}) {
        scene.type("waypointLatitudeInput", text);
        scene.click("manualAddButton");
        scene.error();
        CHECK(scene.application.current() == baseline);
        CHECK(!(scene.editor.dirty()));
    }
    for (const auto &[text, value] :
         std::vector<std::pair<QString, double>>{{"-0", 0}, {" 39.125 ", 39.125}}) {
        scene.type("waypointLatitudeInput", text);
        scene.click("manualAddButton");
        CHECK(scene.editor.selectedLatitude() == value);
        CHECK(scene.editor.errorCode() == 0);
    }
    const auto before = scene.application.current();
    CHECK(!(scene.editor.renameMission(QString(100000, 'a'))));
    scene.error();
    CHECK(scene.application.current() == before);
    REQUIRE(scene.editor.revert());
    CHECK(!(scene.named("missionEditError")->property("visible").toBool()));
}

TEST_CASE("Audit QML selection and marker identity preserve the full uint32 range") {
    EditScene scene;
    REQUIRE(scene.editor.replaceBaseline(domain::Mission{
        test_mission_id(UINT32_MAX),
        "Full width",
        {{test_waypoint_id(UINT32_MAX), {39.001, 32, 40}, 15, domain::WaypointAction::Hold}}}));
    scene.checkRoute();
    QQmlExpression selection{QQmlEngine::contextForObject(scene.root.get()), scene.root.get(),
                             QStringLiteral("editor.selectWaypoint(4294967295)")};
    CHECK(selection.evaluate().toBool());
    CHECK(!(selection.hasError()));
    CHECK(scene.editor.selectedWaypointId() == UINT32_MAX);
    CHECK(scene.marker(UINT32_MAX)->property("waypointId").toDouble() == 4294967295.0);
    CHECK(scene.named("waypointLatitudeInput")->property("text").toString() == "39.001");
    CHECK(scene.named("waypointActionInput")->property("currentIndex").toInt() == 1);
    REQUIRE(scene.editor.addWaypoint(39.002, 32, 40, 15, 0));
    CHECK(scene.editor.selectedWaypointId() == 1);
    REQUIRE(scene.editor.revert());
    CHECK(!(scene.editor.hasSelection()));
    CHECK(scene.mission.missionId() == UINT32_MAX);
    scene.checkRoute();
}
