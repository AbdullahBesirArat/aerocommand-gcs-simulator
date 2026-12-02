#pragma once
#include <QString>
#include <aerocommand/infrastructure/mission_document.hpp>
namespace aerocommand::infrastructure {
// Receives a native local path, never a URL or a path obtained from JSON.
[[nodiscard]] MissionDecodeResult read_local_mission(const QString &path);
[[nodiscard]] MissionDocumentError write_local_mission(const QString &path,
                                                       const domain::Mission &mission);
} // namespace aerocommand::infrastructure
