#include "../unit/test_aircraft_id.hpp"
#include "../unit/test_mission.hpp"
#include "mission_view_model.hpp"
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
#include <QtTest/QTest>
#include <aerocommand/communication/udp.hpp>
#include <aerocommand/domain/demo_flight.hpp>
#include <algorithm>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <functional>
#include <memory>

namespace {
using aerocommand::presentation::NavigationViewModel;
using aerocommand::presentation::TelemetryViewModel;
using namespace std::chrono_literals;

bool waitUntil(const std::function<bool()> &ready) {
    if (ready()) {
        return true;
    }
    QEventLoop loop;
    QTimer timer;
    QObject::connect(&timer, &QTimer::timeout, &loop, [&] {
        if (ready()) {
            loop.quit();
        }
    });
    timer.start(10);
    QTimer::singleShot(2000, &loop, &QEventLoop::quit);
    loop.exec();
    return ready();
}

struct MapScene {
    NavigationViewModel navigation;
    aerocommand::presentation::MissionViewModel mission;
    TelemetryViewModel telemetry;
    QStringList warnings;
    QQmlEngine engine;
    QQuickWindow host;
    std::unique_ptr<QObject> root;
    QQuickWindow *window{};

    explicit MapScene(bool main = false, bool unavailableProvider = false) {
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [this](const QList<QQmlError> &errors) {
                             for (const auto &error : errors) {
                                 warnings.append(error.toString());
                             }
                         });
        QQmlComponent component{&engine};
        component.loadFromModule("AeroCommand", main ? "Main" : "NavigationMap");
        INFO(component.errorString().toStdString());
        REQUIRE(component.isReady());
        QVariantMap properties{{"navigation", QVariant::fromValue(&navigation)},
                               {"mission", QVariant::fromValue(&mission)}};
        if (main) {
            properties.insert("telemetry", QVariant::fromValue(&telemetry));
        } else if (unavailableProvider) {
            properties.insert("onlineEnabled", true);
            properties.insert("backgroundProvider", "aerocommand-unavailable-test");
        }
        root.reset(component.createWithInitialProperties(properties));
        INFO(component.errorString().toStdString());
        REQUIRE(root != nullptr);
        window = qobject_cast<QQuickWindow *>(root.get());
        if (window == nullptr) {
            auto *item = qobject_cast<QQuickItem *>(root.get());
            REQUIRE(item != nullptr);
            host.resize(800, 600);
            item->setParentItem(host.contentItem());
            item->setSize({800, 600});
            window = &host;
        }
        window->show();
        REQUIRE(waitUntil([&] { return overlay()->property("mapReady").toBool(); }));
    }
    QObject *named(const char *name) const {
        auto *result = root->findChild<QObject *>(QString::fromUtf8(name));
        REQUIRE(result != nullptr);
        return result;
    }
    QObject *overlay() const { return named("navigationOverlay"); }
    QObject *map() const {
        auto *result = root->findChild<QObject *>(QStringLiteral("navigationMap"));
        return result != nullptr ? result : root.get();
    }
    void render(const QString &name = {}) {
        bool rendered = false;
        QEventLoop loop;
        QObject::connect(
            window, &QQuickWindow::frameSwapped, &loop,
            [&] {
                rendered = true;
                loop.quit();
            },
            Qt::QueuedConnection);
        QTimer::singleShot(2000, &loop, &QEventLoop::quit);
        window->update();
        loop.exec();
        REQUIRE(rendered);
        INFO(warnings.join('\n').toStdString());
        CHECK(warnings.isEmpty());
        const auto directory = qEnvironmentVariable("AEROCOMMAND_RENDER_ARTIFACT_DIR");
        if (!directory.isEmpty() && !name.isEmpty()) {
            REQUIRE(QDir{}.mkpath(directory));
            REQUIRE(window->grabWindow().save(QDir{directory}.filePath(name + ".png")));
        }
    }
    void observe(quint32 sequence, double latitude, double longitude, double heading = 0) {
        navigation.observe({true, 7, sequence, latitude, longitude, heading});
    }
    void refresh(const aerocommand::application::TelemetrySnapshot &snapshot) {
        telemetry.refresh(snapshot);
        navigation.observe({telemetry.hasTelemetry(), telemetry.aircraftId(), telemetry.sequence(),
                            telemetry.latitude(), telemetry.longitude(), telemetry.heading()});
    }
    void checkItems() const {
        CHECK(named("aircraftMarker")->property("coordinate").value<QGeoCoordinate>() ==
              navigation.currentCoordinate());
        CHECK(named("originMarker")->property("coordinate").value<QGeoCoordinate>() ==
              navigation.originCoordinate());
        CHECK(named("flightTrail")->property("path").value<QList<QGeoCoordinate>>() ==
              navigation.trailCoordinates());
        CHECK(named("aircraftSymbol")->property("rotation").toDouble() == navigation.heading());
    }
    QList<QObject *> missionMarkers() const {
        QList<QObject *> result;
        for (auto *item : overlay()->property("mapItems").value<QObjectList>()) {
            if (item->objectName().startsWith("missionWaypoint-")) {
                result.append(item);
            }
        }
        std::sort(result.begin(), result.end(), [](const QObject *left, const QObject *right) {
            return left->property("sequence").toInt() < right->property("sequence").toInt();
        });
        return result;
    }
    void checkMission() const {
        REQUIRE(waitUntil([&] { return missionMarkers().size() == mission.rowCount(); }));
        const auto markers = missionMarkers();
        CHECK(named("missionRoute")->property("path").value<QList<QGeoCoordinate>>() ==
              mission.routeCoordinates());
        CHECK(named("missionRoute")->property("visible").toBool() == (mission.rowCount() > 1));
        for (int i = 0; i < markers.size(); ++i) {
            CHECK(markers[i]->inherits("QDeclarativeGeoMapQuickItem"));
            CHECK(markers[i]->property("coordinate").value<QGeoCoordinate>() ==
                  mission.routeCoordinates()[i]);
            CHECK(markers[i]->property("sequence").toInt() == i + 1);
            CHECK(markers[i]->property("waypointId").toDouble() ==
                  mission
                      .data(mission.index(i, 0),
                            aerocommand::presentation::MissionViewModel::WaypointIdRole)
                      .toUInt());
            auto *source = markers[i]->property("sourceItem").value<QQuickItem *>();
            REQUIRE(source != nullptr);
            const auto texts = source->findChildren<QObject *>();
            REQUIRE(std::any_of(texts.begin(), texts.end(), [&](const QObject *text) {
                return text->property("text").toString() == "WP" + QString::number(i + 1);
            }));
        }
    }
    void checkAnchor() const {
        auto *mapItem = qobject_cast<QQuickItem *>(overlay());
        auto *marker = qobject_cast<QQuickItem *>(named("aircraftMarker"));
        REQUIRE(mapItem != nullptr);
        REQUIRE(marker != nullptr);
        QPointF projected;
        REQUIRE(QMetaObject::invokeMethod(
            overlay(), "fromCoordinate", Q_RETURN_ARG(QPointF, projected),
            Q_ARG(QGeoCoordinate, navigation.currentCoordinate()), Q_ARG(bool, false)));
        const auto anchored =
            marker->mapToItem(mapItem, marker->property("anchorPoint").toPointF());
        CHECK(anchored.x() == Catch::Approx(projected.x()).margin(1));
        CHECK(anchored.y() == Catch::Approx(projected.y()).margin(1));
    }
};
} // namespace

