#include "mesh.hpp"
#include "polyline_geometry.hpp"
#include "procedural_uav_geometry.hpp"
#include "terrain_geometry.hpp"
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <cstring>

using namespace aerocommand::presentation;

TEST_CASE("UAV parts are bounded deterministic triangle meshes with a negative-Z nose") {
    ProceduralUavGeometry geometry;
    ProceduralUavGeometry copy;
    for (int i = ProceduralUavGeometry::Fuselage; i <= ProceduralUavGeometry::NavLightTail; ++i) {
        CAPTURE(i);
        const auto part = static_cast<ProceduralUavGeometry::Part>(i);
        geometry.setPart(part);
        copy.setPart(part);
        CHECK(!geometry.vertexData().isEmpty());
        CHECK(!geometry.indexData().isEmpty());
        CHECK(geometry.indexData().size() % (3 * sizeof(quint32)) == 0);
        CHECK(geometry.vertexData() == copy.vertexData());
        CHECK(geometry.indexData() == copy.indexData());
        CHECK(geometry.boundsMin().x() >= -2.5F);
        CHECK(geometry.boundsMax().x() <= 2.5F);
        CHECK(geometry.boundsMin().z() >= -2);
        CHECK(geometry.boundsMax().z() <= 2);
        const auto data = geometry.vertexData();
        bool unitNormals = true;
        for (qsizetype offset = 0; offset < data.size(); offset += sizeof(Vertex)) {
            Vertex v;
            std::memcpy(&v, data.constData() + offset, sizeof(Vertex));
            unitNormals &= std::abs(v.normal.length() - 1.F) < .001F;
        }
        CHECK(unitNormals);
        if (part == ProceduralUavGeometry::Fuselage) {
            CHECK(geometry.boundsMin().z() < -1);
            CHECK(geometry.boundsMax().z() > 0);
            Vertex v;
            std::memcpy(&v, data.constData() + 100 * sizeof(Vertex), sizeof(Vertex));
            CHECK(v.normal.length() == Catch::Approx(1));
        }
        if (part == ProceduralUavGeometry::Wing) {
            CHECK(geometry.boundsMin().x() == -2);
            CHECK(geometry.boundsMax().x() == 2);
        }
        if (part == ProceduralUavGeometry::WingControls) {
            CHECK(geometry.boundsMin().x() > -2);
            CHECK(geometry.boundsMax().x() < 2);
            CHECK(geometry.boundsMin().z() > .15F);
        }
        if (part == ProceduralUavGeometry::Propeller ||
            part == ProceduralUavGeometry::PropellerBlur) {
            CHECK(geometry.boundsMax().x() == Catch::Approx(.55F));
            CHECK(geometry.boundsMin().x() == Catch::Approx(-.55F));
        }
    }
}

TEST_CASE("Terrain has a seeded grid and a flattened airfield") {
    SyntheticTerrainGeometry a;
    SyntheticTerrainGeometry b;
    CHECK(a.vertexData().size() == 160 * 160 * sizeof(Vertex));
    CHECK(a.vertexData() == b.vertexData());
    CHECK(a.indexData() == b.indexData());
    CHECK(a.heightAt(0, 0) == 0);
    CHECK(a.heightAt(200, 200) == 0);
    CHECK(a.boundsMax().y() > 50);
    b.setSeed(a.seed() + 1);
    CHECK(a.vertexData() != b.vertexData());
    b.setResolution(29);
    CHECK(b.vertexData().size() == 29 * 29 * sizeof(Vertex));
}

TEST_CASE("Scene polyline bounds input and safely clears previous geometry") {
    ScenePolylineGeometry line;
    CHECK(line.vertexData().isEmpty());
    QList<QVector3D> points;
    for (qsizetype i = 0; i < line.pointLimit + 10; ++i)
        points.append({0, 1, static_cast<float>(i)});
    line.setPoints(points);
    CHECK(line.points().size() == line.pointLimit);
    CHECK(line.vertexData().size() == (line.pointLimit - 1) * 24 * sizeof(Vertex));
    line.setPoints({});
    CHECK(line.vertexData().isEmpty());
    CHECK(line.boundsMax() == QVector3D{});
}

TEST_CASE("Synthetic ground texture is deterministic, seeded, and RGBA8") {
    const SyntheticGroundTexture texture;
    const auto image = texture.textureData();
    CHECK(texture.size() == QSize(2048, 2048));
    CHECK(texture.format() == QQuick3DTextureData::RGBA8);
    CHECK(image.size() == 2048 * 2048 * 4);
    CHECK(image == SyntheticGroundTexture::generate(syntheticGroundSeed));
    CHECK(image != SyntheticGroundTexture::generate(syntheticGroundSeed + 1));
}

