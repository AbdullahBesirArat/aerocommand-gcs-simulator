#pragma once

#include <QtQmlIntegration/qqmlintegration.h>
#include <QtQuick3D/QQuick3DGeometry>

namespace aerocommand::presentation {
class ProceduralUavGeometry : public QQuick3DGeometry {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(Part part READ part WRITE setPart NOTIFY partChanged)

  public:
    // Qt 6.8 qmllint cannot resolve QML members of this enum when it has an explicit
    // underlying type (verified: 9 missing-property warnings), so keep the default type.
    // NOLINTNEXTLINE(performance-enum-size)
    enum Part {
        Fuselage,
        Wing,
        TailBooms,
        Tail,
        Propeller,
        Gimbal,
        SensorWindow,
        EngineHousing,
        WingControls,
        Rudders,
        Spinner,
        PropellerBlur,
        AirframeDetails,
        NavLightLeft,
        NavLightRight,
        NavLightTail
    };
    Q_ENUM(Part)
    explicit ProceduralUavGeometry(QQuick3DObject *parent = nullptr);
    Part part() const { return part_; }
    void setPart(Part part);

  signals:
    void partChanged();

  private:
    void rebuild();
    Part part_ = Fuselage;
};
} // namespace aerocommand::presentation
