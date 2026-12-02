#pragma once

#include <QVector2D>
#include <QVector3D>
#include <QtQuick3D/QQuick3DGeometry>
#include <array>
#include <limits>

namespace aerocommand::presentation {
struct Vertex {
    QVector3D position;
    QVector3D normal;
    std::array<float, 4> color{1, 1, 1, 1};
    QVector2D uv{};
};

class Mesh {
  public:
    QList<Vertex> vertices;
    QList<quint32> indices;

    void triangle(QVector3D a, QVector3D b, QVector3D c) {
        const auto normal = QVector3D::normal(b - a, c - a);
        vertices.append({{a, normal}, {b, normal}, {c, normal}});
    }

    void quad(QVector3D a, QVector3D b, QVector3D c, QVector3D d) {
        triangle(a, b, c);
        triangle(a, c, d);
    }

    void upload(QQuick3DGeometry &geometry, bool colored = false, bool textured = false) const {
        using Attribute = QQuick3DGeometry::Attribute;
        geometry.clear();
        if (vertices.isEmpty()) {
            geometry.setBounds({}, {});
            return;
        }
        const float infinity = std::numeric_limits<float>::infinity();
        QVector3D lower{infinity, infinity, infinity};
        QVector3D upper = -lower;
        for (const auto &vertex : vertices) {
            for (int axis = 0; axis < 3; ++axis) {
                lower[axis] = qMin(lower[axis], vertex.position[axis]);
                upper[axis] = qMax(upper[axis], vertex.position[axis]);
            }
        }
        geometry.setBounds(lower, upper);
        geometry.setStride(sizeof(Vertex));
        geometry.setPrimitiveType(QQuick3DGeometry::PrimitiveType::Triangles);
        geometry.setVertexData(
            QByteArray(reinterpret_cast<const char *>(vertices.constData()),
                       vertices.size() * static_cast<qsizetype>(sizeof(Vertex))));
        geometry.addAttribute(Attribute::PositionSemantic, offsetof(Vertex, position),
                              Attribute::F32Type);
        geometry.addAttribute(Attribute::NormalSemantic, offsetof(Vertex, normal),
                              Attribute::F32Type);
        if (colored)
            geometry.addAttribute(Attribute::ColorSemantic, offsetof(Vertex, color),
                                  Attribute::F32Type);
        if (textured)
            geometry.addAttribute(Attribute::TexCoord0Semantic, offsetof(Vertex, uv),
                                  Attribute::F32Type);
        if (!indices.isEmpty()) {
            geometry.setIndexData(
                QByteArray(reinterpret_cast<const char *>(indices.constData()),
                           indices.size() * static_cast<qsizetype>(sizeof(quint32))));
            geometry.addAttribute(Attribute::IndexSemantic, 0, Attribute::U32Type);
        }
    }
};
} // namespace aerocommand::presentation
