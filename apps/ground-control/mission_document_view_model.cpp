#include "mission_document_view_model.hpp"
#include <QDir>
#include <QScopedValueRollback>
#include <QThread>
#include <utility>
namespace aerocommand::presentation {
MissionDocumentViewModel::MissionDocumentViewModel(application::MissionEditor &mission,
                                                   MissionEditorViewModel &editor, QObject *parent)
    : QObject{parent}, mission_{mission}, editor_{editor} {}
QString MissionDocumentViewModel::status() const {
    using Error = infrastructure::MissionDocumentError;
    switch (error_) {
    case Error::None:
        return success_;
    case Error::InvalidPath:
        return tr("Choose a local mission file.");
    case Error::FileNotFound:
        return tr("Mission file was not found.");
    case Error::FileNotReadable:
        return tr("Mission file must be a readable regular file.");
    case Error::FileWriteFailed:
        return tr("Could not export the mission. Previous file was not replaced.");
    case Error::DocumentTooLarge:
        return tr("Mission document exceeds 256 KiB.");
    case Error::InvalidUtf8:
        return tr("Mission document must contain valid UTF-8.");
    case Error::InvalidJson:
        return tr("Mission document is not valid JSON.");
    case Error::DuplicateKey:
        return tr("Mission document contains duplicate object keys.");
    case Error::InvalidRoot:
        return tr("Mission document must be a JSON object.");
    case Error::InvalidFormat:
        return tr("File is not an AeroCommand mission document.");
    case Error::MissingField:
        return tr("Mission document is missing a required field.");
    case Error::UnknownField:
        return tr("Mission document contains an unsupported field.");
    case Error::InvalidFieldType:
        return tr("Mission document contains an incorrect field type.");
    case Error::UnsupportedSchemaVersion:
        return tr("Unsupported mission file version.");
    case Error::InvalidMission:
        return tr("Mission document violates mission validation rules.");
    case Error::WaypointLimitExceeded:
        return tr("Mission document exceeds 256 waypoints.");
    case Error::NestingLimitExceeded:
        return tr("Mission document is nested too deeply.");
    }
    return {};
}
QString MissionDocumentViewModel::localPath(const QUrl &url) {
    if (!url.isValid() || !url.isLocalFile() || !url.host().isEmpty() || url.hasQuery() ||
        url.hasFragment())
        return {};
    auto path = url.toLocalFile();
    if (!QDir::isAbsolutePath(path) || path.startsWith(':') || path.startsWith("//") ||
        path.startsWith("\\\\") || path.contains(QChar{0}))
        return {};
    return path;
}
void MissionDocumentViewModel::chooseImport() {
    Q_ASSERT(QThread::currentThread() == thread());
    if (!busy_ && !confirmationPending())
        emit importDialogRequested();
}
void MissionDocumentViewModel::chooseExport() {
    Q_ASSERT(QThread::currentThread() == thread());
    if (!busy_ && !confirmationPending())
        emit exportDialogRequested();
}
bool MissionDocumentViewModel::report(infrastructure::MissionDocumentError error) {
    error_ = error;
    if (error_ != infrastructure::MissionDocumentError::None)
        success_.clear();
    emit stateChanged();
    return error_ == infrastructure::MissionDocumentError::None;
}
bool MissionDocumentViewModel::requestImport(const QUrl &url) {
    Q_ASSERT(QThread::currentThread() == thread());
    if (busy_ || confirmationPending())
        return false;
    const auto path = localPath(url);
    if (path.isEmpty())
        return report(infrastructure::MissionDocumentError::InvalidPath);
    if (mission_.is_dirty()) {
        pending_ = url;
        emit stateChanged();
        return false;
    }
    return importFile(path);
}
bool MissionDocumentViewModel::confirmImport(bool replace) {
    Q_ASSERT(QThread::currentThread() == thread());
    if (busy_ || !confirmationPending())
        return false;
    const auto path = localPath(pending_);
    pending_.clear();
    // Enter the busy guard before notifying observers that confirmation has cleared.
    if (replace)
        return importFile(path);
    emit stateChanged();
    return false;
}
bool MissionDocumentViewModel::importFile(const QString &path) {
    QScopedValueRollback<bool> operation{busy_, true};
    emit stateChanged();
    auto decoded = infrastructure::read_local_mission(path);
    if (const auto *error = std::get_if<infrastructure::MissionDocumentError>(&decoded)) {
        busy_ = false;
        return report(*error);
    }
    editor_.replaceBaseline(std::get<domain::Mission>(std::move(decoded)));
    success_ = tr("Imported \"%1\"").arg(QString::fromStdString(mission_.current().name()));
    busy_ = false;
    return report(infrastructure::MissionDocumentError::None);
}
bool MissionDocumentViewModel::exportMission(const QUrl &url) {
    Q_ASSERT(QThread::currentThread() == thread());
    if (busy_ || confirmationPending())
        return false;
    const auto path = localPath(url);
    if (path.isEmpty())
        return report(infrastructure::MissionDocumentError::InvalidPath);
    QScopedValueRollback<bool> operation{busy_, true};
    emit stateChanged();
    const auto result = infrastructure::write_local_mission(path, mission_.current());
    success_ = tr("Exported mission successfully. Editor baseline unchanged.");
    busy_ = false;
    return report(result);
}
} // namespace aerocommand::presentation
