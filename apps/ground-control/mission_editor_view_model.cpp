#include "mission_editor_view_model.hpp"
#include <QThread>
#include <algorithm>
#include <cmath>
#include <limits>
#include <optional>
#include <utility>

namespace aerocommand::presentation {
namespace {
std::optional<int> integer(double value) {
    if (!std::isfinite(value) || std::floor(value) != value ||
        value < std::numeric_limits<int>::min() || value > std::numeric_limits<int>::max()) {
        return std::nullopt;
    }
    return static_cast<int>(value);
}
} // namespace
MissionEditorViewModel::MissionEditorViewModel(application::MissionEditor &editor,
                                               MissionViewModel &mission, QObject *parent)
    : QObject{parent}, editor_{editor}, mission_{mission}, dirty_{editor.is_dirty()} {
    mission_.replace(editor_.snapshot());
}
const application::WaypointReadRow *MissionEditorViewModel::selected() const {
    const auto &rows = editor_.snapshot().waypoints();
    const auto found = std::find_if(rows.begin(), rows.end(),
                                    [&](const auto &row) { return row.id == selection_; });
    return found == rows.end() ? nullptr : &*found;
}
int MissionEditorViewModel::selectedSequence() const {
    const auto *row = selected();
    return row ? static_cast<int>(row->sequence) : 0;
}
double MissionEditorViewModel::selectedLatitude() const {
    const auto *row = selected();
    return row ? row->latitude_degrees : 0;
}
double MissionEditorViewModel::selectedLongitude() const {
    const auto *row = selected();
    return row ? row->longitude_degrees : 0;
}
double MissionEditorViewModel::selectedAltitude() const {
    const auto *row = selected();
    return row ? row->altitude_meters : defaultAltitude();
}
double MissionEditorViewModel::selectedSpeed() const {
    const auto *row = selected();
    return row ? row->target_speed_mps : defaultSpeed();
}
int MissionEditorViewModel::selectedAction() const {
    const auto *row = selected();
    return row && row->action_text == "HOLD" ? 1 : 0;
}
QString MissionEditorViewModel::errorMessage() const {
    using application::MissionEditError;
    switch (error_) {
    case MissionEditError::None:
        return {};
    case MissionEditError::InvalidMissionName:
        return tr("Name requires 1–80 bytes, nonblank, without control characters.");
    case MissionEditError::InvalidWaypointId:
        return tr("Choose a valid waypoint ID.");
    case MissionEditError::DuplicateWaypointId:
        return tr("Waypoint IDs must be unique.");
    case MissionEditError::InvalidLatitude:
        return tr("Latitude must be finite and between -90 and 90.");
    case MissionEditError::InvalidLongitude:
        return tr("Longitude must be finite and between -180 and 180.");
    case MissionEditError::InvalidAltitude:
        return tr("Altitude must be finite and between 0 and 10000 m.");
    case MissionEditError::InvalidSpeed:
        return tr("Speed must be finite and between 0 and 100 m/s.");
    case MissionEditError::InvalidAction:
        return tr("Choose PASS or HOLD.");
    case MissionEditError::WaypointNotFound:
        return tr("Select an existing waypoint.");
    case MissionEditError::WaypointLimitReached:
        return tr("Mission supports at most 256 waypoints.");
    case MissionEditError::InvalidMove:
        return tr("Destination must be an existing waypoint row.");
    case MissionEditError::EditingDisabled:
        return tr("Enable mission editing and the requested placement mode first.");
    }
    return {};
}
bool MissionEditorViewModel::reject(application::MissionEditError error) {
    if (error_ != error) {
        error_ = error;
        emit errorChanged();
    }
    return false;
}
bool MissionEditorViewModel::enabled() {
    Q_ASSERT(QThread::currentThread() == thread());
    return enabled_ || reject(application::MissionEditError::EditingDisabled);
}
void MissionEditorViewModel::setSelection(quint32 id) {
    if (selection_ != id) {
        selection_ = id;
        emit selectionChanged();
    }
}
bool MissionEditorViewModel::finish(application::MissionEditResult result, bool clear_selection) {
    if (!result.success()) {
        return reject(result.error);
    }
    const bool dirty_changed = dirty_ != editor_.is_dirty();
    dirty_ = editor_.is_dirty(); // All property getters are coherent during model reset callbacks.
    if (error_ != application::MissionEditError::None) {
        error_ = application::MissionEditError::None;
        emit errorChanged();
    }
    if (clear_selection || (hasSelection() && selected() == nullptr)) {
        setSelection(0);
    }
    if (result.changed) {
        mission_.replace(editor_.snapshot());
        emit selectionChanged();
    }
    if (dirty_changed) {
        emit stateChanged();
    }
    return true;
}
void MissionEditorViewModel::setEditingEnabled(bool enabled_value) {
    Q_ASSERT(QThread::currentThread() == thread());
    if (enabled_ == enabled_value) {
        return;
    }
    enabled_ = enabled_value;
    if (!enabled_) {
        add_mode_ = false;
        setSelection(0);
    }
    emit stateChanged();
}
void MissionEditorViewModel::beginAddWaypoint() {
    if (!enabled()) {
        return;
    }
    finish({}); // Starting a new placement intent dismisses an earlier validation error.
    setSelection(0);
    if (!add_mode_) {
        add_mode_ = true;
        emit stateChanged();
    }
}
void MissionEditorViewModel::cancelAddWaypoint() {
    Q_ASSERT(QThread::currentThread() == thread());
    finish({}); // Cancel is a successful UI action, without changing mission/model/selection.
    if (add_mode_) {
        add_mode_ = false;
        emit stateChanged();
    }
}
bool MissionEditorViewModel::selectWaypoint(double value) {
    if (!enabled()) {
        return false;
    }
    if (!std::isfinite(value) || std::floor(value) != value || value < 1 ||
        value > std::numeric_limits<quint32>::max()) {
        return reject(application::MissionEditError::InvalidWaypointId);
    }
    const auto id = static_cast<quint32>(value);
    const auto &rows = editor_.snapshot().waypoints();
    if (std::none_of(rows.begin(), rows.end(), [id](const auto &row) { return row.id == id; })) {
        return reject(application::MissionEditError::WaypointNotFound);
    }
    setSelection(id);
    return finish({});
}
bool MissionEditorViewModel::addWaypointAt(double latitude, double longitude) {
    if (!enabled() || !add_mode_) {
        return reject(application::MissionEditError::EditingDisabled);
    }
    return addWaypoint(latitude, longitude, defaultAltitude(), defaultSpeed(),
                       application::default_waypoint_action);
}
// QML supplies primitive numeric fields in form order; representation/domain checks follow.
// NOLINTBEGIN(bugprone-easily-swappable-parameters)
bool MissionEditorViewModel::addWaypoint(double latitude, double longitude, double altitude,
                                         double speed, double action_value) {
    if (!enabled()) {
        return false;
    }
    const auto action = integer(action_value);
    if (!action) {
        return reject(application::MissionEditError::InvalidAction);
    }
    const auto result = editor_.add_waypoint({latitude, longitude, altitude, speed, *action});
    if (!finish(result)) {
        return false;
    } // Failed placement retains one-shot mode for correction/cancel.
    setSelection(editor_.snapshot().waypoints().back().id);
    cancelAddWaypoint();
    return true;
}
bool MissionEditorViewModel::updateSelectedWaypoint(double latitude, double longitude,
                                                    double altitude, double speed,
                                                    double action_value) {
    if (!enabled()) {
        return false;
    }
    const auto action = integer(action_value);
    if (!action) {
        return reject(application::MissionEditError::InvalidAction);
    }
    return finish(
        editor_.update_waypoint(selection_, {latitude, longitude, altitude, speed, *action}));
}
// NOLINTEND(bugprone-easily-swappable-parameters)
bool MissionEditorViewModel::removeSelectedWaypoint() {
    return enabled() && finish(editor_.remove_waypoint(selection_));
}
bool MissionEditorViewModel::moveSelectedWaypoint(double destination_value) {
    if (!enabled()) {
        return false;
    }
    const auto destination = integer(destination_value);
    if (!destination) {
        return reject(application::MissionEditError::InvalidMove);
    }
    return finish(editor_.move_waypoint(selection_, *destination));
}
bool MissionEditorViewModel::renameMission(const QString &name) {
    return enabled() && finish(editor_.rename_mission(name.toStdString()));
}
bool MissionEditorViewModel::revert() {
    if (!enabled()) {
        return false;
    }
    cancelAddWaypoint();
    return finish(editor_.revert(), true);
}
bool MissionEditorViewModel::resetDemo() {
    return enabled() && replaceBaseline(application::demonstration_mission_definition());
}
bool MissionEditorViewModel::replaceBaseline(domain::Mission mission) {
    Q_ASSERT(QThread::currentThread() == thread());
    // Preserve selection and placement if Application candidate/snapshot allocation fails.
    const auto result = editor_.replace_baseline(std::move(mission));
    cancelAddWaypoint();
    return finish(result, true);
}
} // namespace aerocommand::presentation
