#include "../unit/test_aircraft_id.hpp"
#include "mission_view_model.hpp"
#include "navigation_view_model.hpp"
#include "telemetry_view_model.hpp"
#include <QDir>
#include <QEventLoop>
#include <QFont>
#include <QImage>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QRawFont>
#include <QTimer>
#include <QtTest/QTest>
#include <aerocommand/communication/udp.hpp>
#include <aerocommand/domain/demo_flight.hpp>
#include <algorithm>
#include <array>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cmath>
#include <functional>
#include <memory>
#include <numbers>

namespace {
using aerocommand::application::TelemetryFreshness;
using aerocommand::application::TelemetrySnapshot;
using aerocommand::presentation::TelemetryViewModel;
using namespace std::chrono_literals;

struct Scene {
    QStringList warnings;
    aerocommand::presentation::NavigationViewModel navigation;
    aerocommand::presentation::MissionViewModel mission;
    QQmlEngine engine;
    QQuickWindow host;
    std::unique_ptr<QObject> root;
    QQuickWindow *window{}; // Borrowed from root or host, both owned by this fixture.

    explicit Scene(const char *type, const QVariantMap &properties = {}) {
        QObject::connect(&engine, &QQmlEngine::warnings, &engine,
                         [this](const QList<QQmlError> &errors) {
                             for (const auto &error : errors) {
                                 warnings.append(error.toString());
                             }
                         });
        QQmlComponent component{&engine};
        component.loadFromModule("AeroCommand", QString::fromUtf8(type));
        INFO(component.errorString().toStdString());
        REQUIRE(component.isReady());
        auto initial = properties;
        if (QString::fromUtf8(type) == QStringLiteral("Main")) {
            initial.insert("navigation", QVariant::fromValue(&navigation));
            initial.insert("mission", QVariant::fromValue(&mission));
            initial.insert("onlineMapEnabled", false);
        }
        root.reset(component.createWithInitialProperties(initial));
        INFO(component.errorString().toStdString());
        REQUIRE(root != nullptr);
        window = qobject_cast<QQuickWindow *>(root.get());
        if (window == nullptr) {
            auto *item = qobject_cast<QQuickItem *>(root.get());
            REQUIRE(item != nullptr);
            host.resize(640, 480);
            item->setParentItem(host.contentItem());
            item->setWidth(640);
            item->setHeight(480);
            window = &host;
        }
        window->show();
    }

    QImage render(const QString &artifact = {}) {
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
        auto frame = window->grabWindow();
        REQUIRE(!frame.isNull());
        INFO(warnings.join('\n').toStdString());
        CHECK(warnings.isEmpty());
        const auto directory = qEnvironmentVariable("AEROCOMMAND_RENDER_ARTIFACT_DIR");
        if (!directory.isEmpty() && !artifact.isEmpty()) {
            REQUIRE(QDir{}.mkpath(directory));
            REQUIRE(frame.save(QDir{directory}.filePath(artifact + ".png")));
        }
        return frame;
    }

    QQuickItem *item(const char *name) const {
        auto *found = root->findChild<QQuickItem *>(QString::fromUtf8(name));
        REQUIRE(found != nullptr);
        return found;
    }
};

TelemetrySnapshot representative() {
    TelemetrySnapshot snapshot;
    auto &packet = snapshot.packet.emplace();
    packet.aircraft_id = 7;
    packet.metadata = {123, 12500000};
    packet.latitude_e7 = 411234567;
    packet.longitude_e7 = 291234567;
    packet.altitude_mm = 42500;
    packet.ground_speed_mmps = 15000;
    packet.vertical_speed_mmps = 2000;
    packet.heading_cd = 12345;
    packet.pitch_cd = 800;
    packet.roll_cd = 1500;
    packet.battery_permille = 876;
    packet.gps_satellites = 14;
    packet.flight_mode = aerocommand::telemetry::FlightMode::GentleTurn;
    packet.system_status = aerocommand::telemetry::SystemStatus::Active;
    snapshot.freshness = TelemetryFreshness::Live;
    return snapshot;
}

void check_bindings(const Scene &scene, const TelemetryViewModel &model) {
    const std::array<std::pair<const char *, const char *>, 7> contracts = {
        {{"attitudeInstrument", "pitch"},
         {"headingInstrument", "heading"},
         {"altitudeInstrument", "altitude"},
         {"speedInstrument", "groundSpeed"},
         {"verticalSpeedInstrument", "verticalSpeed"},
         {"batteryInstrument", "battery"},
         {"gpsInstrument", "satellites"}}};
    for (const auto &[name, property] : contracts) {
        const auto *item = scene.item(name);
        const char *source =
            std::string_view{property} == "satellites" ? "gpsSatellites" : property;
        CHECK(item->property(property).toDouble() == model.property(source).toDouble());
        CHECK(item->property("hasData").toBool() == model.hasTelemetry());
    }
    CHECK(scene.item("attitudeInstrument")->property("roll").toDouble() == model.roll());
    CHECK(scene.item("telemetryStateIndicator")->property("telemetryState").toString() ==
          model.telemetryState());
}

bool wait_until(const std::function<bool()> &ready) {
    if (ready()) {
        return true;
    }
    QEventLoop loop;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
        if (ready()) {
            loop.quit();
        }
    });
    poll.start(10); // Test-only bounded polling; production GUI remains at 100 ms.
    QTimer::singleShot(2000, &loop, &QEventLoop::quit);
    loop.exec();
    return ready();
}
} // namespace

