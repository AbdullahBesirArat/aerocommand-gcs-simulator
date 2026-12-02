pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls.Basic
import QtQuick.Dialogs

Item {
    id: root
    required property MissionDocumentViewModel documents
    objectName: "missionDocumentControls"
    implicitHeight: controls.implicitHeight
    // The editor Loader can destroy these dialogs while the controller remains alive.
    Component.onDestruction: documents.confirmImport(false)
    ColumnLayout {
        id: controls
        anchors.fill: parent
        RowLayout {
            Button {
                objectName: "importMissionButton"
                text: "IMPORT"
                enabled: !root.documents.busy && !root.documents.confirmationPending
                onClicked: root.documents.chooseImport()
            }
            Button {
                objectName: "exportMissionButton"
                text: "EXPORT"
                enabled: !root.documents.busy && !root.documents.confirmationPending
                onClicked: root.documents.chooseExport()
            }
        }
        Text {
            objectName: "missionDocumentStatus"
            text: root.documents.status
            textFormat: Text.PlainText
            visible: text.length > 0
            color: root.documents.errorCode === 0 ? Theme.text : Theme.stale
            wrapMode: Text.Wrap
            font.pixelSize: 12
            Layout.fillWidth: true
        }
    }
    Connections {
        target: root.documents
        function onImportDialogRequested(): void { importDialog.open(); }
        function onExportDialogRequested(): void { exportDialog.open(); }
        function onStateChanged(): void {
            if (root.documents.confirmationPending && !replaceDialog.opened)
                replaceDialog.open();
        }
    }
    FileDialog {
        id: importDialog
        objectName: "missionImportDialog"
        title: "Import local mission"
        fileMode: FileDialog.OpenFile
        nameFilters: ["AeroCommand missions (*.acmission.json)", "JSON files (*.json)"]
        onAccepted: root.documents.requestImport(selectedFile)
    }
    FileDialog {
        id: exportDialog
        objectName: "missionExportDialog"
        title: "Export current mission"
        fileMode: FileDialog.SaveFile
        defaultSuffix: "acmission.json"
        nameFilters: ["AeroCommand missions (*.acmission.json)"]
        onAccepted: root.documents.exportMission(selectedFile)
    }
    Dialog {
        id: replaceDialog
        objectName: "missionImportConfirmation"
        title: "Replace local mission?"
        implicitWidth: 420
        modal: true
        parent: Overlay.overlay
        x: (parent.width - width) / 2
        y: (parent.height - height) / 2
        closePolicy: Popup.CloseOnEscape
        contentItem: Label { text: "Importing a mission will replace unsaved local edits."; wrapMode: Text.Wrap }
        footer: DialogButtonBox {
            Button { text: "Cancel"; DialogButtonBox.buttonRole: DialogButtonBox.RejectRole }
            Button { text: "Import Anyway"; DialogButtonBox.buttonRole: DialogButtonBox.AcceptRole }
            onAccepted: replaceDialog.accept()
            onRejected: replaceDialog.reject()
        }
        onAccepted: root.documents.confirmImport(true)
        onRejected: root.documents.confirmImport(false)
    }
}
