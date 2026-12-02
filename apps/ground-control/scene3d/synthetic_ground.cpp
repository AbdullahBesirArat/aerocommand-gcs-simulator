#include "synthetic_ground.hpp"
#include "mesh.hpp"
#include "terrain_geometry.hpp"
#include <array>
#include <cmath>
#include <numbers>
#include <random>

namespace aerocommand::presentation {
namespace {
constexpr float halfExtent = syntheticTerrainSize / 2;

quint32 hash(int x, int z, quint32 seed) {
    quint32 bits =
        static_cast<quint32>(x) * 0x9e3779b9U ^ static_cast<quint32>(z) * 0x85ebca6bU ^ seed;
    bits = (bits ^ (bits >> 16)) * 0x7feb352dU;
    bits = (bits ^ (bits >> 15)) * 0x846ca68bU;
    return bits ^ (bits >> 16);
}

float fraction(quint32 bits) {
    return static_cast<float>(bits >> 8) / 16777216.0F;
}

bool airfield(float x, float z) {
    return std::abs(x) < 205 && std::abs(z) < 54;
}

struct GroundPoint {
    float x;
    float z;
};

struct GroundExtent {
    float x;
    float z;
};

constexpr std::array<GroundPoint, 6> farmyards{{
    {-408, -143},
    {288, -76},
    {384, -315},
    {343, 408},
    {695, 521},
    {1160, 414},
}};

float lakeDistance(float x, float z) {
    const auto basin = [](GroundPoint offset, GroundExtent radius) {
        const float u = offset.x / radius.x;
        const float v = offset.z / radius.z;
        return std::hypot(u, v) - 1 - .063F * std::sin(5 * u + 3 * v);
    };
    return qMin(basin({x - 970, z - 315}, {95, 58}),
                qMin(basin({x - 785, z + 570}, {134, 97}), basin({x + 610, z + 465}, {88, 51})));
}

bool landingMeadow(GroundPoint point) {
    const auto [x, z] = point;
    // Leave a grassy opening on the southeast approach.
    const float u = (x - 1285) / 128;
    const float v = (z - 383) / 128;
    return u * u + v * v < 1;
}

bool forestPatch(GroundPoint point, quint32 seed, bool mapView = false) {
    const auto [x, z] = point;
    constexpr float cell = 290;
    const float u = x + 38 * std::sin(z / 110);
    const float v = z + 33 * std::sin(x / 87);
    const int col = static_cast<int>(std::floor(u / cell));
    const int row = static_cast<int>(std::floor(v / cell));
    const auto bits = hash(col, row, seed);
    const float dx = u / cell - static_cast<float>(col) - .42F - .13F * fraction(bits << 8);
    const float dz = v / cell - static_cast<float>(row) - .42F - .13F * fraction(bits << 16);
    if (mapView)
        return (bits % 5 != 0) &&
               std::abs(dx + .25F * dz) + .65F * std::abs(dz) <
                   .20F + .15F * fraction(bits) + .035F * std::sin(x / 39 + z / 53);
    return dx * dx + dz * dz < .05F + .088F * fraction(bits) + .009F * std::sin(x / 14 + z / 27);
}

using Color = std::array<int, 3>;
constexpr Color forestColor{65, 81, 48};
constexpr std::array<Color, 10> fields{{
    {112, 122, 68},
    {139, 141, 81},
    {119, 111, 71},
    {154, 137, 88},
    {91, 109, 59},
    {134, 124, 87},
    {103, 120, 77},
    {126, 136, 73},
    {92, 101, 58},
    {143, 118, 81},
}};

Color landColor(float x, float z, quint32 seed, int &shade, bool mapView) {
    if (airfield(x, z) || landingMeadow({x, z})) {
        shade += static_cast<int>(2.7F * std::cos(z / 2.4F));
        return {103, 116, 71};
    }
    const float distance = x * x + z * z;
    const float foothills = (1540 + 115 * std::sin(x / 205) * std::cos(z / 172));
    if (!mapView && distance > foothills * foothills) {
        const auto rock =
            .5F + .5F * std::sin(x / 94 + 2 * std::sin(z / 148)) * std::cos(z / 68 - x / 210);
        shade += static_cast<int>(30 * rock);
        return {79, 89, 70};
    }
    const float paved = qMin(std::abs(z + 121 - .09F * x - 22 * std::sin(x / 320)),
                             std::abs(x - 340 + 38 * std::sin(z / 290)));
    const float dirt = std::abs(z - 610 + .18F * x + 28 * std::sin(x / 210));
    if (paved < 5.4F)
        return paved < 3.5F ? Color{86, 88, 83} : Color{118, 115, 91};
    if (dirt < 4.5F)
        return {146, 128, 94};
    for (const auto &[px, pz] : farmyards) {
        if (std::abs(x - px) < 23 && std::abs(z - pz) < 13)
            return {136, 127, 99};
    }
    if (forestPatch({x, z}, seed, mapView))
        return forestColor;

    // Bands of fields with different parcel widths and row directions.
    constexpr float fieldDepth = 83;
    const float v = z + .13F * x + 9 * std::sin(x / 180);
    const int row = static_cast<int>(std::floor(v / fieldDepth));
    const auto rowBits = hash(row, 0, seed);
    const float fieldWidth = 78 + 108 * fraction(rowBits);
    const float u = x - .11F * z + 130 * fraction(rowBits << 8);
    const int col = static_cast<int>(std::floor(u / fieldWidth));
    const auto bits = hash(col, row, seed);
    const float edge =
        qMin(u - static_cast<float>(col) * fieldWidth, v - static_cast<float>(row) * fieldDepth);
    if (edge < 3 + 2 * std::sin(u / 37 + v / 19))
        return {77, 94, 53};
    const float direction = std::numbers::pi_v<float> * fraction(bits);
    const float rowAxis = std::cos(direction) * u + std::sin(direction) * v;
    shade += static_cast<int>(5 * std::sin(rowAxis * .61F) + 3 * std::sin((u + v) / 17));
    return fields[(bits >> 3) % fields.size()];
}

Color groundColor(float x, float z, quint32 seed, int &shade, bool mapView = false) {
    const float shore = lakeDistance(x, z);
    constexpr Color water{42, 73, 82};
    constexpr Color bank{129, 122, 86};
    if (shore < -.12F)
        return water;
    const auto mix = [](Color from, Color to, float t) {
        Color result{};
        for (std::size_t i = 0; i < result.size(); ++i)
            result[i] = static_cast<int>(
                std::lerp(static_cast<float>(from[i]), static_cast<float>(to[i]), t));
        return result;
    };
    if (shore < .01F)
        return mix(water, bank, (shore + .12F) / .13F);
    const auto land = landColor(x, z, seed, shade, mapView);
    return shore < .10F ? mix(bank, land, (shore - .01F) / .09F) : land;
}
} // namespace

SyntheticGroundTexture::SyntheticGroundTexture(QQuick3DObject *parent)
    : QQuick3DTextureData(parent) {
    setSize({imageSize, imageSize});
    setFormat(RGBA8);
    setTextureData(pixels());
}

const QByteArray &SyntheticGroundTexture::pixels() {
    static const auto data = generate(syntheticGroundSeed);
    return data;
}

QByteArray SyntheticGroundTexture::generate(quint32 seed, bool mapView) {
    QByteArray data(static_cast<qsizetype>(imageSize) * imageSize * 4, Qt::Uninitialized);
    auto *pixel = reinterpret_cast<unsigned char *>(data.data());
    constexpr float step = syntheticTerrainSize / imageSize;
    for (int row = 0; row < imageSize; ++row) {
        const float z = (static_cast<float>(row) + .5F) * step - halfExtent;
        for (int col = 0; col < imageSize; ++col) {
            const float x = (static_cast<float>(col) + .5F) * step - halfExtent;
            int shade = static_cast<int>(hash(col, row, seed) % 11) - 5;
            shade += static_cast<int>(6 * std::sin(x / 248 + 1.2F * std::sin(z / 317)) +
                                      4 * std::cos(z / 163 - x / 410));
            const auto color = groundColor(x, z, seed, shade, mapView);
            const int neutral = (color[0] + color[1] + color[2]) / 3;
            for (const int channel : color)
                *pixel++ = static_cast<unsigned char>(
                    (mapView ? (channel * 3 + neutral * 2) / 5 : channel) + shade);
            *pixel++ = 255;
        }
    }
    return data;
}

SyntheticSurfaceDetail::SyntheticSurfaceDetail(QQuick3DObject *parent)
    : QQuick3DTextureData(parent) {
    constexpr int side = 128;
    static const auto pixels = [] {
        QByteArray data(qsizetype{side} * side * 4, Qt::Uninitialized);
        auto *pixel = reinterpret_cast<unsigned char *>(data.data());
        const auto height = [](int x, int z) {
            return static_cast<int>(hash(x & (side - 1), z & (side - 1), syntheticGroundSeed) % 45);
        };
        for (int z = 0; z < side; ++z) {
            for (int x = 0; x < side; ++x) {
                const QVector3D normal{static_cast<float>(height(x - 1, z) - height(x + 1, z)),
                                       static_cast<float>(height(x, z - 1) - height(x, z + 1)), 92};
                const auto unit = normal.normalized();
                for (const float channel : {unit.x(), unit.y(), unit.z()})
                    *pixel++ = static_cast<unsigned char>(127.5F * (1 + channel));
                *pixel++ = 255;
            }
        }
        return data;
    }();
    setSize({side, side});
    setFormat(RGBA8);
    setTextureData(pixels);
}

SyntheticRunwayMarkings::SyntheticRunwayMarkings(QQuick3DObject *parent)
    : QQuick3DGeometry(parent) {
    Mesh mesh;
    const auto stripe = [&](GroundPoint center, GroundExtent size) {
        const auto [x, z] = center;
        const auto [length, width] = size;
        constexpr float y = .048F;
        const auto x0 = x - length / 2;
        const auto x1 = x + length / 2;
        const auto z0 = z - width / 2;
        const auto z1 = z + width / 2;
        mesh.quad({x0, y, z0}, {x0, y, z1}, {x1, y, z1}, {x1, y, z0});
    };
    stripe({0, -8.4F}, {295, .14F});
    stripe({0, 8.4F}, {295, .14F});
    for (int dash = 0; dash < 14; ++dash)
        stripe({(static_cast<float>(dash) - 6.5F) * 17, 0}, {7.8F, .31F});
    for (const float end : {-1.F, 1.F}) {
        for (int bar = 0; bar < 8; ++bar)
            stripe({end * 141, (static_cast<float>(bar) - 3.5F) * 1.9F}, {9.2F, .8F});
        for (const float side : {-3.9F, 3.9F}) {
            stripe({end * 120, side}, {6, 1.7F});
            stripe({end * 105, side}, {3.4F, .65F});
            stripe({end * 93, side}, {3.4F, .65F});
        }
    }
    mesh.upload(*this);
}

SyntheticBroadleafGeometry::SyntheticBroadleafGeometry(QQuick3DObject *parent)
    : QQuick3DGeometry(parent) {
    Mesh mesh;
    constexpr int sides = 7;
    constexpr int bands = 4;
    const auto crown = [&](QVector3D center, QVector3D radius) {
        const auto base = static_cast<quint32>(mesh.vertices.size());
        for (int ring = 0; ring <= bands; ++ring) {
            const float latitude =
                std::numbers::pi_v<float> * (static_cast<float>(ring) / bands - .5F);
            for (int side = 0; side < sides; ++side) {
                const float angle =
                    2 * std::numbers::pi_v<float> * static_cast<float>(side) / sides;
                const QVector3D normal{std::cos(latitude) * std::cos(angle), std::sin(latitude),
                                       std::cos(latitude) * std::sin(angle)};
                mesh.vertices.append({center + normal * radius, (normal / radius).normalized()});
            }
        }
        for (int ring = 0; ring < bands; ++ring) {
            for (int side = 0; side < sides; ++side) {
                const auto a = base + static_cast<quint32>(ring * sides + side);
                const auto b = base + static_cast<quint32>(ring * sides + (side + 1) % sides);
                mesh.indices.append({a, a + sides, b, b, a + sides, b + sides});
            }
        }
    };
    crown({0, -21, 0}, {9, 24, 9});
    crown({0, 19, 0}, {31, 36, 32});
    crown({22, 8, 6}, {28, 26, 25});
    crown({-21, 4, -11}, {26, 30, 30});
    mesh.upload(*this);
}

SyntheticFarmGeometry::SyntheticFarmGeometry(QQuick3DObject *parent) : QQuick3DGeometry(parent) {
    Mesh mesh;
    const QVector3D a{-50, 0, -50}, b{50, 0, -50}, c{50, 0, 50}, backLeft{-50, 0, 50};
    const QVector3D wall{0, 70, 0};
    mesh.quad(a, a + wall, b + wall, b);
    mesh.quad(b, b + wall, c + wall, c);
    mesh.quad(c, c + wall, backLeft + wall, backLeft);
    mesh.quad(backLeft, backLeft + wall, a + wall, a);
    for (auto &vertex : mesh.vertices)
        vertex.color = {.87F, .81F, .69F, 1};
    const auto walls = mesh.vertices.size();
    const QVector3D front{0, 100, -50}, back{0, 100, 50};
    mesh.triangle(a + wall, front, b + wall);
    mesh.triangle(c + wall, back, backLeft + wall);
    mesh.quad(a + wall, backLeft + wall, back, front);
    mesh.quad(front, back, c + wall, b + wall);
    for (qsizetype i = walls; i < mesh.vertices.size(); ++i)
        mesh.vertices[i].color = {.30F, .23F, .19F, 1};
    mesh.upload(*this, true);
}

SyntheticFarmInstancing::SyntheticFarmInstancing(QQuick3DObject *parent)
    : QQuick3DInstancing(parent) {}

QByteArray SyntheticFarmInstancing::getInstanceBuffer(int *count) {
    static const auto table = [] {
        QByteArray instances;
        const SyntheticTerrainGeometry terrain;
        for (const auto &[x, z] : farmyards) {
            for (const float offset : {-13.F, 0.F, 15.F}) {
                const float px = x + offset;
                const float pz = z + .26F * offset;
                const auto entry =
                    calculateTableEntry({px, terrain.surfaceHeightAt(px, pz) - .18F, pz},
                                        {.09F + .001F * std::abs(offset), .045F, .13F},
                                        {0, 15 + offset, 0}, QColor{220, 214, 204});
                instances.append(reinterpret_cast<const char *>(&entry), sizeof(entry));
            }
        }
        return instances;
    }();
    *count = static_cast<int>(table.size() / sizeof(InstanceTableEntry));
    return table;
}

SyntheticForestInstancing::SyntheticForestInstancing(QQuick3DObject *parent)
    : QQuick3DInstancing(parent) {}

void SyntheticForestInstancing::setBroadleaf(bool broadleaf) {
    if (broadleaf_ == broadleaf)
        return;
    broadleaf_ = broadleaf;
    markDirty();
    emit broadleafChanged();
}

QByteArray SyntheticForestInstancing::getInstanceBuffer(int *count) {
    static const auto tables = [] {
        const SyntheticTerrainGeometry terrain;
        return std::array{generate(syntheticGroundSeed, terrain),
                          generate(syntheticGroundSeed, terrain, true)};
    }();
    *count = broadleaf_ ? broadleafCount : treeCount;
    return tables[broadleaf_ ? 1 : 0];
}

QByteArray SyntheticForestInstancing::generate(quint32 seed,
                                               const SyntheticTerrainGeometry &terrain,
                                               bool broadleaf) {
    QByteArray table;
    const int count = broadleaf ? broadleafCount : treeCount;
    table.reserve(count * static_cast<qsizetype>(sizeof(InstanceTableEntry)));
    std::mt19937 rng(broadleaf ? seed ^ 0xa511e9b3U : seed);
    const auto random = [&] { return fraction(static_cast<quint32>(rng())); };
    for (int i = 0; i < count;) {
        // Concentrate the trees around flight altitude terrain and scatter some into the foothills.
        const float range = i < count * 4 / 5 ? 1450.F : halfExtent;
        const float x = (random() * 2 - 1) * range;
        const float z = (random() * 2 - 1) * range;
        int shade = 0;
        if (groundColor(x, z, seed, shade) != forestColor ||
            (std::abs(x) < 213 && std::abs(z) < 62))
            continue;
        const float h = 5.F + random() * (broadleaf ? 6.F : 10.F);
        const float w = h * ((broadleaf ? .71F : .40F) + .22F * random());
        const int tint = static_cast<int>(random() * 20);
        const auto tree = calculateTableEntry(
            {x, terrain.surfaceHeightAt(x, z) + h * .45F, z}, {w / 100, h / 100, w / 100},
            {0, 360 * random(), 0}, QColor{(broadleaf ? 60 : 42) + tint, 66 + tint, 34 + tint / 2});
        table.append(reinterpret_cast<const char *>(&tree), sizeof(tree));
        ++i;
    }
    return table;
}
} // namespace aerocommand::presentation