TEST_CASE("Provider free map has no fake markers and uses real geographic items") {
    MapScene scene;
    scene.render("navigation-waiting");
    CHECK_FALSE(scene.map()->property("onlineEnabled").toBool());
    CHECK(scene.named("syntheticBackdrop")->property("visible").toBool());
    CHECK(scene.root->findChild<QObject *>("osmBaseMap") == nullptr);
    CHECK(!(scene.named("aircraftMarker")->property("visible").toBool()));
    CHECK(!(scene.named("originMarker")->property("visible").toBool()));
    CHECK(!(scene.named("flightTrail")->property("visible").toBool()));
    CHECK(scene.overlay()->property("center").value<QGeoCoordinate>() == QGeoCoordinate{0, 0});
    CHECK(scene.map()->property("backgroundStatus").toString().contains("BACKGROUND OFF"));
    REQUIRE(QMetaObject::invokeMethod(scene.map(), "recenter"));
    CHECK(scene.navigation.trailPointCount() == 0);
    scene.observe(0, 39, 32);
    scene.observe(1, 39.001, 32.002);
    scene.render("navigation-live");
    scene.checkItems();
    scene.checkAnchor();
    CHECK(scene.named("aircraftMarker")->inherits("QDeclarativeGeoMapQuickItem"));
    CHECK(scene.named("flightTrail")->inherits("QDeclarativePolylineMapItem"));
    CHECK(scene.named("aircraftMarker")->property("visible").toBool());
    CHECK(scene.named("originMarker")->property("visible").toBool());
    CHECK(scene.named("flightTrail")->property("visible").toBool());
    CHECK(scene.navigation.originCoordinate() == QGeoCoordinate{39, 32});
    scene.navigation.observe({true, 8, 1, 30, 40});
    scene.render();
    scene.checkItems();
    CHECK(scene.navigation.originCoordinate() == QGeoCoordinate{30, 40});
    CHECK(scene.navigation.trailPointCount() == 1);
    auto *const retainedOverlay = scene.overlay();
    auto *const retainedPolyline = scene.named("flightTrail");
    for (quint32 i = 0; i < 1100; ++i) {
        scene.navigation.observe({true, 8, i + 2, 30 + i / 100000.0, 40, 90});
    }
    scene.render();
    scene.checkItems();
    CHECK(scene.navigation.trailPointCount() == 1024);
    CHECK(scene.navigation.trailCoordinates().first() == QGeoCoordinate{30.00076, 40});
    CHECK(scene.navigation.trailCoordinates().last() == QGeoCoordinate{30.01099, 40});
    CHECK(scene.navigation.originCoordinate() == QGeoCoordinate{30, 40});
    CHECK(scene.overlay() == retainedOverlay);
    CHECK(scene.named("flightTrail") == retainedPolyline);
}