TEST_CASE("Horizon renders missing data and neutral attitude safely") {
    Scene scene{"ArtificialHorizon", {{"pitch", 50.0}, {"roll", 120.0}}};
    scene.render("horizon-waiting");
    CHECK(scene.root->property("pitchOffset").toDouble() == 0);
    CHECK(scene.item("horizonRollPlane")->rotation() == 0);
    REQUIRE(scene.root->setProperty("hasData", true));
    REQUIRE(scene.root->setProperty("pitch", 0.0));
    REQUIRE(scene.root->setProperty("roll", 0.0));
    scene.render("horizon-level");
    CHECK(scene.item("horizonPitchPlane")->y() == 0);
    CHECK(scene.item("horizonRollPlane")->rotation() == 0);
}

TEST_CASE("Horizon pitch translation rotates with roll around a fixed aircraft reference") {
    Scene scene{"ArtificialHorizon", {{"hasData", true}}};
    scene.render();
    auto *pitch = scene.item("horizonPitchPlane");
    auto *roll = scene.item("horizonRollPlane");
    auto *reference = scene.item("aircraftReference");
    const auto fixed = reference->mapToScene(QPointF{});
    const double scale = scene.root->property("pixelsPerDegree").toDouble();
    REQUIRE(scale > 0);
    for (const double bank : {-60.0, 0.0, 60.0, -180.0, 180.0}) {
        REQUIRE(scene.root->setProperty("roll", bank));
        REQUIRE(scene.root->setProperty("pitch", 0.0));
        const auto neutral = pitch->mapToScene(QPointF{pitch->width() / 2, pitch->height() / 2});
        for (const double angle : {-20.0, 20.0}) {
            REQUIRE(scene.root->setProperty("pitch", angle));
            const auto moved = pitch->mapToScene(QPointF{pitch->width() / 2, pitch->height() / 2});
            const double radians = -bank * std::numbers::pi / 180;
            CHECK(moved.x() - neutral.x() ==
                  Catch::Approx(-std::sin(radians) * angle * scale).margin(1e-6));
            CHECK(moved.y() - neutral.y() ==
                  Catch::Approx(std::cos(radians) * angle * scale).margin(1e-6));
            CHECK(roll->rotation() == -bank);
            CHECK(reference->mapToScene(QPointF{}) == fixed);
            if (std::abs(bank) < 180) {
                scene.render("horizon-bank-" + QString::number(bank) + "-pitch-" +
                             QString::number(angle));
            }
        }
    }
    scene.render("horizon-inverted");
}

TEST_CASE("Extreme horizon pitch is visually bounded without changing its measurement") {
    Scene scene{"ArtificialHorizon", {{"hasData", true}}};
    for (const double angle : {-90.0, 90.0}) {
        REQUIRE(scene.root->setProperty("pitch", angle));
        REQUIRE(scene.root->setProperty("roll", angle * 2));
        scene.render(angle < 0 ? "horizon-negative-extreme" : "horizon-positive-extreme");
        CHECK(scene.root->property("pitch").toDouble() == angle);
        CHECK(scene.root->property("visualPitch").toDouble() == angle / 2);
        CHECK(std::isfinite(scene.item("horizonPitchPlane")->y()));
    }
}

