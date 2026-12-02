#pragma once
#include "mission_editor_view_model.hpp"
#include <QUrl>
#include <aerocommand/infrastructure/local_mission_file.hpp>
namespace aerocommand::presentation {
class MissionDocumentViewModel : public QObject {
    Q_OBJECT
    QML_NAMED_ELEMENT(MissionDocumentViewModel)
    QML_UNCREATABLE("Owned by the Ground Control composition root")
    Q_PROPERTY(bool busy READ busy NOTIFY stateChanged)
    Q_PROPERTY(bool confirmationPending READ confirmationPending NOTIFY stateChanged)
    Q_PROPERTY(int errorCode READ errorCode NOTIFY stateChanged)
    Q_PROPERTY(QString status READ status NOTIFY stateChanged)
  public:
    MissionDocumentViewModel(application::MissionEditor &mission, MissionEditorViewModel &editor,
                             QObject *parent = nullptr);
    [[nodiscard]] bool busy() const { return busy_; }
    [[nodiscard]] bool confirmationPending() const { return !pending_.isEmpty(); }
    [[nodiscard]] int errorCode() const { return static_cast<int>(error_); }
    [[nodiscard]] QString status() const;
    Q_INVOKABLE void chooseImport();
    Q_INVOKABLE void chooseExport();
    Q_INVOKABLE bool requestImport(const QUrl &url);
    Q_INVOKABLE bool confirmImport(bool replace);
    Q_INVOKABLE bool exportMission(const QUrl &url);
  signals:
    void stateChanged();
    void importDialogRequested();
    void exportDialogRequested();

  private:
    bool importFile(const QString &path);
    bool report(infrastructure::MissionDocumentError error);
    static QString localPath(const QUrl &url);
    application::MissionEditor &mission_;
    MissionEditorViewModel &editor_;
    QUrl pending_;
    bool busy_{};
    infrastructure::MissionDocumentError error_{infrastructure::MissionDocumentError::None};
    QString success_;
};
} // namespace aerocommand::presentation
