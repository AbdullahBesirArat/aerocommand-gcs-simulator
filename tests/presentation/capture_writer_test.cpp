#include "capture_writer.hpp"
#include <QFile>
#include <QTemporaryDir>
#include <catch2/catch_test_macros.hpp>
using namespace aerocommand::presentation;
TEST_CASE("Capture writer drains encoders and writes one manifest row per saved frame") {
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    QImage image(32, 24, QImage::Format_RGB32);
    image.fill(Qt::red);
    {
        CaptureWriter writer(QDir{directory.path()}, 20);
        for (int i = 0; i < 20; ++i)
            writer.submit({image,
                           false,
                           {},
                           FrameStamp{static_cast<double>(i), static_cast<quint64>(i), i * 10,
                                      "Live", "orbit", "expanded"}});
        writer.finish();
        CHECK(writer.stats().frames == 20);
        CHECK(writer.stats().drops == 0);
        CHECK_FALSE(writer.stats().failed);
        writer.finish();
    }
    QFile csv{directory.filePath("frames.csv")};
    REQUIRE(csv.open(QIODevice::ReadOnly));
    const auto rows = csv.readAll().trimmed().split('\n');
    REQUIRE(rows.size() == 21);
    for (int i = 1; i < rows.size(); ++i) {
        const auto fields = rows[i].split(',');
        REQUIRE(fields.size() == 8);
        CHECK(QFile::exists(directory.filePath(QString::fromUtf8(fields[1]))));
        CHECK(fields[5] == "Live");
        CHECK(fields[6] == "orbit");
    }
}
TEST_CASE("Capture writer applies bounded backpressure and preserves snapshots") {
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    QImage image(16, 16, QImage::Format_RGB32);
    image.fill(Qt::blue);
    CaptureWriter writer(QDir{directory.path()}, 0);
    writer.submit({image, false, {"snapshot.png"}, FrameStamp{}});
    writer.submit({image, false, {}, FrameStamp{}});
    writer.finish();
    CHECK(writer.stats().frames == 0);
    CHECK(writer.stats().drops == 2);
    CHECK(writer.stats().snapshots == 1);
    CHECK(QFile::exists(directory.filePath("snapshot.png")));
}
TEST_CASE("Capture writer destruction joins and drains without explicit finish") {
    QTemporaryDir directory;
    REQUIRE(directory.isValid());
    QImage image(16, 16, QImage::Format_RGB32);
    image.fill(Qt::green);
    {
        CaptureWriter writer(QDir{directory.path()});
        writer.submit({image, false, {}, FrameStamp{}});
    }
    QFile csv{directory.filePath("frames.csv")};
    REQUIRE(csv.open(QIODevice::ReadOnly));
    CHECK(csv.readAll().trimmed().split('\n').size() == 2);
    CHECK(QFile::exists(directory.filePath("frame-00000.jpg")));
}
