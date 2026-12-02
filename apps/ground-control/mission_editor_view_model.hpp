#pragma once
#include "mission_view_model.hpp"
#include <QObject>
#include <QtQml/qqmlregistration.h>
#include <aerocommand/application/mission_editor.hpp>

namespace aerocommand::presentation {
class MissionEditorViewModel : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(MissionEditorViewModel)
    QML_UNCREATABLE("Owned by the Ground Control composition root")
    Q_PROPERTY(bool editingEnabled READ editingEnabled NOTIFY stateChanged)
    Q_PROPERTY(bool addWaypointMode READ addWaypointMode NOTIFY stateChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY stateChanged)
    Q_PROPERTY(bool hasSelection READ hasSelection NOTIFY selectionChanged)
    Q_PROPERTY(quint32 selectedWaypointId READ selectedWaypointId NOTIFY selectionChanged)
    Q_PROPERTY(int selectedSequence READ selectedSequence NOTIFY selectionChanged)
    Q_PROPERTY(double selectedLatitude READ selectedLatitude NOTIFY selectionChanged)
    Q_PROPERTY(double selectedLongitude READ selectedLongitude NOTIFY selectionChanged)
    Q_PROPERTY(double selectedAltitude READ selectedAltitude NOTIFY selectionChanged)
    Q_PROPERTY(double selectedSpeed READ selectedSpeed NOTIFY selectionChanged)
    Q_PROPERTY(int selectedAction READ selectedAction NOTIFY selectionChanged)
    Q_PROPERTY(int errorCode READ errorCode NOTIFY errorChanged)
    Q_PROPERTY(QString errorMessage READ errorMessage NOTIFY errorChanged)
    Q_PROPERTY(double defaultAltitude READ defaultAltitude CONSTANT)
    Q_PROPERTY(double defaultSpeed READ defaultSpeed CONSTANT)
  public:
    MissionEditorViewModel(application::MissionEditor &editor, MissionViewModel &mission,
                           QObject *parent = nullptr);
    [[nodiscard]] bool editingEnabled() const { return enabled_; }
    [[nodiscard]] bool addWaypointMode() const { return add_mode_; }
    [[nodiscard]] bool dirty() const { return dirty_; }
    [[nodiscard]] bool hasSelection() const { return selection_ != 0; }
    [[nodiscard]] quint32 selectedWaypointId() const { return selection_; }
    [[nodiscard]] int selectedSequence() const;
    [[nodiscard]] double selectedLatitude() const;
    [[nodiscard]] double selectedLongitude() const;
    [[nodiscard]] double selectedAltitude() const;
    [[nodiscard]] double selectedSpeed() const;
    [[nodiscard]] int selectedAction() const;
    [[nodiscard]] int errorCode() const { return static_cast<int>(error_); }
    [[nodiscard]] QString errorMessage() const;
    [[nodiscard]] double defaultAltitude() const {
        return application::default_waypoint_altitude_meters;
    }
    [[nodiscard]] double defaultSpeed() const { return application::default_waypoint_speed_mps; }
    Q_INVOKABLE void setEditingEnabled(bool enabled);
    Q_INVOKABLE void beginAddWaypoint();
    Q_INVOKABLE void cancelAddWaypoint();
    Q_INVOKABLE bool selectWaypoint(double id);
    Q_INVOKABLE bool addWaypointAt(double latitude, double longitude);
    Q_INVOKABLE bool addWaypoint(double latitude, double longitude, double altitude, double speed,
                                 double action);
    Q_INVOKABLE bool updateSelectedWaypoint(double latitude, double longitude, double altitude,
                                            double speed, double action);
    Q_INVOKABLE bool removeSelectedWaypoint();
    Q_INVOKABLE bool moveSelectedWaypoint(double destination);
    Q_INVOKABLE bool renameMission(const QString &name);
    Q_INVOKABLE bool revert();
    Q_INVOKABLE bool resetDemo();
    bool replaceBaseline(domain::Mission mission); // C++ loading boundary, not QML invokable.
  signals:
    void stateChanged();
    void selectionChanged();
    void errorChanged();

  private:
    [[nodiscard]] const application::WaypointReadRow *selected() const;
    bool reject(application::MissionEditError error);
    bool finish(application::MissionEditResult result, bool clear_selection = false);
    bool enabled();
    void setSelection(quint32 id);
    application::MissionEditor &editor_;
    MissionViewModel &mission_;
    quint32 selection_{};
    bool enabled_{};
    bool add_mode_{};
    bool dirty_{};
    application::MissionEditError error_{application::MissionEditError::None};
};
} // namespace aerocommand::presentation