TEST_CASE("Compass card has correct cardinal labels and a periodic north wrap") {
    Scene scene{"HeadingIndicator", {{"hasData", true}}};
    for (const auto &[angle, expected] :
         std::array<std::pair<int, QString>, 4>{{{0, "N"}, {90, "E"}, {180, "S"}, {270, "W"}}}) {
        QString label;
        REQUIRE(QMetaObject::invokeMethod(scene.root.get(), "labelFor",
                                          Q_RETURN_ARG(QString, label), Q_ARG(int, angle)));
        CHECK(label == expected);
        REQUIRE(scene.root->setProperty("heading", angle));
        scene.render();
        CHECK(scene.root->property("visualHeading").toDouble() == angle);
    }
    REQUIRE(scene.root->setProperty("heading", 359.0));
    scene.render("heading-359");
    const auto before = scene.item("compassTape")->x();
    REQUIRE(scene.root->setProperty("heading", 0.0));
    scene.render("heading-000");
    const auto after = scene.item("compassTape")->x();
    const auto scale = scene.root->property("pixelsPerDegree").toDouble();
    // The repeated 360-degree card makes the apparent displacement one degree.
    CHECK(after - before - 360 * scale == Catch::Approx(-scale));
    REQUIRE(scene.root->setProperty("hasData", false));
    CHECK(scene.root->property("displayText").toString() == QString::fromUtf8("\u2014"));
    CHECK(scene.root->property("visualHeading").toDouble() == 0);
}

TEST_CASE("Primary readouts distinguish missing data zero and signed vertical motion") {
    for (const auto &[type, property] : std::array<std::pair<const char *, const char *>, 3>{
             {{"Altimeter", "altitude"},
              {"AirspeedIndicator", "groundSpeed"},
              {"VerticalSpeedIndicator", "verticalSpeed"}}}) {
        Scene scene{type};
        scene.render();
        CHECK(scene.root->property("displayText").toString() == QString::fromUtf8("\u2014"));
        REQUIRE(scene.root->setProperty("hasData", true));
        REQUIRE(scene.root->setProperty(property, 0.0));
        CHECK(scene.root->property("displayText").toString() == "0.0");
        REQUIRE(scene.root->setProperty(property, 12.3));
        CHECK(scene.root->property("displayText").toString() == "12.3");
        scene.render();
        if (std::string_view{type} == "VerticalSpeedIndicator") {
            CHECK(scene.root->property("motionText").toString() == "CLIMB");
            REQUIRE(scene.root->setProperty(property, -2.5));
            CHECK(scene.root->property("displayText").toString() == "-2.5");
            CHECK(scene.root->property("motionText").toString() == "DESCENT");
            CHECK(scene.root->property("visualFraction").toDouble() == -0.5);
            REQUIRE(scene.root->setProperty(property, 0.0));
            CHECK(scene.root->property("motionText").toString() == "LEVEL");
        }
    }
}

TEST_CASE("Battery and GPS show neutral boundary and representative measurements") {
    Scene battery{"BatteryIndicator"};
    Scene gps{"GpsIndicator"};
    CHECK(battery.root->property("displayText").toString() == QString::fromUtf8("\u2014"));
    CHECK(gps.root->property("displayText").toString() == QString::fromUtf8("\u2014"));
    REQUIRE(battery.root->setProperty("hasData", true));
    REQUIRE(gps.root->setProperty("hasData", true));
    for (const double value : {0.0, 87.6, 100.0}) {
        REQUIRE(battery.root->setProperty("battery", value));
        CHECK(battery.root->property("displayText").toString() == QString::number(value, 'f', 1));
    }
    for (const int count : {0, 14, 255}) {
        REQUIRE(gps.root->setProperty("satellites", count));
        CHECK(gps.root->property("displayText").toString() == QString::number(count));
    }
    battery.render();
    gps.render();
}