TEST_CASE("Map heading orientation points north east south west and wraps to north") {
    MapScene scene;
    quint32 sequence = 0;
    for (const double heading : {0.0, 90.0, 180.0, 270.0, 359.0, 0.0, 1.0}) {
        scene.observe(sequence++, 39, 32, heading);
        scene.render();
        CHECK(scene.named("aircraftSymbol")->property("rotation").toDouble() == heading);
        scene.checkItems();
    }
}

TEST_CASE(
    "Unavailable background provider leaves geographic overlay and presentation operational") {
    MapScene scene{false, true};
    REQUIRE(scene.map()->setProperty("telemetryState", "Live"));
    scene.observe(0, 39, 32);
    scene.observe(1, 39.001, 32.002);
    scene.render("navigation-provider-unavailable");
    CHECK(!(scene.map()->property("backgroundReady").toBool()));
    CHECK(scene.map()->property("backgroundStatus").toString() == "BACKGROUND UNAVAILABLE");
    CHECK(scene.overlay()->property("mapReady").toBool());
    CHECK(scene.map()->property("telemetryState").toString() == "Live");
    CHECK(scene.named("osmBaseMap")->property("copyrightsVisible").toBool());
    CHECK(scene.named("overlayClip")->property("clip").toBool());
    CHECK(scene.overlay()->property("height").toDouble() -
              scene.named("overlayClip")->property("height").toDouble() ==
          48);
    scene.checkItems();
    REQUIRE(scene.map()->setProperty("onlineEnabled", false));
    scene.observe(2, 39.002, 32.003);
    scene.render();
    CHECK(scene.navigation.trailPointCount() == 3);
    scene.checkItems();
    scene.checkAnchor();
}

