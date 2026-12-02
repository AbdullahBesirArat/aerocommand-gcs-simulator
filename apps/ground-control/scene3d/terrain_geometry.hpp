#pragma once

#include "synthetic_ground.hpp"
#include <QtQmlIntegration/qqmlintegration.h>
#include <QtQuick3D/QQuick3DGeometry>

namespace aerocommand::presentation {
class SyntheticTerrainGeometry : public QQuick3DGeometry {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(float size READ size WRITE setSize NOTIFY terrainChanged)
    Q_PROPERTY(int resolution READ resolution WRITE setResolution NOTIFY terrainChanged)
    Q_PROPERTY(float amplitude READ amplitude WRITE setAmplitude NOTIFY terrainChanged)
    Q_PROPERTY(quint32 seed READ seed WRITE setSeed NOTIFY terrainChanged)

  public:
    explicit SyntheticTerrainGeometry(QQuick3DObject *parent = nullptr);
    float size() const { return size_; }
    int resolution() const { return resolution_; }
    float amplitude() const { return amplitude_; }
    quint32 seed() const { return seed_; }
    void setSize(float size);
    void setResolution(int resolution);
    void setAmplitude(float amplitude);
    void setSeed(quint32 seed);
    Q_INVOKABLE float heightAt(float x, float z) const;

    Q_INVOKABLE float surfaceHeightAt(float x, float z) const;

  signals:
    void terrainChanged();

  private:
    void rebuild();
    float size_ = syntheticTerrainSize;
    int resolution_ = 160;
    float amplitude_ = 370;
    quint32 seed_ = syntheticGroundSeed;
};
} // namespace aerocommand::presentation