TEST_CASE("Main renders all desktop sizes in Waiting and Live without overlapping instruments") {
    const auto font = QRawFont::fromFont(QFont{QStringLiteral("Segoe UI"), 16});
    REQUIRE(font.isValid());
    for (const auto character : {U'A', U'0', U'\u00b0', U'\u2014'}) {
        CHECK(font.supportsCharacter(static_cast<uint>(character)));
    }
    TelemetryViewModel model;
    Scene scene{"Main", {{"telemetry", QVariant::fromValue(&model)}}};
    const std::array names = {
        "attitudeInstrument", "altitudeInstrument", "speedInstrument",   "verticalSpeedInstrument",
        "batteryInstrument",  "gpsInstrument",      "headingInstrument", "telemetryStateIndicator"};
    for (const auto size :
         {QSize{1280, 720}, QSize{1296, 736}, QSize{1600, 900}, QSize{1920, 1080}}) {
        scene.window->resize(size);
        for (const bool live : {false, true}) {
            model.refresh(live ? representative() : TelemetrySnapshot{});
            const auto frame =
                scene.render(QString{live ? "live-" : "waiting-"} + QString::number(size.width()) +
                             "x" + QString::number(size.height()));
            // Native fractional DPI can round a window dimension by one logical pixel.
            CHECK(std::abs(scene.window->width() - size.width()) <= 1);
            CHECK(std::abs(scene.window->height() - size.height()) <= 1);
            const auto ratio = scene.window->devicePixelRatio();
            CHECK(std::abs(frame.width() - size.width() * ratio) <= 1);
            CHECK(std::abs(frame.height() - size.height() * ratio) <= 1);
            check_bindings(scene, model);
            std::array<QRectF, 8> bounds;
            for (std::size_t i = 0; i < names.size(); ++i) {
                const auto *item = scene.item(names[i]);
                bounds[i] = {item->mapToScene(QPointF{}), QSizeF{item->width(), item->height()}};
                CHECK(item->isVisible());
                CHECK(item->width() > 0);
                CHECK(item->height() > 0);
                CHECK(QRectF{QPointF{}, QSizeF{size}}.contains(bounds[i]));
                for (const auto *text : item->findChildren<QQuickItem *>()) {
                    if (!text->isVisible() || !text->property("text").isValid())
                        continue;
                    bool clipped = false;
                    for (auto *ancestor = text->parentItem();
                         ancestor != nullptr && ancestor != item;
                         ancestor = ancestor->parentItem()) {
                        clipped = clipped || ancestor->clip();
                    }
                    if (!clipped) {
                        const QRectF label{text->mapToScene(QPointF{}),
                                           QSizeF{text->width(), text->height()}};
                        CHECK(bounds[i].adjusted(-1, -1, 1, 1).contains(label));
                        CHECK(text->property("contentWidth").toDouble() <= text->width() + 1);
                    }
                }
                for (std::size_t j = 0; j < i; ++j) {
                    CHECK(!bounds[i].intersects(bounds[j]));
                }
            }
        }
    }
}

TEST_CASE("Center canvas selects the software fallback or reports that 3D was not built") {
    TelemetryViewModel model;
    Scene scene{"Main",
                {{"telemetry", QVariant::fromValue(&model)},
                 {"quick3dAvailable", AEROCOMMAND_HAS_QUICK3D != 0}}};
    scene.render();
    const auto *canvas = scene.item("centerCanvas");
    CHECK_FALSE(canvas->property("scene3dActive").toBool());
    CHECK(canvas->property("fallbackReason")
              .toString()
              .contains(AEROCOMMAND_HAS_QUICK3D ? "software" : "not built"));
    REQUIRE(scene.root->setProperty("no3d", true));
    CHECK_FALSE(canvas->property("scene3dActive").toBool());
    CHECK(canvas->property("fallbackReason").toString().contains("--no-3d"));
}

