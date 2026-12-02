#include "../unit/test_mission.hpp"
#include "mission_document_view_model.hpp"
#include "navigation_view_model.hpp"
#include "telemetry_view_model.hpp"
#include <QEventLoop>
#include <QFile>
#include <QQmlComponent>
#include <QQmlEngine>
#include <QQuickItem>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QTimer>
#include <QtTest/QAbstractItemModelTester>
#include <QtTest/QSignalSpy>
#include <QtTest/QTest>
#include <aerocommand/communication/udp.hpp>
#include <aerocommand/domain/demo_flight.hpp>
#include <algorithm>
#include <catch2/catch_test_macros.hpp>
#include <memory>

namespace {
using namespace aerocommand;
using Error = infrastructure::MissionDocumentError;
struct Files {
    QTemporaryDir directory;
    application::MissionEditor application{application::demonstration_mission_definition()};
    presentation::MissionViewModel mission;
    presentation::MissionEditorViewModel editor{application, mission};
    presentation::MissionDocumentViewModel documents{application, editor};
    QAbstractItemModelTester tester{&mission,
                                    QAbstractItemModelTester::FailureReportingMode::Fatal};
    Files() {
        REQUIRE(directory.isValid());
        editor.setEditingEnabled(true);
    }
    QUrl write(const domain::Mission &value) {
        const auto path = directory.filePath("input.acmission.json");
        REQUIRE(infrastructure::write_local_mission(path, value) == Error::None);
        return QUrl::fromLocalFile(path);
    }
    QUrl raw(const QByteArray &value) {
        const auto path = directory.filePath("bad.acmission.json");
        QFile file{path};
        REQUIRE(file.open(QIODevice::WriteOnly));
        REQUIRE(file.write(value) == value.size());
        file.close();
        return QUrl::fromLocalFile(path);
    }
};
struct DocumentScene : Files {
    presentation::NavigationViewModel navigation;
    presentation::TelemetryViewModel telemetry;
    QStringList warnings;
    QQmlEngine engine;
    std::unique_ptr<QObject> root;
    QQuickWindow *window{};
    DocumentScene() {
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
                                                   {"documents", QVariant::fromValue(&documents)},
                                                   {"navigation", QVariant::fromValue(&navigation)},
                                                   {"telemetry", QVariant::fromValue(&telemetry)},
                                                   {"onlineMapEnabled", false}}));
        REQUIRE(root != nullptr);
        window = qobject_cast<QQuickWindow *>(root.get());
        REQUIRE(window != nullptr);
        window->show();
        render();
    }
    QObject *named(const char *name) {
        auto *value = root->findChild<QObject *>(QString::fromUtf8(name));
        REQUIRE(value != nullptr);
        return value;
    }
    void render() {
        QEventLoop loop;
        bool frame = false;
        QObject::connect(
            window, &QQuickWindow::frameSwapped, &loop,
            [&] {
                frame = true;
                loop.quit();
            },
            Qt::QueuedConnection);
        QTimer::singleShot(2000, &loop, &QEventLoop::quit);
        window->update();
        loop.exec();
        REQUIRE(frame);
        INFO(warnings.join('\n').toStdString());
        CHECK(warnings.isEmpty());
    }
    void reveal(const char *name) {
        auto *item = qobject_cast<QQuickItem *>(named(name));
        REQUIRE(item);
        auto *scroll = named("missionEditorScroll");
        auto *flick =
            qobject_cast<QQuickItem *>(scroll->property("contentItem").value<QObject *>());
        REQUIRE(flick);
        auto *content =
            qobject_cast<QQuickItem *>(flick->property("contentItem").value<QObject *>());
        REQUIRE(content);
        const auto top = item->mapToItem(content, {0, 0});
        flick->setProperty("contentY",
                           std::clamp(top.y(), 0.0,
                                      std::max(0.0, flick->property("contentHeight").toDouble() -
                                                        flick->height())));
        render();
    }
    void click(const char *name) {
        reveal(name);
        auto *item = qobject_cast<QQuickItem *>(named(name));
        QTest::mouseClick(window, Qt::LeftButton, Qt::NoModifier,
                          item->mapToScene({item->width() / 2, item->height() / 2}).toPoint());
        render();
    }
};
} // namespace
TEST_CASE(
    "Document import adopts clean baseline clears selection placement and stale editor errors") {
    Files f;
    const auto imported = f.application.current().with_name("Imported");
    const auto url = f.write(imported);
    REQUIRE(f.editor.selectWaypoint(101));
    f.editor.beginAddWaypoint();
    CHECK(!f.editor.addWaypointAt(91, 32));
    REQUIRE(f.documents.requestImport(url));
    CHECK(f.application.current() == imported);
    CHECK(!f.application.is_dirty());
    CHECK(!f.editor.hasSelection());
    CHECK(!f.editor.addWaypointMode());
    CHECK(f.editor.errorCode() == 0);
    REQUIRE(f.editor.renameMission("Later"));
    REQUIRE(f.editor.revert());
    CHECK(f.application.current() == imported);
}
TEST_CASE(
    "Document dirty confirmation cancel and confirmed import have explicit baseline semantics") {
    Files f;
    const auto imported = f.application.current().with_name("Imported");
    const auto url = f.write(imported);
    REQUIRE(f.editor.renameMission("Dirty"));
    REQUIRE(f.editor.selectWaypoint(101));
    const auto before = f.application.current();
    CHECK(!f.documents.requestImport(url));
    CHECK(f.documents.confirmationPending());
    CHECK(!f.documents.confirmImport(false));
    CHECK(f.application.current() == before);
    CHECK(f.editor.dirty());
    CHECK(f.editor.selectedWaypointId() == 101);
    CHECK(!f.documents.requestImport(url));
    REQUIRE(f.documents.confirmImport(true));
    CHECK(f.application.current() == imported);
    CHECK(!f.editor.dirty());
    CHECK(!f.editor.hasSelection());
}
TEST_CASE("Document failed confirmed imports preserve dirty mission baseline snapshot selection "
          "and add mode") {
    Files f;
    const auto baseline = f.application.current();
    REQUIRE(f.editor.renameMission("Dirty"));
    f.editor.beginAddWaypoint();
    REQUIRE(f.editor.selectWaypoint(101));
    const auto before = f.application.current();
    const auto rows = f.mission.rowCount();
    const auto route = f.mission.routeCoordinates();
    const auto good = std::get<std::string>(infrastructure::encode_mission_document(baseline));
    auto version = good;
    version.replace(version.find("\"schemaVersion\": 1"), 18, "\"schemaVersion\": 2");
    auto duplicate = good;
    duplicate.insert(duplicate.find("\"format\""), "\"schemaVersion\": 1,");
    auto invalid = good;
    invalid.replace(invalid.find("39.001"), 6, "91");
    std::vector<domain::Waypoint> points;
    for (std::uint32_t id = 1; id <= 256; ++id)
        points.emplace_back(test_waypoint_id(id), domain::GeoPosition{39, 32, 40}, 15,
                            domain::WaypointAction::Pass);
    auto capacity = std::get<std::string>(
        infrastructure::encode_mission_document({test_mission_id(), "Capacity", points}));
    const auto start = capacity.find("      {");
    const auto end = capacity.find("      }") + 7;
    auto extra = capacity.substr(start, end - start);
    extra.replace(extra.find("\"id\": 1,"), 8, "\"id\": 257,");
    capacity.insert(capacity.find("\n    ]"), ",\n" + extra);
    for (const auto &text : std::vector<std::string>{
             "{", version, duplicate, invalid,
             QByteArray::fromStdString(good).replace("Aero Demo Route", "").toStdString(), capacity,
             std::string(infrastructure::maximum_mission_document_bytes + 1, ' ')}) {
        const auto url = f.raw(QByteArray::fromStdString(text));
        CHECK(!f.documents.requestImport(url));
        CHECK(f.documents.confirmationPending());
        CHECK(!f.documents.confirmImport(true));
        CHECK(f.documents.errorCode() != 0);
        CHECK(f.application.current() == before);
        CHECK(f.editor.dirty());
        CHECK(f.editor.selectedWaypointId() == 101);
        CHECK(f.editor.addWaypointMode());
        CHECK(f.mission.rowCount() == rows);
        CHECK(f.mission.routeCoordinates() == route);
        CHECK(f.application.snapshot().name() == "Dirty");
    }
    CHECK(!f.documents.requestImport(QUrl::fromLocalFile(f.directory.filePath("missing.json"))));
    CHECK(!f.documents.confirmImport(true));
    CHECK(f.documents.errorCode() == static_cast<int>(Error::FileNotFound));
    CHECK(f.application.current() == before);
    CHECK(f.editor.selectedWaypointId() == 101);
    CHECK(f.editor.addWaypointMode());
    CHECK(f.mission.routeCoordinates() == route);
    REQUIRE(f.editor.revert());
    CHECK(f.application.current() == baseline);
}
TEST_CASE("Document export writes CURRENT dirty mission without changing selection placement or "
          "baseline") {
    Files f;
    const auto baseline = f.application.current();
    REQUIRE(f.editor.renameMission("Dirty export"));
    REQUIRE(f.editor.selectWaypoint(101));
    const auto current = f.application.current();
    const auto path = f.directory.filePath("export.acmission.json");
    REQUIRE(f.documents.exportMission(QUrl::fromLocalFile(path)));
    CHECK(f.editor.dirty());
    CHECK(f.editor.selectedWaypointId() == 101);
    CHECK(std::get<domain::Mission>(infrastructure::read_local_mission(path)) == current);
    CHECK(!f.documents.requestImport(QUrl::fromLocalFile(path)));
    REQUIRE(f.documents.confirmImport(true));
    CHECK(!f.editor.dirty());
    REQUIRE(f.editor.renameMission("Later"));
    REQUIRE(f.editor.revert());
    CHECK(f.application.current() == current);
    CHECK(f.application.current() != baseline);
}
TEST_CASE(
    "Document URL trust boundary rejects remote relative host query fragment and empty URLs") {
    Files f;
    const auto before = f.application.current();
    for (const auto &url :
         {QUrl{}, QUrl{"http://example.com/mission.json"}, QUrl{"https://example.com/mission.json"},
          QUrl{"ftp://example.com/mission.json"}, QUrl{"qrc:/mission.json"},
          QUrl{"data:application/json,{}"}, QUrl{"custom:/mission.json"},
          QUrl{"file::/qt/qml/AeroCommand/Main.qml"}, QUrl{"mission.json"},
          QUrl{"file://server/share/mission.json"}, QUrl{"file:///tmp/mission.json?x=1"},
          QUrl{"file:///tmp/mission.json#x"}}) {
        CHECK(!f.documents.requestImport(url));
        CHECK(f.documents.errorCode() == static_cast<int>(Error::InvalidPath));
        CHECK(!f.documents.exportMission(url));
        CHECK(f.application.current() == before);
    }
}
TEST_CASE(
    "Document pending confirmation prevents duplicate operations and cancellation is harmless") {
    Files f;
    QSignalSpy imports{&f.documents,
                       &presentation::MissionDocumentViewModel::importDialogRequested};
    QSignalSpy exports{&f.documents,
                       &presentation::MissionDocumentViewModel::exportDialogRequested};
    f.documents.chooseImport();
    f.documents.chooseExport();
    CHECK(imports.count() == 1);
    CHECK(exports.count() == 1);
    REQUIRE(f.editor.renameMission("Dirty"));
    const auto url = f.write(f.application.current().with_name("Imported"));
    CHECK(!f.documents.requestImport(url));
    f.documents.chooseImport();
    f.documents.chooseExport();
    CHECK(imports.count() == 1);
    CHECK(exports.count() == 1);
    CHECK(!f.documents.requestImport(url));
    CHECK(!f.documents.exportMission(url));
    CHECK(!f.documents.confirmImport(false));
    CHECK(!f.documents.confirmationPending());
    CHECK(f.editor.dirty());
    CHECK(!f.documents.requestImport(url));
    bool attempted = false;
    QObject::connect(&f.documents, &presentation::MissionDocumentViewModel::stateChanged,
                     &f.documents, [&] {
                         if (!f.documents.confirmationPending() && !attempted) {
                             attempted = true;
                             CHECK(f.documents.busy());
                             CHECK(!f.documents.requestImport(url));
                             CHECK(!f.documents.exportMission(url));
                             f.documents.chooseImport();
                             f.documents.chooseExport();
                         }
                     });
    REQUIRE(f.documents.confirmImport(true));
    CHECK(attempted);
    CHECK(!f.documents.busy());
    CHECK(!f.editor.dirty());
    CHECK(imports.count() == 1);
    CHECK(exports.count() == 1);
}
TEST_CASE("Document UI controls FileDialogs cancellation and confirmation are packaged") {
    DocumentScene f;
    const auto before = f.application.current();
    f.click("importMissionButton");
    CHECK(f.named("missionImportDialog")->property("visible").toBool());
    REQUIRE(QMetaObject::invokeMethod(f.named("missionImportDialog"), "reject"));
    f.render();
    CHECK(f.application.current() == before);
    CHECK(f.documents.status().isEmpty());
    f.click("exportMissionButton");
    CHECK(f.named("missionExportDialog")->property("visible").toBool());
    REQUIRE(QMetaObject::invokeMethod(f.named("missionExportDialog"), "reject"));
    f.render();
    CHECK(f.application.current() == before);
    REQUIRE(f.editor.renameMission("Dirty"));
    const auto url = f.write(before.with_name("Import B"));
    CHECK(!f.documents.requestImport(url));
    f.render();
    CHECK(f.named("missionImportConfirmation")->property("visible").toBool());
    REQUIRE(QMetaObject::invokeMethod(f.named("missionImportConfirmation"), "reject"));
    f.render();
    CHECK(f.editor.dirty());
    CHECK(!f.documents.confirmationPending());
    CHECK(!f.documents.requestImport(url));
    f.render();
    REQUIRE(QMetaObject::invokeMethod(f.named("missionImportConfirmation"), "accept"));
    f.render();
    CHECK(f.mission.missionName() == "Import B");
    CHECK(!f.editor.dirty());
}
TEST_CASE("Document editor teardown cancels pending confirmation and can reopen safely") {
    DocumentScene f;
    REQUIRE(f.editor.renameMission("Dirty teardown"));
    REQUIRE(f.editor.selectWaypoint(101));
    f.editor.beginAddWaypoint();
    const auto before = f.application.current();
    const auto url = f.write(before.with_name("Replacement"));
    CHECK(!f.documents.requestImport(url));
    f.render();
    CHECK(f.documents.confirmationPending());
    f.editor.setEditingEnabled(false);
    f.render();
    CHECK(!f.documents.confirmationPending());
    CHECK(f.application.current() == before);
    CHECK(f.editor.dirty());
    f.editor.setEditingEnabled(true);
    f.render();
    CHECK(!f.documents.requestImport(url));
    f.render();
    REQUIRE(QMetaObject::invokeMethod(f.named("missionImportConfirmation"), "reject"));
    f.render();
    CHECK(!f.documents.confirmationPending());
    CHECK(f.application.current() == before);
}
TEST_CASE("Document failed export preserves dirty selection placement route and baseline") {
    Files f;
    const auto baseline = f.application.current();
    REQUIRE(f.editor.renameMission("Dirty failed export"));
    f.editor.beginAddWaypoint();
    REQUIRE(f.editor.selectWaypoint(101));
    const auto before = f.application.current();
    const auto route = f.mission.routeCoordinates();
    CHECK(!f.documents.exportMission(
        QUrl::fromLocalFile(f.directory.filePath("missing/target.acmission.json"))));
    CHECK(f.documents.errorCode() == static_cast<int>(Error::FileWriteFailed));
    CHECK(f.application.current() == before);
    CHECK(f.editor.dirty());
    CHECK(f.editor.selectedWaypointId() == 101);
    CHECK(f.editor.addWaypointMode());
    CHECK(f.mission.routeCoordinates() == route);
    REQUIRE(f.editor.revert());
    CHECK(f.application.current() == baseline);
}
TEST_CASE("Document empty and full width imported missions survive the presentation model") {
    Files f;
    std::vector<domain::Waypoint> points{
        {test_waypoint_id(UINT32_MAX), {0, 180, 0}, 0, domain::WaypointAction::Hold}};
    for (const auto &value :
         {domain::Mission{test_mission_id(UINT32_MAX), "Empty maximum ID", {}},
          domain::Mission{test_mission_id(UINT32_MAX), "Maximum IDs", points}}) {
        REQUIRE(f.documents.requestImport(f.write(value)));
        CHECK(f.application.current() == value);
        CHECK(f.application.current().id().value() == UINT32_MAX);
        CHECK(f.mission.rowCount() == static_cast<int>(value.waypoints().size()));
        CHECK(f.mission.missionId() == UINT32_MAX);
        if (points.size() == value.waypoints().size()) {
            CHECK(f.mission.data(f.mission.index(0), presentation::MissionViewModel::WaypointIdRole)
                      .toULongLong() == UINT32_MAX);
        } else {
            CHECK(f.mission.totalDistanceMeters() == 0);
        }
        CHECK(!f.editor.dirty());
    }
}
TEST_CASE("Document controls status and confirmation fit every supported resolution") {
    DocumentScene f;
    const auto imported = f.write(f.application.current().with_name("Layout import"));
    for (const auto &size :
         {QSize{1280, 720}, QSize{1296, 736}, QSize{1600, 900}, QSize{1920, 1080}}) {
        f.window->resize(size);
        f.render();
        for (const char *name : {"importMissionButton", "exportMissionButton"}) {
            f.reveal(name);
            auto *item = qobject_cast<QQuickItem *>(f.named(name));
            REQUIRE(item);
            const auto center = item->mapToScene({item->width() / 2, item->height() / 2});
            CHECK(center.x() >= 0);
            CHECK(center.y() >= 0);
            CHECK(center.x() < size.width());
            CHECK(center.y() < size.height());
        }
        CHECK(!f.documents.requestImport(QUrl{"https://example.com"}));
        f.reveal("missionDocumentStatus");
        auto *status = qobject_cast<QQuickItem *>(f.named("missionDocumentStatus"));
        REQUIRE(status);
        CHECK(status->isVisible());
        CHECK(status->height() > 0);
        REQUIRE(f.editor.renameMission("Dirty layout"));
        CHECK(!f.documents.requestImport(imported));
        f.render();
        auto *confirmation = f.named("missionImportConfirmation");
        CHECK(confirmation->property("x").toDouble() >= 0);
        CHECK(confirmation->property("y").toDouble() >= 0);
        CHECK(confirmation->property("x").toDouble() + confirmation->property("width").toDouble() <=
              size.width());
        CHECK(confirmation->property("y").toDouble() +
                  confirmation->property("height").toDouble() <=
              size.height());
        REQUIRE(QMetaObject::invokeMethod(confirmation, "reject"));
        f.render();
    }
}
TEST_CASE(
    "Document FileDialog accepted signals route selected local URLs through import and export") {
    DocumentScene f;
    const auto imported = f.application.current().with_name("Picker import");
    const auto url = f.write(imported);
    f.click("importMissionButton");
    REQUIRE(f.named("missionImportDialog")->setProperty("selectedFile", url));
    // accept() re-reads the platform helper's selection, not a programmatically set URL.
    // Exercise the QML accepted handler explicitly; ordinary native chooser input is verified
    // separately.
    REQUIRE(QMetaObject::invokeMethod(f.named("missionImportDialog"), "accepted"));
    REQUIRE(QMetaObject::invokeMethod(f.named("missionImportDialog"), "reject"));
    f.render();
    CHECK(f.application.current() == imported);
    REQUIRE(f.editor.renameMission("Dirty picker export"));
    const auto output = f.directory.filePath("picker.acmission.json");
    f.click("exportMissionButton");
    REQUIRE(
        f.named("missionExportDialog")->setProperty("selectedFile", QUrl::fromLocalFile(output)));
    REQUIRE(QMetaObject::invokeMethod(f.named("missionExportDialog"), "accepted"));
    REQUIRE(QMetaObject::invokeMethod(f.named("missionExportDialog"), "reject"));
    f.render();
    CHECK(std::get<domain::Mission>(infrastructure::read_local_mission(output)) ==
          f.application.current());
    CHECK(f.editor.dirty());
}
TEST_CASE(
    "Document operations remain independent of Waiting Live Stale Stopped navigation and camera") {
    DocumentScene f;
    const auto b = f.application.current().with_name("Imported local");
    const auto url = f.write(b);
    for (const auto state :
         {application::TelemetryFreshness::Waiting, application::TelemetryFreshness::Live,
          application::TelemetryFreshness::Stale, application::TelemetryFreshness::Stopped}) {
        application::TelemetrySnapshot snapshot;
        snapshot.freshness = state;
        f.telemetry.refresh(snapshot);
        f.navigation.observe({true, 7, static_cast<quint32>(state) + 1, 39, 32, 15});
        const auto origin = f.navigation.originCoordinate();
        const auto trail = f.navigation.trailCoordinates();
        const auto position = f.navigation.currentCoordinate();
        auto *overlay = f.named("navigationOverlay");
        auto *map = f.named("navigationMap");
        const auto center = overlay->property("center");
        const auto zoom = overlay->property("zoomLevel");
        const auto follow = map->property("following");
        const auto provider = map->property("onlineEnabled");
        const auto freshness = f.telemetry.telemetryState();
        REQUIRE(f.documents.requestImport(url));
        REQUIRE(
            f.documents.exportMission(QUrl::fromLocalFile(f.directory.filePath("export.json"))));
        f.render();
        CHECK(f.navigation.originCoordinate() == origin);
        CHECK(f.navigation.trailCoordinates() == trail);
        CHECK(f.navigation.currentCoordinate() == position);
        CHECK(overlay->property("center") == center);
        CHECK(overlay->property("zoomLevel") == zoom);
        CHECK(map->property("following") == follow);
        CHECK(map->property("onlineEnabled") == provider);
        CHECK(f.telemetry.telemetryState() == freshness);
    }
}
TEST_CASE("Document local import export while real UDP flows preserve ORIGIN trail and mission "
          "independence") {
    auto receiver = std::make_unique<communication::UdpReceiver>("127.0.0.1", 0);
    const auto port = receiver->local_port();
    application::LiveTelemetryService service{std::move(receiver)};
    communication::UdpSender sender{"127.0.0.1", port};
    DocumentScene f;
    const auto url = f.write(f.application.current().with_name("UDP document"));
    telemetry::TelemetryPacketV1 packet;
    packet.metadata = {1, 100000};
    packet.latitude_e7 = 390000000;
    packet.longitude_e7 = 320000000;
    packet.altitude_mm = 40000;
    sender.send(telemetry::encode(packet));
    QEventLoop loop;
    QTimer poll;
    QObject::connect(&poll, &QTimer::timeout, &loop, [&] {
        if (service.snapshot().packet)
            loop.quit();
    });
    poll.start(10);
    QTimer::singleShot(2000, &loop, &QEventLoop::quit);
    loop.exec();
    const auto snapshot = service.snapshot();
    REQUIRE(snapshot.packet);
    f.telemetry.refresh(snapshot);
    f.navigation.observe({true, 1, 1, 39, 32, 90});
    const auto origin = f.navigation.originCoordinate();
    const auto trail = f.navigation.trailCoordinates();
    REQUIRE(f.documents.requestImport(url));
    REQUIRE(f.documents.exportMission(QUrl::fromLocalFile(f.directory.filePath("udp.json"))));
    CHECK(f.telemetry.telemetryState() == "Live");
    CHECK(f.navigation.originCoordinate() == origin);
    CHECK(f.navigation.trailCoordinates() == trail);
    CHECK(f.mission.missionName() == "UDP document");
    service.stop();
    f.render();
}