TEST_CASE(
    "Actual mouse pan disables follow wheel zooms and recenter restores geographic tracking") {
    MapScene scene{true};
    scene.observe(0, 39, 32);
    REQUIRE(QMetaObject::invokeMethod(scene.map(), "zoomBy", Q_ARG(double, -3.0)));
    scene.render();
    CHECK(scene.overlay()->property("center").value<QGeoCoordinate>() == QGeoCoordinate{39, 32});
    auto *viewport = qobject_cast<QQuickItem *>(scene.named("mapViewport"));
    REQUIRE(viewport != nullptr);
    const auto start =
        viewport->mapToScene({viewport->width() / 2, viewport->height() / 2}).toPoint();
    QTest::mousePress(scene.window, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(scene.window, start + QPoint{30, 20});
    QTest::mouseMove(scene.window, start + QPoint{70, 40});
    QTest::mouseRelease(scene.window, Qt::LeftButton, Qt::NoModifier, start + QPoint{70, 40});
    scene.render();
    CHECK(!(scene.map()->property("following").toBool()));
    const auto panned = scene.overlay()->property("center").value<QGeoCoordinate>();
    CHECK(panned != QGeoCoordinate{39, 32});
    scene.observe(1, 39.01, 32.01);
    scene.render();
    CHECK(scene.overlay()->property("center").value<QGeoCoordinate>() == panned);
    const double zoom = scene.overlay()->property("zoomLevel").toDouble();
    QWheelEvent wheel{QPointF{start},
                      scene.window->mapToGlobal(start),
                      {},
                      {0, 120},
                      Qt::NoButton,
                      Qt::NoModifier,
                      Qt::NoScrollPhase,
                      false};
    QCoreApplication::sendEvent(scene.window, &wheel);
    scene.render();
    CHECK(scene.overlay()->property("zoomLevel").toDouble() == zoom + 1);
    auto *control = qobject_cast<QQuickItem *>(scene.named("recenterControl"));
    REQUIRE(control != nullptr);
    QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier,
                      control->mapToScene({control->width() / 2, control->height() / 2}).toPoint());
    scene.render();
    CHECK(scene.map()->property("following").toBool());
    CHECK(scene.overlay()->property("center").value<QGeoCoordinate>() ==
          scene.navigation.currentCoordinate());
    CHECK(scene.overlay()->property("zoomLevel").toDouble() == zoom + 1);
    auto *const retainedOverlay = scene.overlay();
    auto *const retainedTrail = scene.named("flightTrail");
    scene.observe(2, 39.02, 32.02);
    scene.render();
    CHECK(scene.map()->property("following").toBool());
    CHECK(scene.overlay()->property("center").value<QGeoCoordinate>() ==
          QGeoCoordinate{39.02, 32.02});
    scene.navigation.observe({true, 8, 2, 40, 33, 90});
    scene.render();
    CHECK(scene.map()->property("following").toBool());
    CHECK(scene.overlay()->property("zoomLevel").toDouble() == zoom + 1);
    REQUIRE(QMetaObject::invokeMethod(scene.map(), "panBy", Q_ARG(double, 30), Q_ARG(double, 10)));
    const auto resetPanned = scene.overlay()->property("center").value<QGeoCoordinate>();
    scene.navigation.observe({true, 9, 2, 41, 34, 180});
    scene.render();
    CHECK(!(scene.map()->property("following").toBool()));
    CHECK(scene.overlay()->property("center").value<QGeoCoordinate>() == resetPanned);
    CHECK(scene.overlay()->property("zoomLevel").toDouble() == zoom + 1);
    CHECK(scene.overlay() == retainedOverlay);
    CHECK(scene.named("flightTrail") == retainedTrail);
    CHECK(scene.named("originMarker")->property("rotation").toDouble() == 0);
    for (const double steps : {-1000.0, 1000.0}) {
        REQUIRE(QMetaObject::invokeMethod(scene.map(), "zoomBy", Q_ARG(double, steps)));
        scene.render();
        const double bounded = scene.overlay()->property("zoomLevel").toDouble();
        CHECK(bounded == (steps < 0 ? 2 : 18));
    }
    // A map click is read-only, and markers remain geographic as the camera changes.
    const auto path = scene.navigation.trailCoordinates();
    QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, start);
    CHECK(scene.navigation.trailCoordinates() == path);
    scene.checkItems();
}

TEST_CASE(
    "Map retains geographic dateline and high latitude inputs without non finite item geometry") {
    MapScene scene;
    quint32 sequence = 0;
    for (const auto &coordinate : QList<QGeoCoordinate>{{0, 179.9},
                                                        {0, 179.99},
                                                        {0, -179.99},
                                                        {0, -179.9},
                                                        {0, 179.999999},
                                                        {0, -179.999999},
                                                        {0, -180},
                                                        {0, 180},
                                                        {85, 20},
                                                        {-85, -20},
                                                        {90, -180},
                                                        {-90, -180}}) {
        scene.observe(sequence++, coordinate.latitude(), coordinate.longitude());
        scene.render();
        scene.checkItems();
        if (sequence == 4) {
            // Crossing the dateline produces a short geographic segment, not a world-wide line.
            CHECK(scene.named("flightTrail")->property("width").toDouble() < 3000);
        }
        for (const auto *name :
             {"navigationOverlay", "aircraftMarker", "originMarker", "flightTrail"}) {
            const auto *item = qobject_cast<QQuickItem *>(scene.named(name));
            REQUIRE(item != nullptr);
            CHECK(std::isfinite(item->x()));
            CHECK(std::isfinite(item->y()));
            CHECK(std::isfinite(item->width()));
            CHECK(std::isfinite(item->height()));
        }
        CHECK(scene.overlay()->property("center").value<QGeoCoordinate>().isValid());
    }
}

