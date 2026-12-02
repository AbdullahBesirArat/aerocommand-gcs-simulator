#include "frame_capture.hpp"
#include "launch_options.hpp"
#include "mission_document_view_model.hpp"
#include "mission_editor_view_model.hpp"
#include "mission_view_model.hpp"
#include "navigation_view_model.hpp"
#include "telemetry_view_model.hpp"
#include <QCoreApplication>
#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QQmlApplicationEngine>
#if AEROCOMMAND_HAS_QUICK3D
#include "synthetic_ground.hpp"
#include <QQuickImageProvider>
#endif
#include <QQuickWindow>
#include <QSGRendererInterface>
#include <QTimer>
#include <aerocommand/communication/udp.hpp>
#include <algorithm>
#include <iostream>
#include <memory>
#include <stdexcept>

#if AEROCOMMAND_HAS_QUICK3D
namespace {
class GroundImageProvider : public QQuickImageProvider {
  public:
    GroundImageProvider() : QQuickImageProvider(QQuickImageProvider::Image) {}
    QImage requestImage(const QString &, QSize *size, const QSize &) override {
        using aerocommand::presentation::SyntheticGroundTexture;
        constexpr int width = SyntheticGroundTexture::imageSize;
        if (size != nullptr) {
            *size = QSize{width, width};
        }
        static const auto pixels =
            SyntheticGroundTexture::generate(aerocommand::presentation::syntheticGroundSeed, true);
        return {reinterpret_cast<const uchar *>(pixels.constData()), width, width,
                QImage::Format_RGBA8888};
    }
};
} // namespace
#endif

