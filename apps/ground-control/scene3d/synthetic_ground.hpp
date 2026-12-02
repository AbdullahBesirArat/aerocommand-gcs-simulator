#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QtQuick3D/QQuick3DGeometry>
#include <QtQuick3D/QQuick3DInstancing>
#include <QtQuick3D/QQuick3DTextureData>

namespace aerocommand::presentation {
class SyntheticTerrainGeometry;

inline constexpr float syntheticTerrainSize = 6000;
inline constexpr quint32 syntheticGroundSeed = 1729;

class SyntheticGroundTexture : public QQuick3DTextureData {
    Q_OBJECT
    QML_ELEMENT

  public:
    static constexpr int imageSize = 2048;
    explicit SyntheticGroundTexture(QQuick3DObject *parent = nullptr);
    static const QByteArray &pixels();
    static QByteArray generate(quint32 seed, bool mapView = false);
};

class SyntheticRunwayMarkings : public QQuick3DGeometry {
    Q_OBJECT
    QML_ELEMENT

  public:
    explicit SyntheticRunwayMarkings(QQuick3DObject *parent = nullptr);
};

class SyntheticSurfaceDetail : public QQuick3DTextureData {
    Q_OBJECT
    QML_ELEMENT

  public:
    explicit SyntheticSurfaceDetail(QQuick3DObject *parent = nullptr);
};

class SyntheticBroadleafGeometry : public QQuick3DGeometry {
    Q_OBJECT
    QML_ELEMENT

  public:
    explicit SyntheticBroadleafGeometry(QQuick3DObject *parent = nullptr);
};

class SyntheticFarmInstancing : public QQuick3DInstancing {
    Q_OBJECT
    QML_ELEMENT

  public:
    explicit SyntheticFarmInstancing(QQuick3DObject *parent = nullptr);

  protected:
    QByteArray getInstanceBuffer(int *count) override;
};

class SyntheticFarmGeometry : public QQuick3DGeometry {
    Q_OBJECT
    QML_ELEMENT

  public:
    explicit SyntheticFarmGeometry(QQuick3DObject *parent = nullptr);
};

class SyntheticForestInstancing : public QQuick3DInstancing {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool broadleaf READ broadleaf WRITE setBroadleaf NOTIFY broadleafChanged)

  public:
    static constexpr int treeCount = 4200;
    static constexpr int broadleafCount = 1300;
    explicit SyntheticForestInstancing(QQuick3DObject *parent = nullptr);
    bool broadleaf() const { return broadleaf_; }
    void setBroadleaf(bool broadleaf);
    static QByteArray generate(quint32 seed, const SyntheticTerrainGeometry &terrain,
                               bool broadleaf = false);

  signals:
    void broadleafChanged();

  protected:
    QByteArray getInstanceBuffer(int *count) override;

  private:
    bool broadleaf_ = false;
};
} // namespace aerocommand::presentation