TEST_CASE("Camera switches remain interactive in the software fallback") {
    TelemetryViewModel model;
    Scene scene{"Main", {{"telemetry", QVariant::fromValue(&model)}, {"no3d", true}}};
    auto *canvas = scene.item("centerCanvas");
    scene.render();
    REQUIRE_FALSE(canvas->property("scene3dActive").toBool());
    const auto findControl = [](const auto &find, QQuickItem *parent,
                                const QString &name) -> QQuickItem * {
        if (parent->objectName() == name)
            return parent;
        for (auto *child : parent->childItems()) {
            if (auto *control = find(find, child, name))
                return control;
        }
        return nullptr;
    };
    const auto click = [&](const char *name) {
        CAPTURE(name);
        auto *control = findControl(findControl, canvas, QString::fromUtf8(name));
        REQUIRE(control);
        REQUIRE(control->isVisible());
        REQUIRE(control->isEnabled());
        const auto center = control->boundingRect().center();
        QTest::mouseClick(scene.window, Qt::LeftButton, Qt::NoModifier,
                          control->mapToScene(center).toPoint());
        scene.render();
    };
    click("cameraExpandControl");
    CHECK(canvas->property("cameraInsetMode").toString() == "expanded");
    click("cameraSwapControl");
    CHECK(scene.root->property("cameraInsetMode").toString() == "swapped");
    click("cameraSwapControl");
    CHECK(canvas->property("cameraInsetMode").toString() == "normal");
    click("cameraModeORBIT");
    CHECK(canvas->property("cameraMode").toString() == "ORBIT");
    click("cameraModeNOSE");
    CHECK(canvas->property("cameraMode").toString() == "NOSE");
    click("cameraModeCHASE");
    CHECK(canvas->property("cameraMode").toString() == "CHASE");
}

#if AEROCOMMAND_HAS_QUICK3D
TEST_CASE("Requested camera modes interpolate and settle without a render surface") {
    TelemetryViewModel model;
    model.refresh(representative());
    Scene scene{"Main", {{"telemetry", QVariant::fromValue(&model)}, {"no3d", true}}};
    scene.navigation.observe({true, model.aircraftId(), model.sequence(), model.latitude(),
                              model.longitude(), model.heading()});
    auto *canvas = scene.item("centerCanvas");
    QQmlComponent component{&scene.engine};
    component.loadFromModule("AeroCommand", "UavScene3D");
    INFO(component.errorString().toStdString());
    REQUIRE(component.isReady());
    const std::unique_ptr<QObject> cameraScene{component.createWithInitialProperties(
        {{"telemetry", QVariant::fromValue(&model)},
         {"mission", QVariant::fromValue(&scene.mission)},
         {"navigation", QVariant::fromValue(&scene.navigation)},
         {"cockpit", QVariant::fromValue(canvas)}})};
    REQUIRE(cameraScene);
    CHECK(cameraScene->property("cameraTransitionState").toString() == "settled");
    REQUIRE(canvas->setProperty("cameraMode", "ORBIT"));
    CHECK(cameraScene->property("mode").toString() == "ORBIT");
    CHECK(cameraScene->property("cameraTransitionState").toString() == "transitioning");
    REQUIRE(canvas->setProperty("cameraMode", "NOSE"));
    CHECK(cameraScene->property("mode").toString() == "NOSE");
    CHECK(cameraScene->property("cameraTransitionState").toString() == "transitioning");
    QEventLoop loop;
    QTimer::singleShot(900, &loop, &QEventLoop::quit);
    loop.exec();
    CHECK(cameraScene->property("cameraTransitionState").toString() == "settled");
    INFO(scene.warnings.join('\n').toStdString());
    CHECK(scene.warnings.isEmpty());
}
#endif

TEST_CASE("Telemetry states preserve last instrument data in Stale and Stopped") {
    TelemetryViewModel model;
    Scene scene{"Main", {{"telemetry", QVariant::fromValue(&model)}}};
    auto snapshot = representative();
    scene.render();
    CHECK(scene.item("telemetryStateIndicator")
              ->property("displayText")
              .toString()
              .endsWith("WAITING"));
    model.refresh(snapshot);
    scene.render();
    const auto offset = scene.item("horizonPitchPlane")->y();
    const auto rotation = scene.item("horizonRollPlane")->rotation();
    const auto tape = scene.item("compassTape")->x();
    for (const auto freshness : {TelemetryFreshness::Stale, TelemetryFreshness::Stopped}) {
        snapshot.freshness = freshness;
        if (freshness == TelemetryFreshness::Stopped) {
            snapshot.error = "<b>Receive failed</b>";
        }
        model.refresh(snapshot);
        scene.render(freshness == TelemetryFreshness::Stale ? "stale" : "stopped");
        check_bindings(scene, model);
        if (freshness == TelemetryFreshness::Stale) {
            CHECK(scene.item("horizonPitchPlane")->y() == offset);
        }
        // An error row in Stopped can resize the viewport; degrees must be retained.
        CHECK(scene.item("horizonPitchPlane")->y() ==
              Catch::Approx(
                  model.pitch() *
                  scene.item("attitudeInstrument")->property("pixelsPerDegree").toDouble()));
        CHECK(scene.item("horizonRollPlane")->rotation() == rotation);
        CHECK(scene.item("compassTape")->x() == tape);
        CHECK(scene.item("telemetryStateIndicator")
                  ->property("displayText")
                  .toString()
                  .endsWith(model.telemetryState().toUpper()));
    }
    CHECK(scene.item("telemetryError")->property("text").toString() == model.error());
    CHECK(scene.item("telemetryError")->property("textFormat").toInt() == 0);
}