TEST_CASE("Navigation cockpit remains usable at all desktop sizes without external tiles") {
    MapScene scene{true};
    aerocommand::domain::DemoFlight flight{test_aircraft_id(), {39, 32, 0}};
    aerocommand::application::TelemetrySnapshot snapshot;
    snapshot.packet = aerocommand::telemetry::map_state(flight.state(), {0, 0});
    snapshot.freshness = aerocommand::application::TelemetryFreshness::Live;
    scene.refresh(snapshot);
    const bool auditOsm = qEnvironmentVariableIntValue("AEROCOMMAND_AUDIT_OSM") == 1;
    if (auditOsm) {
        REQUIRE(scene.map()->setProperty("onlineEnabled", true));
    }
    for (const auto size :
         {QSize{1280, 720}, QSize{1296, 736}, QSize{1600, 900}, QSize{1920, 1080}}) {
        scene.window->resize(size);
        scene.render("navigation-cockpit-" + QString::number(size.width()));
        if (auditOsm) {
            QQuickItem *notice = nullptr;
            REQUIRE(waitUntil([&] {
                for (auto *item : scene.named("osmBaseMap")->findChildren<QQuickItem *>()) {
                    if (item->inherits("QDeclarativeGeoMapCopyrightNotice") && item->height() > 0) {
                        notice = item;
                        return true;
                    }
                }
                return false;
            }));
            REQUIRE(notice != nullptr);
            CHECK(notice->isVisible());
            auto *viewport = qobject_cast<QQuickItem *>(scene.named("mapViewport"));
            REQUIRE(viewport != nullptr);
            const QRectF bounds{notice->mapToItem(viewport, QPointF{}), notice->size()};
            CHECK(QRectF{QPointF{}, viewport->size()}.contains(bounds));
            CHECK(bounds.top() >= scene.named("overlayClip")->property("height").toDouble());
            const auto *controls = qobject_cast<QQuickItem *>(scene.named("mapControls"));
            REQUIRE(controls != nullptr);
            CHECK(!(bounds.intersects(
                QRectF{controls->mapToItem(viewport, QPointF{}), controls->size()})));
            scene.render("navigation-osm-attribution-" + QString::number(size.width()));
        }
        auto *mapItem = qobject_cast<QQuickItem *>(scene.map());
        REQUIRE(mapItem != nullptr);
        CHECK(mapItem->width() >= 440);
        CHECK(mapItem->height() > 250);
        for (const auto *name :
             {"mapViewport", "mapControls", "backgroundControl", "mapBackgroundStatus"}) {
            auto *item = qobject_cast<QQuickItem *>(scene.named(name));
            REQUIRE(item != nullptr);
            const QRectF bounds{item->mapToItem(mapItem, QPointF{}),
                                QSizeF{item->width(), item->height()}};
            CHECK(QRectF{0, 0, mapItem->width(), mapItem->height()}.contains(bounds));
        }
    }
}

TEST_CASE("Real UDP updates map coherently with Stale recovery and Stopped retention") {
    auto receiver = std::make_unique<aerocommand::communication::UdpReceiver>("127.0.0.1", 0);
    const auto port = receiver->local_port();
    aerocommand::application::LiveTelemetryService service{std::move(receiver)};
    aerocommand::communication::UdpSender sender{"127.0.0.1", port};
    aerocommand::domain::DemoFlight flight{test_aircraft_id(), {39, 32, 0}};
    MapScene scene{true};
    scene.mission.replace(aerocommand::application::demonstration_mission());
    scene.refresh(service.snapshot());
    REQUIRE(scene.map()->setProperty("backgroundProvider", "aerocommand-unavailable-test"));
    REQUIRE(scene.map()->setProperty("onlineEnabled", true));
    scene.render();
    CHECK(scene.map()->property("backgroundStatus").toString() == "BACKGROUND UNAVAILABLE");
    CHECK(scene.telemetry.telemetryState() == "Waiting");
    CHECK(!(scene.navigation.hasPosition()));
    for (const quint32 sequence : {0U, 1U, 2U}) {
        for (int i = 0; i < 100; ++i) {
            flight.step();
        }
        sender.send(aerocommand::telemetry::encode(
            aerocommand::telemetry::map_state(flight.state(), {sequence, sequence * 100000ULL})));
        REQUIRE(waitUntil([&] {
            const auto snapshot = service.snapshot();
            if (!snapshot.packet || snapshot.packet->metadata.sequence != sequence) {
                return false;
            }
            scene.refresh(snapshot);
            return true;
        }));
        scene.render("navigation-udp-" + QString::number(sequence));
        scene.checkMission();
        CHECK(scene.telemetry.telemetryState() == "Live");
        CHECK(scene.map()->property("backgroundStatus").toString() == "BACKGROUND UNAVAILABLE");
        CHECK(scene.named("altitudeInstrument")->property("altitude").toDouble() ==
              scene.telemetry.altitude());
        CHECK(scene.named("headingInstrument")->property("heading").toDouble() ==
              scene.telemetry.heading());
        CHECK(scene.navigation.currentCoordinate() ==
              QGeoCoordinate{scene.telemetry.latitude(), scene.telemetry.longitude()});
        scene.checkItems();
        const auto last = service.snapshot();
        REQUIRE(last.received_at.has_value());
        const auto path = scene.navigation.trailCoordinates();
        if (last.received_at) {
            scene.refresh(service.snapshot(*last.received_at + 2s));
        }
        scene.render();
        CHECK(scene.telemetry.telemetryState() == "Stale");
        CHECK(scene.navigation.trailCoordinates() == path);
        scene.checkItems();
    }
    CHECK(scene.navigation.trailPointCount() == 3);
    const auto path = scene.navigation.trailCoordinates();
    service.stop();
    scene.refresh(service.snapshot());
    scene.render("navigation-stopped");
    scene.checkMission();
    CHECK(scene.telemetry.telemetryState() == "Stopped");
    CHECK(scene.navigation.trailCoordinates() == path);
    scene.checkItems();
}

