#include "../unit/test_mission.hpp"
#include <QDir>
#include <QFile>
#include <QSaveFile>
#include <QTemporaryDir>
#include <aerocommand/application/mission_read_model.hpp>
#include <aerocommand/infrastructure/local_mission_file.hpp>
#include <catch2/catch_test_macros.hpp>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif
namespace {
using namespace aerocommand;
using Error = infrastructure::MissionDocumentError;
QByteArray bytes(const QString &path) {
    QFile file{path};
    REQUIRE(file.open(QIODevice::ReadOnly));
    return file.readAll();
}
} // namespace
TEST_CASE("Local mission files create read atomically overwrite and have path independent bytes") {
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const auto first = directory.filePath(QString::fromUtf8("rota \xc4\xb0.acmission.json"));
    const auto second = directory.filePath("second.acmission.json");
    const auto a = application::demonstration_mission_definition();
    const auto b = a.with_name("Replacement");
    REQUIRE(infrastructure::write_local_mission(first, a) == Error::None);
    CHECK(std::get<domain::Mission>(infrastructure::read_local_mission(first)) == a);
    REQUIRE(infrastructure::write_local_mission(first, b) == Error::None);
    REQUIRE(infrastructure::write_local_mission(second, b) == Error::None);
    CHECK(bytes(first) == bytes(second));
    CHECK(std::get<domain::Mission>(infrastructure::read_local_mission(first)) == b);
    CHECK(QDir(directory.path()).entryList(QDir::Files).size() == 2);
}
TEST_CASE("Local mission read reports missing directory oversized empty and malformed input") {
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    CHECK(std::get<Error>(infrastructure::read_local_mission({})) == Error::InvalidPath);
    CHECK(std::get<Error>(infrastructure::read_local_mission(":/mission.json")) ==
          Error::InvalidPath);
    CHECK(std::get<Error>(infrastructure::read_local_mission(directory.filePath("missing"))) ==
          Error::FileNotFound);
    CHECK(std::get<Error>(infrastructure::read_local_mission(directory.path())) ==
          Error::FileNotReadable);
    const auto path = directory.filePath("input.json");
    QFile file{path};
    REQUIRE(file.open(QIODevice::WriteOnly));
    file.close();
    CHECK(std::get<Error>(infrastructure::read_local_mission(path)) == Error::InvalidJson);
    REQUIRE(file.open(QIODevice::WriteOnly));
    REQUIRE(file.write("invalid") == 7);
    file.close();
    CHECK(std::get<Error>(infrastructure::read_local_mission(path)) == Error::InvalidJson);
    REQUIRE(file.open(QIODevice::WriteOnly));
    REQUIRE(file.resize(static_cast<qint64>(infrastructure::maximum_mission_document_bytes) + 1));
    file.close();
    CHECK(std::get<Error>(infrastructure::read_local_mission(path)) == Error::DocumentTooLarge);
}
TEST_CASE("Safe writer failures preserve old bytes and never fall back to direct truncation") {
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const auto path = directory.filePath("previous.json");
    const auto mission = application::demonstration_mission_definition();
    REQUIRE(infrastructure::write_local_mission(path, mission) == Error::None);
    const auto previous = bytes(path);
    CHECK(infrastructure::write_local_mission(path, mission.with_name(std::string{"\xff"})) ==
          Error::InvalidUtf8);
    CHECK(bytes(path) == previous);
    CHECK(infrastructure::write_local_mission(directory.filePath("missing/target.json"), mission) ==
          Error::FileWriteFailed);
    CHECK(infrastructure::write_local_mission(directory.path(), mission) == Error::FileWriteFailed);
    CHECK(infrastructure::write_local_mission({}, mission) == Error::InvalidPath);
    CHECK(infrastructure::write_local_mission(":/mission.json", mission) == Error::InvalidPath);
    CHECK(bytes(path) == previous);
    CHECK(QDir(directory.path()).entryList(QDir::Files).size() == 1);
}
TEST_CASE("Local reader enforces the exact limit on valid padded mission files") {
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const auto path = directory.filePath("boundary.json");
    const auto mission = application::demonstration_mission_definition();
    const auto encoded = std::get<std::string>(infrastructure::encode_mission_document(mission));
    for (const auto size : {infrastructure::maximum_mission_document_bytes - 1,
                            infrastructure::maximum_mission_document_bytes,
                            infrastructure::maximum_mission_document_bytes + 1}) {
        auto padded = encoded;
        padded.resize(size, ' ');
        QFile file{path};
        REQUIRE(file.open(QIODevice::WriteOnly));
        REQUIRE(file.write(padded.data(), static_cast<qint64>(padded.size())) ==
                static_cast<qint64>(size));
        file.close();
        const auto result = infrastructure::read_local_mission(path);
        if (size <= infrastructure::maximum_mission_document_bytes) {
            REQUIRE(std::holds_alternative<domain::Mission>(result));
            CHECK(std::get<domain::Mission>(result) == mission);
        } else {
            REQUIRE(std::holds_alternative<Error>(result));
            CHECK(std::get<Error>(result) == Error::DocumentTooLarge);
        }
    }
}
#ifdef _WIN32
TEST_CASE(
    "Windows sharing denial proves unreadable import and failed safe commit retain the target") {
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    const auto path = directory.filePath("locked.acmission.json");
    const auto mission = application::demonstration_mission_definition();
    REQUIRE(infrastructure::write_local_mission(path, mission) == Error::None);
    const auto previous = bytes(path);
    struct Handle {
        HANDLE value;
        ~Handle() {
            if (value != INVALID_HANDLE_VALUE)
                CloseHandle(value);
        }
    };
    {
        // Denying share-delete permits reads but prevents the final replacement rename.
        Handle lock{CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ,
                                FILE_SHARE_READ, nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL,
                                nullptr)};
        REQUIRE(lock.value != INVALID_HANDLE_VALUE);
        QSaveFile replacement{path};
        replacement.setDirectWriteFallback(false);
        REQUIRE(replacement.open(QIODevice::WriteOnly));
        REQUIRE(replacement.write("replacement") == 11);
        CHECK(replacement.commit() == false);
        CHECK(bytes(path) == previous);
        CHECK(infrastructure::write_local_mission(path, mission.with_name("Replacement")) ==
              Error::FileWriteFailed);
        CHECK(bytes(path) == previous);
    }
    {
        Handle lock{CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()), GENERIC_READ, 0, nullptr,
                                OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr)};
        REQUIRE(lock.value != INVALID_HANDLE_VALUE);
        CHECK(std::get<Error>(infrastructure::read_local_mission(path)) == Error::FileNotReadable);
    }
    CHECK(bytes(path) == previous);
    CHECK(QDir(directory.path()).entryList(QDir::Files).size() == 1);
}
#endif