TEST_CASE("Real UDP simulator phase samples update every instrument and retain the final state") {
    auto receiver = std::make_unique<aerocommand::communication::UdpReceiver>("127.0.0.1", 0);
    const auto port = receiver->local_port();
    aerocommand::application::LiveTelemetryService service{std::move(receiver)};
    aerocommand::communication::UdpSender sender{"127.0.0.1", port};
    aerocommand::domain::DemoFlight flight{test_aircraft_id(), {39, 32, 0}};
    TelemetryViewModel model;
    Scene scene{"Main", {{"telemetry", QVariant::fromValue(&model)}}};
    int step = 0;
    for (const int target : {0, 100, 350, 600, 800, 950}) {
        while (step < target) {
            flight.step();
            ++step;
        }
        const auto packet = aerocommand::telemetry::map_state(
            flight.state(),
            {static_cast<std::uint32_t>(target), static_cast<std::uint64_t>(target) * 100000});
        sender.send(aerocommand::telemetry::encode(packet));
        REQUIRE(wait_until([&] {
            const auto snapshot = service.snapshot();
            if (snapshot.packet &&
                snapshot.packet->metadata.sequence == static_cast<std::uint32_t>(target)) {
                model.refresh(snapshot);
                return true;
            }
            return false;
        }));
        scene.render("udp-phase-" + QString::number(target));
        check_bindings(scene, model);
        const auto phase = model.flightMode();
        const std::array phases = {QStringLiteral("Idle"),    QStringLiteral("Climb"),
                                   QStringLiteral("Cruise"),  QStringLiteral("GentleTurn"),
                                   QStringLiteral("Descent"), QStringLiteral("Landed")};
        const std::array targets = {0, 100, 350, 600, 800, 950};
        const auto index = static_cast<std::size_t>(
            std::find(targets.begin(), targets.end(), target) - targets.begin());
        CHECK(phase == phases[index]);
        if (target == 0 || target == 950) {
            CHECK(model.altitude() == 0);
            CHECK(model.groundSpeed() == 0);
        } else if (target == 100) {
            CHECK(model.altitude() == 10);
            CHECK(model.verticalSpeed() == 2);
            CHECK(model.pitch() > 0);
        } else if (target == 350) {
            CHECK(model.altitude() == 40);
            CHECK(model.groundSpeed() == 20);
            CHECK(model.verticalSpeed() == 0);
        } else if (target == 600) {
            CHECK(model.heading() == 105);
            CHECK(model.roll() > 0);
        } else if (target == 800) {
            CHECK(model.altitude() == 30);
            CHECK(model.verticalSpeed() == -2);
            CHECK(model.pitch() < 0);
        }
        CHECK(scene.item("altitudeInstrument")->property("altitude").toDouble() ==
              Catch::Approx(packet.altitude_mm / 1000.0));
        CHECK(scene.item("horizonRollPlane")->rotation() == Catch::Approx(-packet.roll_cd / 100.0));
        CHECK(scene.item("headingInstrument")->property("heading").toDouble() ==
              Catch::Approx(packet.heading_cd / 100.0));
        CHECK(scene.item("speedInstrument")->property("groundSpeed").toDouble() ==
              Catch::Approx(packet.ground_speed_mmps / 1000.0));
        CHECK(scene.item("verticalSpeedInstrument")->property("verticalSpeed").toDouble() ==
              Catch::Approx(packet.vertical_speed_mmps / 1000.0));
        CHECK(scene.item("batteryInstrument")->property("battery").toDouble() ==
              Catch::Approx(packet.battery_permille / 10.0));
        CHECK(scene.item("gpsInstrument")->property("satellites").toUInt() ==
              packet.gps_satellites);
        CHECK(scene.item("horizonPitchPlane")->y() ==
              Catch::Approx(
                  packet.pitch_cd / 100.0 *
                  scene.item("attitudeInstrument")->property("pixelsPerDegree").toDouble()));
    }
    const auto last = service.snapshot();
    REQUIRE(last.received_at.has_value());
    if (last.received_at) {
        model.refresh(service.snapshot(*last.received_at + 1s));
        scene.render();
        CHECK(model.telemetryState() == "Stale");
        check_bindings(scene, model);
    }
    service.stop();
    model.refresh(service.snapshot());
    scene.render();
    CHECK(model.telemetryState() == "Stopped");
    check_bindings(scene, model);
}

