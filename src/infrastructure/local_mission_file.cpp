#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <aerocommand/infrastructure/local_mission_file.hpp>
namespace aerocommand::infrastructure {
MissionDecodeResult read_local_mission(const QString &path) {
    using Error = MissionDocumentError;
    if (path.isEmpty() || path.startsWith(':'))
        return Error::InvalidPath;
    const QFileInfo info{path};
    if (!info.exists())
        return Error::FileNotFound;
    if (!info.isFile())
        return Error::FileNotReadable;
    if (info.size() > static_cast<qint64>(maximum_mission_document_bytes))
        return Error::DocumentTooLarge;
    QFile file{path};
    if (!file.open(QIODevice::ReadOnly))
        return Error::FileNotReadable;
    // Recheck the path (not a hardened handle-based sandbox) and read at most limit+1.
    if (!QFileInfo{file}.isFile())
        return Error::FileNotReadable;
    const auto bytes = file.read(static_cast<qint64>(maximum_mission_document_bytes) + 1);
    if (file.error() != QFileDevice::NoError)
        return Error::FileNotReadable;
    return decode_mission_document(
        std::string_view{bytes.constData(), static_cast<std::size_t>(bytes.size())});
}
MissionDocumentError write_local_mission(const QString &path, const domain::Mission &mission) {
    using Error = MissionDocumentError;
    if (path.isEmpty() || path.startsWith(':'))
        return Error::InvalidPath;
    const auto encoded = encode_mission_document(mission);
    if (const auto *error = std::get_if<Error>(&encoded))
        return *error;
    const auto &bytes = std::get<std::string>(encoded);
    QSaveFile file{path};
    file.setDirectWriteFallback(false);
    if (!file.open(QIODevice::WriteOnly))
        return Error::FileWriteFailed;
    if (file.write(bytes.data(), static_cast<qint64>(bytes.size())) !=
        static_cast<qint64>(bytes.size())) {
        file.cancelWriting();
        return Error::FileWriteFailed;
    }
    return file.commit() ? Error::None : Error::FileWriteFailed;
}
} // namespace aerocommand::infrastructure
