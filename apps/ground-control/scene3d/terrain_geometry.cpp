#include "terrain_geometry.hpp"
#include "mesh.hpp"
#include <cmath>

namespace aerocommand::presentation {
namespace {
float smooth(float t) {
    t = qBound(0.0F, t, 1.0F);
    return t * t * (3 - 2 * t);
}

struct NoisePoint {
    float x;
    float z;
};

float noise(NoisePoint point, quint32 seed) {
    const auto [x, z] = point;
    const auto ix = static_cast<int>(std::floor(x));
    const auto iz = static_cast<int>(std::floor(z));
    const auto sample = [seed](int a, int b) {
        quint32 bits =
            static_cast<quint32>(a) * 0x9e3779b9U ^ static_cast<quint32>(b) * 0x85ebca6bU ^ seed;
        bits = (bits ^ (bits >> 16)) * 0x7feb352dU;
        bits = (bits ^ (bits >> 15)) * 0x846ca68bU;
        return static_cast<float>((bits ^ (bits >> 16)) >> 8) / 16777215.0F;
    };
    const float s = smooth(x - static_cast<float>(ix));
    const float t = smooth(z - static_cast<float>(iz));
    return std::lerp(std::lerp(sample(ix, iz), sample(ix + 1, iz), s),
                     std::lerp(sample(ix, iz + 1), sample(ix + 1, iz + 1), s), t);
}
} // namespace

SyntheticTerrainGeometry::SyntheticTerrainGeometry(QQuick3DObject *parent)
    : QQuick3DGeometry(parent) {
    rebuild();
}

void SyntheticTerrainGeometry::setSize(float size) {
    if (!std::isfinite(size))
        return;
    size = qBound(10.0F, size, 50000.0F);
    if (size_ != size) {
        size_ = size;
        rebuild();
    }
}

void SyntheticTerrainGeometry::setResolution(int resolution) {
    resolution = qBound(2, resolution, 512);
    if (resolution_ != resolution) {
        resolution_ = resolution;
        rebuild();
    }
}

void SyntheticTerrainGeometry::setAmplitude(float amplitude) {
    if (!std::isfinite(amplitude))
        return;
    amplitude = qBound(0.0F, amplitude, 2000.0F);
    if (amplitude_ != amplitude) {
        amplitude_ = amplitude;
        rebuild();
    }
}

void SyntheticTerrainGeometry::setSeed(quint32 seed) {
    if (seed_ != seed) {
        seed_ = seed;
        rebuild();
    }
}

float SyntheticTerrainGeometry::heightAt(float x, float z) const {
    if (!std::isfinite(x) || !std::isfinite(z))
        return 0;
    x = qBound(-size_ / 2, x, size_ / 2);
    z = qBound(-size_ / 2, z, size_ / 2);
    float height = 0;
    float frequency = 1.0F / 850;
    float weight = .57F;
    for (quint32 octave = 0; octave < 5; ++octave) {
        height += weight * noise({x * frequency, z * frequency}, seed_ + octave);
        frequency *= 2;
        weight *= .47F;
    }
    const float distance = std::hypot(x, z);
    const float basin = smooth((distance - 300) / 500) * amplitude_ * (.015F * height - .012F);
    const float ridge = 1 - std::abs(2 * noise({x / 390, z / 390}, seed_ + 11) - 1);
    const float spine = 1 - std::abs(2 * noise({x / 155, z / 155}, seed_ + 12) - 1);
    const float mountains =
        amplitude_ * (height * height * 1.21F + ridge * ridge * (.12F + .12F * spine) - .12F);
    return std::lerp(basin, mountains, smooth((distance - 1510) / 690));
}

float SyntheticTerrainGeometry::surfaceHeightAt(float x, float z) const {
    if (!std::isfinite(x) || !std::isfinite(z))
        return 0;
    // Match the actual triangle, including on slopes between terrain samples.
    const auto grid = [this](float position) {
        return qBound(0.0F, (position / size_ + .5F) * static_cast<float>(resolution_ - 1),
                      static_cast<float>(resolution_ - 1));
    };
    const float u = grid(x);
    const float v = grid(z);
    const int col = qMin(static_cast<int>(u), resolution_ - 2);
    const int row = qMin(static_cast<int>(v), resolution_ - 2);
    const auto data = vertexData();
    const auto heights = reinterpret_cast<const Vertex *>(data.constData());
    const int a = row * resolution_ + col;
    const int b = a + resolution_;
    const float s = u - static_cast<float>(col);
    const float t = v - static_cast<float>(row);
    if (s + t <= 1)
        return heights[a].position.y() * (1 - s - t) + heights[a + 1].position.y() * s +
               heights[b].position.y() * t;
    return heights[b + 1].position.y() * (s + t - 1) + heights[a + 1].position.y() * (1 - t) +
           heights[b].position.y() * (1 - s);
}

void SyntheticTerrainGeometry::rebuild() {
    Mesh mesh;
    const float step = size_ / static_cast<float>(resolution_ - 1);
    mesh.vertices.reserve(static_cast<qsizetype>(resolution_) * resolution_);
    mesh.indices.reserve(qsizetype{6} * (resolution_ - 1) * (resolution_ - 1));
    for (int row = 0; row < resolution_; ++row) {
        for (int col = 0; col < resolution_; ++col) {
            const float x = static_cast<float>(col) * step - size_ / 2;
            const float z = static_cast<float>(row) * step - size_ / 2;
            const float y = heightAt(x, z);
            const auto normal = QVector3D{heightAt(x - step, z) - heightAt(x + step, z), 2 * step,
                                          heightAt(x, z - step) - heightAt(x, z + step)}
                                    .normalized();
            const float elevation = amplitude_ > 0 ? y / amplitude_ : 0;
            const float olive = smooth(elevation / .48F);
            const float rock = smooth((elevation - .17F) / .37F + 2.4F * (1 - normal.y()));
            const float peak = smooth((elevation - .68F) / .5F);
            const auto channel = [=](float low, float mid, float high, float top) {
                return std::lerp(std::lerp(std::lerp(low, mid, olive), high, rock), top, peak);
            };
            const float variation = .86F + .22F * noise({x / 65, z / 65}, seed_);
            mesh.vertices.append({{x, y, z},
                                  normal,
                                  {variation * channel(.90F, .96F, 1.13F, 1.15F),
                                   variation * channel(.94F, .93F, 1.F, 1.05F),
                                   variation * channel(.87F, .80F, .91F, 1.06F), 1},
                                  {x / size_ + .5F, .5F + z / size_}});
            if (row < resolution_ - 1 && col < resolution_ - 1) {
                const auto a = static_cast<quint32>(row * resolution_ + col);
                const auto b = a + static_cast<quint32>(resolution_);
                mesh.indices.append({a, b, a + 1, a + 1, b, b + 1});
            }
        }
    }
    mesh.upload(*this, true, true);
    update();
    emit terrainChanged();
}
} // namespace aerocommand::presentation