int main(int argc, char *argv[]) {
    if (qEnvironmentVariableIsEmpty("QSG_RENDER_LOOP"))
        qputenv("QSG_RENDER_LOOP", "threaded");
    QGuiApplication app{argc, argv};
    QCoreApplication::setApplicationName(QStringLiteral("AeroCommand"));
    QCoreApplication::setApplicationVersion(QStringLiteral("0.1.0"));
    aerocommand::presentation::LaunchOptions options;
    try {
        std::vector<std::string> arguments;
        const auto appArguments = app.arguments();
        for (qsizetype i = 1; i < appArguments.size(); ++i) {
            arguments.push_back(appArguments[i].toStdString());
        }
        options = aerocommand::presentation::parseLaunchOptions(arguments);
    } catch (const std::exception &error) {
        std::cerr << error.what() << '\n' << aerocommand::presentation::launchUsage << '\n';
        return 1;
    }
    const bool capture = !options.captureDirectory.empty();
    const auto capturePath = QString::fromStdString(options.captureDirectory);
    const QDir captureDir{capturePath};
    if (capture && !captureDir.exists() && !QDir{}.mkpath(capturePath)) {
        std::cerr << "Cannot create capture directory: " << options.captureDirectory << '\n';
        return 1;
    }
    const bool smoke = options.smoke;
    const bool verify = options.verify;
    auto port = options.port;
    const auto reportListening = [&] {
        std::cout << "Listening " << options.address << ':' << port << '\n' << std::flush;
    };
    std::unique_ptr<aerocommand::application::LiveTelemetryService> service;
    aerocommand::application::TelemetrySnapshot initial;
    try {
        auto receiver =
            std::make_unique<aerocommand::communication::UdpReceiver>(options.address, port);
        port = receiver->local_port();
        service =
            std::make_unique<aerocommand::application::LiveTelemetryService>(std::move(receiver));
        if (!capture) {
            reportListening();
        }
    } catch (const std::exception &error) {
        initial.freshness = aerocommand::application::TelemetryFreshness::Stopped;
        initial.error = error.what();
        std::cerr << "Receiver startup failed: " << error.what() << '\n';
        if (capture || options.exitAfterStaleMs) {
            return 1;
        }
    }
    aerocommand::presentation::TelemetryViewModel model;
    model.refresh(initial);
    aerocommand::presentation::NavigationViewModel navigation;
    aerocommand::presentation::MissionViewModel mission;
    aerocommand::application::MissionEditor missionEditor{
        aerocommand::application::demonstration_mission_definition()};
    aerocommand::presentation::MissionEditorViewModel editor{missionEditor, mission};
    aerocommand::presentation::MissionDocumentViewModel documents{missionEditor, editor};
    auto engine = std::make_unique<QQmlApplicationEngine>();
#if AEROCOMMAND_HAS_QUICK3D
    engine->addImageProvider(QStringLiteral("synthetic-ground"), new GroundImageProvider);
#endif
    engine->setInitialProperties(
        {{QStringLiteral("telemetry"), QVariant::fromValue(&model)},
         {QStringLiteral("navigation"), QVariant::fromValue(&navigation)},
         {QStringLiteral("mission"), QVariant::fromValue(&mission)},
         {QStringLiteral("editor"), QVariant::fromValue(&editor)},
         {QStringLiteral("documents"), QVariant::fromValue(&documents)},
         {QStringLiteral("onlineMapEnabled"), options.onlineMapEnabled},
#if AEROCOMMAND_HAS_QUICK3D
         {QStringLiteral("syntheticGroundExtent"), aerocommand::presentation::syntheticTerrainSize},
#endif
         {QStringLiteral("quick3dAvailable"), AEROCOMMAND_HAS_QUICK3D != 0},
         {QStringLiteral("no3d"), options.no3d},
         {QStringLiteral("width"), options.width},
         {QStringLiteral("height"), options.height},
         {QStringLiteral("flags"),
          options.frameless ? int(Qt::Window | Qt::FramelessWindowHint) : int(Qt::Window)},
         {QStringLiteral("cameraInsetMode"), QString::fromStdString(options.cameraInsetMode)},
         {QStringLiteral("initialCameraMode"),
          QString::fromStdString(options.cameraMode).toUpper()}});
    engine->loadFromModule("AeroCommand", "Main");
    if (engine->rootObjects().isEmpty()) {
        std::cerr << "Failed to load QML root\n";
        return 1;
    }
    auto *window = qobject_cast<QQuickWindow *>(engine->rootObjects().constFirst());
    if (window == nullptr || !window->isVisible()) {
        std::cerr << "Visible QML window required\n";
        return 1;
    }
    if (options.frameless) {
        window->setGeometry(0, 0, options.width, options.height);
    }
    if (smoke) {
        // Exercise the compiled editor component as well as the ordinary cockpit.
        editor.setEditingEnabled(true);
    }
    bool saw_waiting = false;
    bool saw_live = false;
    bool saw_live_frame = false;
    QString last_state;
    QString last_error = QString::fromStdString(initial.error);
    std::size_t nextSnapshot = 0;
    std::size_t nextCamera = 0;
    std::size_t nextInset = 0;
    QString lastPhase;
    QElapsedTimer wallClock;
    wallClock.start();
    QElapsedTimer staleClock;
    qint64 lastPollMs = 0;
    qint64 maxLivePollGapMs = 0;
    bool staleHandled = false;
    bool waitingSaved = false;
    std::unique_ptr<aerocommand::presentation::FrameCapture> recorder;
    QTimer frameTimer;
    frameTimer.setTimerType(Qt::PreciseTimer);
    frameTimer.setInterval(1000 / options.captureFps);
    if (capture) {
        recorder = std::make_unique<aerocommand::presentation::FrameCapture>(*window, captureDir,
                                                                             frameTimer.interval());
        QObject::connect(&frameTimer, &QTimer::timeout, recorder.get(),
                         &aerocommand::presentation::FrameCapture::requestFrame);
    }
    QTimer poll;
    auto *canvas = window->findChild<QObject *>(QStringLiteral("centerCanvas"));
    const auto *captureMap = window->findChild<QObject *>(QStringLiteral("navigationMap"));
    if (capture) {
        // Let the asynchronous 3D loader finish before capturing the Waiting frame.
        QObject::connect(
            window, &QQuickWindow::frameSwapped, &poll,
            [&] {
                if (!waitingSaved &&
                    (canvas == nullptr || canvas->property("captureSceneReady").toBool()) &&
                    (captureMap == nullptr || captureMap->property("backdropReady").toBool())) {
                    if (window->rendererInterface()->graphicsApi() ==
                        QSGRendererInterface::Software) {
                        std::cerr << "Frame capture requires a Qt RHI renderer.\n";
                        QCoreApplication::exit(1);
                        return;
                    }
                    waitingSaved = true;
                    recorder->snapshot(QStringLiteral("waiting.png"));
                    reportListening();
                }
            },
            Qt::QueuedConnection);
    }
    // Callback context is destroyed before the captured locals, engine, model, and service.
    QObject::connect(&poll, &QTimer::timeout, &poll, [&] {
        if (capture && !waitingSaved) {
            return;
        }
        const auto pollMs = wallClock.elapsed();
        if (last_state == QStringLiteral("Live"))
            maxLivePollGapMs = qMax(maxLivePollGapMs, pollMs - lastPollMs);
        lastPollMs = pollMs;
        if (service) {
            model.refresh(service->snapshot());
            navigation.observe({model.hasTelemetry(), model.aircraftId(), model.sequence(),
                                model.latitude(), model.longitude(), model.heading()});
        }
        const auto applyScript = [&](const auto &script, std::size_t &next, QObject *target,
                                     const char *property, bool uppercase) {
            while (next < script.size() && model.simulationTime() >= script[next].seconds) {
                auto mode = QString::fromStdString(script[next].mode);
                target->setProperty(property, uppercase ? mode.toUpper() : mode);
                std::cout << "Script " << property << '=' << mode.toStdString()
                          << " simulationTime=" << model.simulationTime() << '\n';
                ++next;
            }
        };
        if (canvas)
            applyScript(options.cameraScript, nextCamera, canvas, "cameraMode", true);
        applyScript(options.insetScript, nextInset, window, "cameraInsetMode", false);
        if (model.hasTelemetry() && model.flightMode() != lastPhase) {
            lastPhase = model.flightMode();
            std::cout << "Phase " << lastPhase.toStdString()
                      << " simulationTime=" << model.simulationTime() << '\n'
                      << std::flush;
        }
        const bool inWindow = options.captureWindows.empty() ||
                              std::any_of(options.captureWindows.begin(),
                                          options.captureWindows.end(), [&](const auto &range) {
                                              return model.simulationTime() >= range.begin &&
                                                     model.simulationTime() <= range.end;
                                          });
        if (recorder) {
            recorder->setStamp({model.simulationTime(), model.sequence(), wallClock.elapsed(),
                                model.telemetryState(),
                                canvas ? canvas->property("cameraMode").toString().toLower()
                                       : QString::fromStdString(options.cameraMode),
                                window->property("cameraInsetMode").toString()});
        }
        if (model.error() != last_error) {
            last_error = model.error();
            if (!last_error.isEmpty()) {
                std::cerr << "Receiver failed: " << last_error.toStdString() << '\n';
            }
        }
        if (model.telemetryState() != last_state) {
            last_state = model.telemetryState();
            if (last_state == QStringLiteral("Stale")) {
                staleClock.start();
            }
            saw_waiting = saw_waiting || last_state == QStringLiteral("Waiting");
            saw_live = saw_live || last_state == QStringLiteral("Live");
            std::cout << "Telemetry " << last_state.toStdString()
                      << " sequence=" << model.sequence() << " altitude=" << model.altitude()
                      << " valid=" << model.validPackets() << '\n'
                      << std::flush;
        }
        // Optionally keep recording the genuine Live -> Stale transition for a bounded time.
        const bool staleCapture = last_state == QStringLiteral("Stale") &&
                                  options.captureStaleMs > 0 && staleClock.isValid() &&
                                  staleClock.elapsed() <= options.captureStaleMs;
        const bool captureState = last_state == QStringLiteral("Live") || staleCapture;
        if (captureState && capture && inWindow && !frameTimer.isActive()) {
            std::cout << "Capture rendering API=" << window->rendererInterface()->graphicsApi()
                      << " scene3dActive="
                      << (canvas != nullptr && canvas->property("scene3dActive").toBool())
                      << " state=" << last_state.toStdString() << '\n'
                      << std::flush;
            recorder->setLive(true);
            recorder->requestFrame();
            frameTimer.start();
        }
        if (last_state == QStringLiteral("Live") && capture) {
            while (nextSnapshot < options.snapshots.size() &&
                   model.simulationTime() >= options.snapshots[nextSnapshot].seconds) {
                const auto &label = options.snapshots[nextSnapshot].label;
                recorder->snapshot(
                    QStringLiteral("live-t%1.png").arg(QString::fromStdString(label)));
                std::cout << "Snapshot requested=" << label
                          << " simulationTime=" << model.simulationTime() << '\n';
                ++nextSnapshot;
            }
        }
        if (frameTimer.isActive() && (!captureState || !inWindow)) {
            frameTimer.stop();
            recorder->setLive(false);
        }
        if (last_state == QStringLiteral("Stale") && !staleHandled) {
            staleHandled = true;
            if (capture) {
                QTimer::singleShot(1500, Qt::PreciseTimer, &poll,
                                   [&] { recorder->snapshot(QStringLiteral("stale.png")); });
            }
            if (options.exitAfterStaleMs) {
                QTimer::singleShot(*options.exitAfterStaleMs, Qt::PreciseTimer, &poll,
                                   &QCoreApplication::quit);
            }
        }
    });
    poll.start(100);
    QObject::connect(
        window, &QQuickWindow::frameSwapped, &poll,
        [&] {
            if (!smoke && !verify) {
                return;
            }
            const auto instrument_matches = [&](const QString &name, const char *field,
                                                double expected) {
                const auto *item = window->findChild<QObject *>(name);
                return item != nullptr && item->property(field).toDouble() == expected &&
                       item->property("hasData").toBool() == model.hasTelemetry();
            };
            const auto *badge =
                window->findChild<QObject *>(QStringLiteral("telemetryStateIndicator"));
            const auto *marker = window->findChild<QObject *>(QStringLiteral("aircraftMarker"));
            const bool mapBound =
                marker != nullptr &&
                marker->property("heading").toDouble() == navigation.heading() &&
                marker->property("visible").toBool() == navigation.hasPosition() &&
                (!navigation.hasPosition() ||
                 marker->property("coordinate").value<QGeoCoordinate>() ==
                     navigation.currentCoordinate());
            const auto *route = window->findChild<QObject *>(QStringLiteral("missionRoute"));
            const auto *overlay = window->findChild<QObject *>(QStringLiteral("navigationOverlay"));
            const auto *missionName =
                window->findChild<QObject *>(QStringLiteral("missionNameLabel"));
            bool missionBound = route != nullptr && overlay != nullptr && missionName != nullptr &&
                                route->property("path").value<QList<QGeoCoordinate>>() ==
                                    mission.routeCoordinates() &&
                                missionName->property("text").toString() == mission.missionName();
            int waypointCount = 0;
            if (overlay != nullptr) {
                for (const auto *item : overlay->property("mapItems").value<QObjectList>()) {
                    if (!item->objectName().startsWith(QStringLiteral("missionWaypoint-"))) {
                        continue;
                    }
                    ++waypointCount;
                    const int sequence = item->property("sequence").toInt();
                    missionBound = missionBound && sequence > 0 && sequence <= mission.rowCount() &&
                                   item->property("coordinate").value<QGeoCoordinate>() ==
                                       mission.routeCoordinates()[sequence - 1];
                }
            }
            // Qt Location incubates delegates across frames. Verify their bindings
            // once all waypoints exist, with the existing verification timeout.
            if (overlay != nullptr && waypointCount < mission.rowCount()) {
                window->update();
                return;
            }
            missionBound = missionBound && waypointCount == mission.rowCount();
            const bool bound =
                window->property("observedTelemetryState").toString() == model.telemetryState() &&
                window->property("observedAltitude").toDouble() == model.altitude() &&
                window->property("observedSequence").toDouble() == model.sequence() &&
                window->property("observedSimulationTime").toDouble() == model.simulationTime() &&
                instrument_matches(QStringLiteral("attitudeInstrument"), "pitch", model.pitch()) &&
                instrument_matches(QStringLiteral("attitudeInstrument"), "roll", model.roll()) &&
                instrument_matches(QStringLiteral("headingInstrument"), "heading",
                                   model.heading()) &&
                instrument_matches(QStringLiteral("altitudeInstrument"), "altitude",
                                   model.altitude()) &&
                instrument_matches(QStringLiteral("speedInstrument"), "groundSpeed",
                                   model.groundSpeed()) &&
                instrument_matches(QStringLiteral("verticalSpeedInstrument"), "verticalSpeed",
                                   model.verticalSpeed()) &&
                instrument_matches(QStringLiteral("batteryInstrument"), "battery",
                                   model.battery()) &&
                instrument_matches(QStringLiteral("gpsInstrument"), "satellites",
                                   model.gpsSatellites()) &&
                window->findChild<QObject *>(QStringLiteral("navigationOverlay")) != nullptr &&
                mapBound && missionBound && navigation.hasPosition() == model.hasTelemetry() &&
                (!navigation.hasPosition() ||
                 (navigation.currentCoordinate().latitude() == model.latitude() &&
                  navigation.currentCoordinate().longitude() == model.longitude())) &&
                badge != nullptr &&
                badge->property("telemetryState").toString() == model.telemetryState();
            if (smoke) {
                const auto *error_item =
                    window->findChild<QObject *>(QStringLiteral("telemetryError"));
                const bool error_bound =
                    error_item != nullptr &&
                    error_item->property("text").toString() == model.error() &&
                    error_item->property("textFormat").toInt() == 0; // QML Text.PlainText
                const auto *editor_panel =
                    window->findChild<QObject *>(QStringLiteral("missionEditorPanel"));
                const auto *document_controls =
                    window->findChild<QObject *>(QStringLiteral("missionDocumentControls"));
                const bool editor_bound =
                    editor_panel != nullptr && editor_panel->property("visible").toBool() &&
                    editor_panel->property("editor").value<QObject *>() == &editor &&
                    window->findChild<QObject *>(QStringLiteral("waypointLatitudeInput")) !=
                        nullptr &&
                    window->findChild<QObject *>(QStringLiteral("revertMissionButton")) !=
                        nullptr &&
                    window->findChild<QObject *>(QStringLiteral("importMissionButton")) !=
                        nullptr &&
                    window->findChild<QObject *>(QStringLiteral("exportMissionButton")) !=
                        nullptr &&
                    document_controls != nullptr &&
                    document_controls->property("documents").value<QObject *>() == &documents;
                std::cout << "AeroCommand QML frame rendered. state="
                          << model.telemetryState().toStdString()
                          << " hasTelemetry=" << model.hasTelemetry() << " bindings="
                          << (bound && error_bound && editor_bound ? "PASS" : "FAIL")
                          << " editor=" << (editor_bound ? "PASS" : "FAIL")
                          << " missionWaypoints=" << waypointCount << '\n'
                          << std::flush;
                window->close();
                QCoreApplication::exit(
                    initial.error.empty() && bound && error_bound && editor_bound ? 0 : 1);
            }
            if (verify && saw_waiting && saw_live && !saw_live_frame &&
                model.telemetryState() == QStringLiteral("Live")) {
                saw_live_frame = bound;
                std::cout << "QML Live rendered; sequence=" << model.sequence()
                          << " simulationTime=" << model.simulationTime()
                          << " altitude=" << model.altitude()
                          << " bindings=" << (bound ? "PASS" : "FAIL") << '\n'
                          << std::flush;
                if (!bound) {
                    QCoreApplication::exit(1);
                }
            }
            if (verify && saw_waiting && saw_live_frame &&
                model.telemetryState() == QStringLiteral("Stale")) {
                const auto *map = window->findChild<QObject *>(QStringLiteral("navigationMap"));
                std::cout << "Navigation retained; points=" << navigation.trailPointCount()
                          << " origin=" << navigation.originCoordinate().latitude() << ','
                          << navigation.originCoordinate().longitude()
                          << " backgroundReady=" << map->property("backgroundReady").toBool()
                          << " status="
                          << map->property("backgroundStatus").toString().toStdString() << '\n';
                const auto directory = qEnvironmentVariable("AEROCOMMAND_RENDER_ARTIFACT_DIR");
                if (!directory.isEmpty()) {
                    if (!QDir{}.mkpath(directory) ||
                        !window->grabWindow().save(QDir{directory}.filePath("gcs-stale.png"))) {
                        std::cerr << "Failed to save verification frame\n";
                        QCoreApplication::exit(1);
                        return;
                    }
                }
                std::cout << "QML Waiting -> Live -> Stale rendered; bindings="
                          << (bound ? "PASS" : "FAIL") << '\n'
                          << std::flush;
                window->close();
                QCoreApplication::exit(bound ? 0 : 1);
            }
        },
        Qt::QueuedConnection);
    if (smoke || verify) {
        QTimer::singleShot(10000, &poll, [] {
            std::cerr << "Ground Control verification timeout\n";
            QCoreApplication::exit(1);
        });
    }
    const int result = app.exec();
    poll.stop();
    frameTimer.stop();
    if (recorder)
        recorder->setLive(false);
    engine.reset();
    const bool capturesOk = !recorder || recorder->finish();
    if (service) {
        const auto begin = aerocommand::application::ReceiptClock::now();
        service->stop();
        if (smoke || verify) {
            std::cout << "Receiver shutdown "
                      << std::chrono::duration_cast<std::chrono::milliseconds>(
                             aerocommand::application::ReceiptClock::now() - begin)
                             .count()
                      << " ms\n";
        }
    }
    std::cout << "GUI maxLivePollGapMs=" << maxLivePollGapMs << '\n';
    std::cout << "Ground Control stopped cleanly" << '\n' << std::flush;
    return result == 0 && (!initial.error.empty() || !capturesOk) ? 1 : result;
}