TEST_CASE("Audit horizon pivots and clipping survive resize and combined extreme attitudes") {
    Scene scene{"ArtificialHorizon", {{"hasData", true}}};
    auto *item = qobject_cast<QQuickItem *>(scene.root.get());
    REQUIRE(item != nullptr);
    auto *viewport = scene.item("horizonViewport");
    auto *plane = scene.item("horizonRollPlane");
    auto *pitch = scene.item("horizonPitchPlane");
    for (const auto size : {QSize{320, 720}, QSize{960, 300}, QSize{640, 480}, QSize{1280, 720},
                            QSize{1600, 900}, QSize{1920, 1080}}) {
        scene.window->resize(size);
        item->setSize(size);
        for (const double bank : {-180.0, -90.0, -30.0, 0.0, 30.0, 90.0, 180.0}) {
            for (const double angle : {-45.0, 0.0, 45.0}) {
                REQUIRE(item->setProperty("roll", bank));
                REQUIRE(item->setProperty("pitch", angle));
                const auto frame = scene.render();
                const QPointF center{viewport->width() / 2, viewport->height() / 2};
                const auto pivot = plane->mapToItem(viewport, center);
                CHECK(pivot.x() == Catch::Approx(center.x()).margin(1e-6));
                CHECK(pivot.y() == Catch::Approx(center.y()).margin(1e-6));
                CHECK(plane->transformOrigin() == QQuickItem::Center);
                const auto extent = item->property("planeExtent").toDouble();
                for (const auto corner : {QPointF{4, 4}, QPointF{viewport->width() - 4, 4},
                                          QPointF{4, viewport->height() - 4},
                                          QPointF{viewport->width() - 4, viewport->height() - 4}}) {
                    const auto local = pitch->mapFromItem(viewport, corner);
                    CHECK(std::abs(local.x() - center.x()) < extent);
                    CHECK(std::abs(local.y() - center.y()) < extent);
                    const auto pixel =
                        viewport->mapToScene(corner) * scene.window->devicePixelRatio();
                    CHECK(frame.pixelColor(qRound(pixel.x()), qRound(pixel.y())) !=
                          QColor{"#19232e"});
                }
            }
        }
    }
}

TEST_CASE("Audit required attitude combinations use the viewport center and literal pitch scale") {
    Scene scene{"ArtificialHorizon", {{"hasData", true}}};
    scene.render();
    auto *viewport = scene.item("horizonViewport");
    auto *pitch = scene.item("horizonPitchPlane");
    auto *reference = scene.item("aircraftReference");
    const auto fixed = reference->mapToScene(QPointF{});
    for (const auto &[angle, bank] : std::array<std::pair<double, double>, 7>{
             {{0, 0}, {10, 0}, {-10, 0}, {0, 30}, {0, -30}, {10, 30}, {-10, -30}}}) {
        REQUIRE(scene.root->setProperty("pitch", angle));
        REQUIRE(scene.root->setProperty("roll", bank));
        scene.render("audit-pitch-" + QString::number(angle) + "-roll-" + QString::number(bank));
        const auto scale = viewport->height() / 90;
        const auto radians = -bank * std::numbers::pi / 180;
        const auto center = pitch->mapToItem(viewport, {pitch->width() / 2, pitch->height() / 2});
        CHECK(center.x() ==
              Catch::Approx(viewport->width() / 2 - std::sin(radians) * angle * scale));
        CHECK(center.y() ==
              Catch::Approx(viewport->height() / 2 + std::cos(radians) * angle * scale));
        CHECK(scene.root->property("pixelsPerDegree").toDouble() == scale);
        CHECK(reference->mapToScene(QPointF{}) == fixed);
    }
    for (const double angle : {-90.0, -45.01, -45.0, 45.0, 45.01, 90.0}) {
        REQUIRE(scene.root->setProperty("pitch", angle));
        CHECK(scene.root->property("pitch").toDouble() == angle);
        CHECK(pitch->y() ==
              Catch::Approx(std::clamp(angle, -45.0, 45.0) * viewport->height() / 90));
    }
}