TEST_CASE("Cockpit repeated sequence retains one accepted map pose") {
    MapScene scene{true};
    aerocommand::domain::DemoFlight flight{test_aircraft_id(), {39, 32, 0}};
    aerocommand::application::TelemetrySnapshot snapshot;
    snapshot.packet = aerocommand::telemetry::map_state(flight.state(), {100, 0});
    snapshot.freshness = aerocommand::application::TelemetryFreshness::Live;
    scene.refresh(snapshot);
    const auto coordinate = scene.navigation.currentCoordinate();
    const auto heading = scene.navigation.heading();
    flight.step();
    snapshot.packet = aerocommand::telemetry::map_state(flight.state(), {100, 100000});
    snapshot.packet->latitude_e7 += 1000000;
    snapshot.packet->longitude_e7 += 1000000;
    snapshot.packet->heading_cd = 18000;
    scene.refresh(snapshot);
    CHECK(scene.telemetry.latitude() != coordinate.latitude());
    CHECK(scene.telemetry.longitude() != coordinate.longitude());
    CHECK(scene.telemetry.heading() != heading);
    scene.render();
    CHECK(scene.navigation.currentCoordinate() == coordinate);
    CHECK(scene.navigation.heading() == heading);
    CHECK(scene.navigation.trailPointCount() == 1);
    scene.checkItems();
}

TEST_CASE("Pan before first observation preserves chosen zoom through recenter") {
    MapScene scene;
    REQUIRE(QMetaObject::invokeMethod(scene.map(), "zoomBy", Q_ARG(double, 3)));
    REQUIRE(QMetaObject::invokeMethod(scene.map(), "panBy", Q_ARG(double, 30), Q_ARG(double, 10)));
    const auto center = scene.overlay()->property("center").value<QGeoCoordinate>();
    scene.observe(1, 39, 32);
    scene.render();
    CHECK(scene.overlay()->property("center").value<QGeoCoordinate>() == center);
    CHECK(scene.overlay()->property("zoomLevel").toDouble() == 6);
    REQUIRE(QMetaObject::invokeMethod(scene.map(), "recenter"));
    scene.observe(2, 40, 33);
    scene.render();
    CHECK(scene.map()->property("following").toBool());
    CHECK(scene.overlay()->property("center").value<QGeoCoordinate>() == QGeoCoordinate{40, 33});
    CHECK(scene.overlay()->property("zoomLevel").toDouble() == 6);
}