TEST_CASE("Procedural surface detail and farm geometry are reproducible") {
    const SyntheticSurfaceDetail detail;
    const SyntheticSurfaceDetail copy;
    CHECK(detail.format() == QQuick3DTextureData::RGBA8);
    CHECK(detail.size() == QSize(128, 128));
    CHECK(detail.textureData().size() == 128 * 128 * 4);
    CHECK(detail.textureData() == copy.textureData());

    const SyntheticFarmGeometry barn;
    const SyntheticFarmGeometry duplicate;
    CHECK(!barn.vertexData().isEmpty());
    CHECK(barn.vertexData() == duplicate.vertexData());
    CHECK(barn.boundsMin() == QVector3D(-50, 0, -50));
    CHECK(barn.boundsMax() == QVector3D(50, 100, 50));
}

TEST_CASE("Synthetic forest has a deterministic bounded instance table outside the airfield") {
    SyntheticForestInstancing forest;
    int count = 0;
    const auto table = forest.instanceBuffer(&count);
    REQUIRE(count >= 4000);
    REQUIRE(count <= 8000);
    REQUIRE(table.size() ==
            count * static_cast<qsizetype>(sizeof(QQuick3DInstancing::InstanceTableEntry)));
    SyntheticTerrainGeometry terrain;
    CHECK(table == SyntheticForestInstancing::generate(syntheticGroundSeed, terrain));
    CHECK(table != SyntheticForestInstancing::generate(syntheticGroundSeed + 1, terrain));
    bool entersAirfield = false;
    for (int index = 0; index < count; ++index) {
        QQuick3DInstancing::InstanceTableEntry entry;
        std::memcpy(&entry, table.constData() + index * sizeof(entry), sizeof(entry));
        const auto position = entry.getPosition();
        entersAirfield |= std::abs(position.x()) < 205 && std::abs(position.z()) < 54;
        const float height = 100 * entry.getScale().y();
        CHECK(height >= 5.F);
        CHECK(height <= 15.F);
        CHECK(std::abs(position.x()) <= syntheticTerrainSize / 2);
        CHECK(std::abs(position.z()) <= syntheticTerrainSize / 2);
    }
    CHECK_FALSE(entersAirfield);
}

TEST_CASE("Broadleaf instances use a separate seeded distribution and clear the runway") {
    SyntheticForestInstancing forest;
    forest.setBroadleaf(true);
    const SyntheticTerrainGeometry terrain;
    int count = 0;
    const auto table = forest.instanceBuffer(&count);
    REQUIRE(count == SyntheticForestInstancing::broadleafCount);
    REQUIRE(table.size() ==
            count * static_cast<qsizetype>(sizeof(QQuick3DInstancing::InstanceTableEntry)));
    CHECK(table == SyntheticForestInstancing::generate(syntheticGroundSeed, terrain, true));
    CHECK(table != SyntheticForestInstancing::generate(syntheticGroundSeed + 1, terrain, true));
    bool valid = true;
    for (int index = 0; index < count; ++index) {
        QQuick3DInstancing::InstanceTableEntry entry;
        std::memcpy(&entry, table.constData() + index * sizeof(entry), sizeof(entry));
        const auto point = entry.getPosition();
        const float h = 100 * entry.getScale().y();
        valid &= std::abs(point.x()) <= syntheticTerrainSize / 2 &&
                 std::abs(point.z()) <= syntheticTerrainSize / 2 &&
                 (std::abs(point.x()) >= 205 || std::abs(point.z()) >= 54) && h >= 5 && h <= 15;
    }
    CHECK(valid);
}

TEST_CASE("Trail exclusion clips both ends of a segment through the aircraft") {
    ScenePolylineGeometry line;
    line.setWidth(.085F);
    line.setExclusionCenter({0, 5, 0});
    line.setExclusionRadius(25);
    line.setPoints({{-35, 5, 0}, {35, 5, 0}});
    const auto data = line.vertexData();
    REQUIRE(data.size() == 48 * sizeof(Vertex));
    float nearest = 100;
    for (qsizetype offset = 0; offset < data.size(); offset += sizeof(Vertex)) {
        Vertex vertex;
        std::memcpy(&vertex, data.constData() + offset, sizeof(Vertex));
        nearest = qMin(nearest, (vertex.position - line.exclusionCenter()).length());
    }
    CHECK(nearest == Catch::Approx(25.085F).margin(.001));
}