TEST_CASE("Audit fixed roll scale has an independent moving bank index") {
    Scene scene{"ArtificialHorizon", {{"hasData", true}, {"pitch", 10.0}}};
    scene.render();
    const auto *viewport = scene.item("horizonViewport");
    const auto *index = scene.item("rollIndicator");
    const auto radius = scene.root->property("rollRadius").toDouble() - 19;
    for (const double bank : {0.0, -30.0, 30.0, -90.0, 90.0, -180.0, 180.0}) {
        REQUIRE(scene.root->setProperty("roll", bank));
        const auto center = index->mapToItem(viewport, {index->width() / 2, index->height() / 2});
        const auto radians = -bank * std::numbers::pi / 180;
        CHECK(center.x() == Catch::Approx(viewport->width() / 2 + std::sin(radians) * radius));
        CHECK(center.y() == Catch::Approx(viewport->height() / 2 - std::cos(radians) * radius));
        CHECK(index->isVisible());
    }
    REQUIRE(scene.root->setProperty("hasData", false));
    CHECK(!index->isVisible());
}

TEST_CASE("Audit north wrap keeps canonical readout and instantiated cardinal positions") {
    Scene scene{"HeadingIndicator", {{"hasData", true}}};
    for (const double angle : {358.0, 359.0, 359.9, 359.99, 0.0, 1.0, 2.0}) {
        REQUIRE(scene.root->setProperty("heading", angle));
        scene.render();
        const auto text = scene.root->property("displayText").toString();
        CHECK(!text.startsWith("360"));
        CHECK(text.endsWith(QString::fromUtf8("\u00b0")));
        const auto *tape = scene.item("compassTape");
        bool north = false;
        for (const auto *tick : tape->childItems()) {
            const auto degrees = tick->property("degrees");
            if (!degrees.isValid())
                continue;
            CHECK(tick->x() == degrees.toDouble() * 3);
            if (degrees.toInt() % 90 == 0) {
                const auto label = tick->childItems().constLast()->property("text").toString();
                const auto canonical = ((degrees.toInt() % 360) + 360) % 360;
                CHECK(label == (canonical == 0     ? "N"
                                : canonical == 90  ? "E"
                                : canonical == 180 ? "S"
                                                   : "W"));
                north = north || canonical == 0;
            }
        }
        CHECK(north);
        if (angle == 359.99)
            CHECK(text == QString::fromUtf8("0.0\u00b0"));
    }
}

TEST_CASE("Audit metadata updates retain row delegates and refresh their values") {
    const auto rows = [](const QString &value) {
        return QVariantList{QVariantMap{{"label", "Sequence"}, {"value", value}}};
    };
    Scene scene{"TelemetryCard", {{"heading", "SNAPSHOT"}, {"rows", rows("1")}}};
    scene.render();
    const auto delegates = [&] {
        QList<QQuickItem *> result;
        QList<QQuickItem *> pending{qobject_cast<QQuickItem *>(scene.root.get())};
        while (!pending.isEmpty()) {
            auto *item = pending.takeLast();
            if (item->property("rowData").isValid())
                result.append(item);
            pending.append(item->childItems());
        }
        return result;
    };
    const auto before = delegates();
    REQUIRE(before.size() == 1);
    REQUIRE(scene.root->setProperty("rows", rows("2")));
    scene.render();
    CHECK(delegates() == before);
    CHECK(before.constFirst()->childItems().constLast()->property("text").toString() == "2");
}