TEST_CASE(
    "Mission map starts empty then displays ordered geographic route independently of telemetry") {
    MapScene scene{true};
    scene.render();
    scene.checkMission();
    CHECK(scene.missionMarkers().isEmpty());
    CHECK(scene.telemetry.telemetryState() == "Waiting");
    scene.mission.replace(aerocommand::application::demonstration_mission());
    scene.render("mission-waiting");
    scene.checkMission();
    CHECK(scene.named("missionNameLabel")->property("text").toString() == "Aero Demo Route");
    CHECK(scene.named("missionDistanceLabel")->property("text").toString().startsWith("5 WP"));
    CHECK(!(scene.navigation.hasPosition()));
    CHECK(!(scene.named("originMarker")->property("visible").toBool()));
    CHECK(scene.overlay()->property("center").value<QGeoCoordinate>() ==
          scene.mission.routeCoordinates().first());
    const auto missionPath = scene.mission.routeCoordinates();
    auto *const routeItem = scene.named("missionRoute");
    const auto initialMarkers = scene.missionMarkers();
    int missionChanges = 0;
    QObject::connect(&scene.mission, &aerocommand::presentation::MissionViewModel::missionChanged,
                     &scene.mission, [&] { ++missionChanges; });
    scene.observe(0, 39, 32, 90);
    scene.observe(1, 39.0005, 32.0005, 90);
    scene.render("mission-live");
    scene.checkItems();
    scene.checkMission();
    CHECK(scene.navigation.originCoordinate() != scene.mission.routeCoordinates().first());
    for (quint32 i = 2; i < 102; ++i) {
        scene.observe(i, 39 + i / 100000.0, 32, 90);
    }
    scene.render();
    CHECK(missionChanges == 0);
    CHECK(scene.mission.routeCoordinates() == missionPath);
    CHECK(scene.named("missionRoute") == routeItem);
    CHECK(scene.missionMarkers() == initialMarkers);
    CHECK(scene.navigation.trailPointCount() == 102);
    CHECK(scene.navigation.originCoordinate() == QGeoCoordinate{39, 32});
}

TEST_CASE("Mission map replacement clears old markers route and summary without changing aircraft "
          "origin") {
    using namespace aerocommand;
    MapScene scene{true};
    scene.mission.replace(application::demonstration_mission());
    scene.observe(0, 39, 32);
    scene.render();
    scene.checkMission();
    const auto origin = scene.navigation.originCoordinate();
    const auto trail = scene.navigation.trailCoordinates();
    const application::MissionReadModel replacement{domain::Mission{
        test_mission_id(UINT32_MAX),
        "Replacement route",
        {{test_waypoint_id(UINT32_MAX), {39.01, 32.01, 30}, 0, domain::WaypointAction::Hold}}}};
    scene.mission.replace(replacement);
    scene.render("mission-replaced");
    scene.checkMission();
    REQUIRE(scene.missionMarkers().size() == 1);
    CHECK(scene.missionMarkers().first()->objectName() == "missionWaypoint-4294967295");
    QQmlExpression missionIdExpression{scene.engine.rootContext(), scene.root.get(),
                                       "mission.missionId"};
    CHECK(missionIdExpression.evaluate().toDouble() == static_cast<double>(UINT32_MAX));
    CHECK(!(missionIdExpression.hasError()));
    CHECK(scene.named("missionNameLabel")->property("text").toString() == "Replacement route");
    CHECK(scene.navigation.originCoordinate() == origin);
    CHECK(scene.navigation.trailCoordinates() == trail);
    scene.mission.clear();
    scene.render();
    scene.checkMission();
    CHECK(scene.missionMarkers().empty());
    CHECK(scene.named("missionNameLabel")->property("text").toString() == "No mission loaded");
    const auto telemetryState = scene.telemetry.telemetryState();
    scene.mission.replace(application::demonstration_mission());
    scene.render("mission-reloaded");
    scene.checkMission();
    CHECK(scene.missionMarkers().size() == 5);
    CHECK(scene.named("missionNameLabel")->property("text").toString() == "Aero Demo Route");
    CHECK(scene.navigation.originCoordinate() == origin);
    CHECK(scene.navigation.trailCoordinates() == trail);
    CHECK(scene.telemetry.telemetryState() == telemetryState);
}

TEST_CASE("Mission dateline route retains short geographic path and waypoint order") {
    using namespace aerocommand;
    MapScene scene;
    scene.mission.replace(application::MissionReadModel{domain::Mission{
        test_mission_id(9),
        "Dateline route",
        {{test_waypoint_id(90), {0, 179.9, 10}, 10, domain::WaypointAction::Pass},
         {test_waypoint_id(2), {0, -179.9, 10}, 10, domain::WaypointAction::Hold}}}});
    scene.overlay()->setProperty("center", QVariant::fromValue(QGeoCoordinate{0, 180}));
    scene.overlay()->setProperty("zoomLevel", 9);
    scene.render("mission-dateline");
    scene.checkMission();
    CHECK(scene.mission.totalDistanceMeters() ==
          Catch::Approx(22238.98532891175).epsilon(0).margin(1e-6));
    const auto markers = scene.missionMarkers();
    REQUIRE(markers.size() == 2);
    const auto *mapItem = qobject_cast<QQuickItem *>(scene.overlay());
    REQUIRE(mapItem != nullptr);
    QList<QPointF> anchors;
    for (const auto *marker : markers) {
        const auto *item = qobject_cast<const QQuickItem *>(marker);
        REQUIRE(item != nullptr);
        const auto anchor = item->mapToItem(mapItem, marker->property("anchorPoint").toPointF());
        CHECK(mapItem->boundingRect().contains(anchor));
        anchors.append(anchor);
    }
    CHECK(std::abs(anchors[1].x() - anchors[0].x()) < mapItem->width() / 2);
}

