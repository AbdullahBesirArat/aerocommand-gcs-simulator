#include "procedural_uav_geometry.hpp"
#include "mesh.hpp"
#include <cmath>
#include <numbers>

namespace aerocommand::presentation {
namespace {
constexpr float pi = std::numbers::pi_v<float>;

struct LoftResolution {
    int sections;
    int sides;
};

template <typename Surface> void loft(Mesh &mesh, LoftResolution resolution, Surface surface) {
    const auto [sections, sides] = resolution;
    const auto base = static_cast<quint32>(mesh.vertices.size());
    const float step = 1.0F / static_cast<float>(sections);
    for (int i = 0; i <= sections; ++i) {
        const float t = static_cast<float>(i) * step;
        for (int side = 0; side < sides; ++side) {
            const float angle = 2 * pi * static_cast<float>(side) / static_cast<float>(sides);
            const auto tangent = surface(t, angle + .001F) - surface(t, angle - .001F);
            const auto along =
                surface(qMin(1.0F, t + .001F), angle) - surface(qMax(0.0F, t - .001F), angle);
            const auto normal = QVector3D::crossProduct(tangent, along);
            mesh.vertices.append({surface(t, angle), normal / normal.length()});
        }
    }
    const auto vertex = [=](int ring, int side) {
        return base + static_cast<quint32>(ring * sides + side % sides);
    };
    Mesh flat;
    for (int ring = 0; ring < sections; ++ring) {
        for (int side = 0; side < sides; ++side) {
            const auto a = vertex(ring, side);
            const auto b = vertex(ring, side + 1);
            const auto c = vertex(ring + 1, side + 1);
            const auto d = vertex(ring + 1, side);
            mesh.indices.append({a, b, c, a, c, d});
        }
    }
    for (int side = 1; side < sides - 1; ++side) {
        const auto point = [&](int ring, int index) {
            return mesh.vertices[vertex(ring, index)].position;
        };
        const auto cap = [&](QVector3D a, QVector3D b, QVector3D c) {
            const auto normal = QVector3D::crossProduct(b - a, c - a);
            if (const float length = normal.length(); length > 0) {
                const auto unit = normal / length;
                flat.vertices.append({{a, unit}, {b, unit}, {c, unit}});
            }
        };
        cap(point(0, 0), point(0, side + 1), point(0, side));
        cap(point(sections, 0), point(sections, side), point(sections, side + 1));
    }
    for (const auto &entry : flat.vertices) {
        mesh.indices.append(static_cast<quint32>(mesh.vertices.size()));
        mesh.vertices.append(entry);
    }
}

void pod(Mesh &mesh, QVector3D center, QVector3D size, float noseDroop = 0) {
    loft(mesh, {36, 36}, [=](float t, float a) {
        const float u = 2 * t - 1;
        const float profile = std::sqrt(qMax(.0004F, 1 - u * u));
        const float nose = qMax(0.F, -u);
        return center + QVector3D{size.x() * profile * std::cos(a),
                                  size.y() * profile * std::sin(a) - noseDroop * nose * nose,
                                  size.z() * (2 * t - 1)};
    });
}

struct AirfoilProfile {
    float chord;
    float thickness;
};

float thicknessAt(float x, float thickness) {
    // Retain a fine trailing edge so the loft has well-defined normals there.
    return thickness * (.2969F * std::sqrt(x) - .126F * x - .3516F * x * x + .2843F * x * x * x -
                        .1015F * x * x * x * x);
}

QVector3D airfoil(float angle, AirfoilProfile profile) {
    const auto [chord, thickness] = profile;
    const float x = (1 - std::cos(angle)) / 2;
    return {0, std::copysign(thicknessAt(x, thickness) * chord, std::sin(angle)),
            (x - .25F) * chord};
}

struct ChordRange {
    float start;
    float end;
    float thickness;
};

QVector3D section(float angle, float chord, ChordRange range) {
    const float local = (1 - std::cos(angle)) / 2;
    const float width = range.end - range.start;
    const float x = std::lerp(range.start, range.end, local);
    // Round the edges of each hinge gap while retaining the overall airfoil envelope.
    const float nose = range.start > 0 ? std::sqrt(qMin(1.F, local * width / .03F)) : 1.F;
    const float heel = range.end < 1 ? qBound(.025F, (1 - local) * width / .042F, 1.F) : 1.F;
    const float y = thicknessAt(x, range.thickness) * chord * nose * heel;
    return {0, std::copysign(y, std::sin(angle)), (x - .25F) * chord};
}

void wingPanel(Mesh &mesh, float left, float right, ChordRange range) {
    loft(mesh, {12, 48}, [=](float t, float angle) {
        const float x = std::lerp(left, right, t);
        const float taper = std::abs(x) / 2;
        const auto foil = section(angle, std::lerp(.83F, .43F, taper), range);
        return QVector3D{x, .055F * std::abs(x) + foil.y() + .045F * taper * foil.z(),
                         .14F * taper + foil.z()};
    });
}

void fin(Mesh &mesh, float x, ChordRange range) {
    loft(mesh, {8, 40}, [=](float t, float angle) {
        const auto foil = section(angle, .51F - .25F * t, range);
        return QVector3D{x - foil.y(), -.035F + .57F * t, 1.38F + .14F * t + foil.z()};
    });
}

void strut(Mesh &mesh, QVector3D first, QVector3D last, float radius) {
    const auto axis = (last - first).normalized();
    const auto side = QVector3D::normal(axis, {0, 0, 1});
    const auto across = QVector3D::crossProduct(axis, side);
    loft(mesh, {1, 12}, [=](float t, float angle) {
        return first + (last - first) * t +
               radius * (std::cos(angle) * side + std::sin(angle) * across);
    });
}
} // namespace

ProceduralUavGeometry::ProceduralUavGeometry(QQuick3DObject *parent) : QQuick3DGeometry(parent) {
    rebuild();
}

void ProceduralUavGeometry::setPart(Part part) {
    if (part_ == part)
        return;
    part_ = part;
    rebuild();
    emit partChanged();
}

void ProceduralUavGeometry::rebuild() {
    Mesh mesh;
    switch (part_) {
    case Fuselage:
        pod(mesh, {0, 0, -.26F}, {.27F, .23F, 1.02F}, .075F);
        break;
    case Wing:
        wingPanel(mesh, -2, 0, {0, .76F, .70F});
        wingPanel(mesh, 0, 2, {0, .76F, .70F});
        break;
    case WingControls:
        for (float sign : {-1.F, 1.F}) {
            const auto panel = [&](float a, float b) {
                wingPanel(mesh, qMin(sign * a, sign * b), qMax(sign * a, sign * b),
                          {.776F, 1, .68F});
            };
            panel(.18F, .99F);
            panel(1.018F, 1.975F);
        }
        break;
    case TailBooms:
        for (float x : {-.72F, .72F})
            pod(mesh, {x, -.035F, .72F}, {.077F, .077F, .94F});
        break;
    case Tail:
        loft(mesh, {10, 40}, [](float t, float angle) {
            return QVector3D{1.54F * t - .77F, .10F, 1.43F} + airfoil(angle, {.43F, .61F});
        });
        for (float x : {-.72F, .72F})
            fin(mesh, x, {0, .74F, .56F});
        break;
    case Rudders:
        for (float x : {-.72F, .72F})
            fin(mesh, x, {.762F, 1, .54F});
        break;
    case Propeller:
        for (float sign : {-1.F, 1.F}) {
            loft(mesh, {12, 28}, [=](float t, float angle) {
                const float span = sign > 0 ? t : 1 - t;
                const float twist = sign * std::lerp(.78F, .25F, span);
                const auto foil = airfoil(angle, {std::lerp(.127F, .034F, span), .59F});
                return QVector3D{sign * std::lerp(.04F, .55F, span),
                                 foil.y() * std::cos(twist) - foil.z() * std::sin(twist),
                                 foil.z() * std::cos(twist) + foil.y() * std::sin(twist)};
            });
        }
        break;
    case Spinner:
        pod(mesh, {0, 0, .035F}, {.087F, .087F, .12F});
        break;
    case PropellerBlur:
        for (int i = 0; i < 64; ++i) {
            const auto rim = [](int side) {
                const float angle = 2 * pi * static_cast<float>(side) / 64;
                return QVector3D{.55F * std::cos(angle), .55F * std::sin(angle), 0};
            };
            mesh.triangle({}, rim(i), rim(i + 1));
        }
        for (quint32 i = 0; i < static_cast<quint32>(mesh.vertices.size()); ++i)
            mesh.indices.append(i);
        break;
    case Gimbal:
        pod(mesh, {0, -.236F, -.82F}, {.112F, .11F, .112F});
        break;
    case SensorWindow:
        pod(mesh, {0, .124F, -.69F}, {.141F, .095F, .31F});
        pod(mesh, {0, -.245F, -.918F}, {.062F, .056F, .024F});
        break;
    case EngineHousing:
        pod(mesh, {0, .012F, .52F}, {.195F, .171F, .385F});
        break;
    case AirframeDetails:
        for (const float x : {-.108F, .108F})
            strut(mesh, {x, -.15F, -.80F}, {x, -.246F, -.82F}, .024F);
        for (const float x : {-.28F, .28F}) {
            strut(mesh, {x * .58F, -.11F, -.30F}, {x, -.302F, -.24F}, .018F);
            strut(mesh, {x * .58F, -.095F, .34F}, {x, -.302F, .39F}, .018F);
            pod(mesh, {x, -.308F, .09F}, {.028F, .023F, .49F});
        }
        strut(mesh, {.078F, .166F, .23F}, {.10F, .326F, .29F}, .008F);
        pod(mesh, {.16F, .035F, -1.16F}, {.011F, .011F, .15F});
        break;
    case NavLightLeft:
    case NavLightRight:
        pod(mesh, {part_ == NavLightLeft ? -1.98F : 1.98F, .115F, .05F}, {.045F, .025F, .052F});
        break;
    case NavLightTail:
        pod(mesh, {0, .065F, 1.75F}, {.047F, .025F, .032F});
        break;
    }
    mesh.upload(*this);
    update();
}
} // namespace aerocommand::presentation