TEST_CASE("Mission markers cannot be moved by pointer interaction and follow remains operational") {
    MapScene scene;
    scene.mission.replace(aerocommand::application::demonstration_mission());
    scene.observe(0, 39, 32);
    scene.render();
    scene.checkMission();
    const auto path = scene.mission.routeCoordinates();
    const auto origin = scene.navigation.originCoordinate();
    auto *marker = qobject_cast<QQuickItem *>(scene.missionMarkers().first());
    REQUIRE(marker != nullptr);
    const auto start = marker->mapToScene(marker->property("anchorPoint").toPointF()).toPoint();
    QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mousePress(scene.window, Qt::LeftButton, Qt::NoModifier, start);
    QTest::mouseMove(scene.window, start + QPoint{30, 20});
    QTest::mouseMove(scene.window, start + QPoint{70, 40});
    QTest::mouseRelease(scene.window, Qt::LeftButton, Qt::NoModifier, start + QPoint{70, 40});
    scene.render();
    CHECK(!(scene.map()->property("following").toBool()));
    const auto center = scene.overlay()->property("center").value<QGeoCoordinate>();
    scene.observe(1, 39.001, 32.001);
    scene.render();
    CHECK(scene.overlay()->property("center").value<QGeoCoordinate>() == center);
    REQUIRE(QMetaObject::invokeMethod(scene.map(), "zoomBy", Q_ARG(double, -2)));
    const auto zoom = scene.overlay()->property("zoomLevel").toDouble();
    REQUIRE(QMetaObject::invokeMethod(scene.map(), "recenter"));
    scene.observe(2, 39.002, 32.002);
    scene.render();
    CHECK(scene.map()->property("following").toBool());
    CHECK(scene.overlay()->property("center").value<QGeoCoordinate>() ==
          scene.navigation.currentCoordinate());
    CHECK(scene.overlay()->property("zoomLevel").toDouble() == zoom);
    CHECK(scene.mission.routeCoordinates() == path);
    CHECK(scene.navigation.originCoordinate() == origin);
    scene.checkMission();
}

TEST_CASE(
    "Mission cockpit summary and route survive all telemetry states and desktop resolutions") {
    using namespace aerocommand;
    MapScene scene{true};
    scene.mission.replace(application::demonstration_mission());
    domain::DemoFlight flight{test_aircraft_id(), {39, 32, 0}};
    application::TelemetrySnapshot snapshot;
    for (const auto size :
         {QSize{1280, 720}, QSize{1296, 736}, QSize{1600, 900}, QSize{1920, 1080}}) {
        scene.window->resize(size);
        for (const auto state :
             {application::TelemetryFreshness::Waiting, application::TelemetryFreshness::Live,
              application::TelemetryFreshness::Stale, application::TelemetryFreshness::Stopped}) {
            snapshot.freshness = state;
            if (state == application::TelemetryFreshness::Live) {
                snapshot.packet = telemetry::map_state(flight.state(), {1, 0});
            }
            scene.refresh(snapshot);
            scene.render("mission-cockpit-" + QString::number(size.width()) + "-" +
                         scene.telemetry.telemetryState());
            scene.checkMission();
            CHECK(scene.named("missionRoute")->property("visible").toBool());
            QList<QRectF> bounds;
            for (const char *name :
                 {"attitudeInstrument", "altitudeInstrument", "speedInstrument",
                  "verticalSpeedInstrument", "headingInstrument", "batteryInstrument",
                  "gpsInstrument", "missionSummary", "navigationMap", "telemetryStateIndicator"}) {
                const auto *item = qobject_cast<QQuickItem *>(scene.named(name));
                REQUIRE(item != nullptr);
                CHECK(item->isVisible());
                CHECK(item->width() > 0);
                CHECK(item->height() > 0);
                const QRectF rectangle{item->mapToScene(QPointF{}), item->size()};
                CHECK(QRectF{QPointF{}, QSizeF{size}}.contains(rectangle));
                for (const auto &previous : bounds) {
                    CHECK(!(rectangle.intersects(previous)));
                }
                bounds.append(rectangle);
            }
        }
    }
}
