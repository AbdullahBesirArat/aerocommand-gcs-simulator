#pragma once
#include <aerocommand/domain/mission.hpp>
#include <cstddef>
#include <string>
#include <string_view>
#include <variant>

namespace aerocommand::infrastructure {
inline constexpr std::size_t maximum_mission_document_bytes = std::size_t{256} * 1024;
enum class MissionDocumentError : std::uint8_t {
    None,
    InvalidPath,
    FileNotFound,
    FileNotReadable,
    FileWriteFailed,
    DocumentTooLarge,
    InvalidUtf8,
    InvalidJson,
    DuplicateKey,
    InvalidRoot,
    InvalidFormat,
    MissingField,
    UnknownField,
    InvalidFieldType,
    UnsupportedSchemaVersion,
    InvalidMission,
    WaypointLimitExceeded,
    NestingLimitExceeded
};
using MissionDecodeResult = std::variant<domain::Mission, MissionDocumentError>;
using MissionEncodeResult = std::variant<std::string, MissionDocumentError>;
// Explicit V1 mapping; no JSON types cross this Infrastructure boundary.
[[nodiscard]] MissionDecodeResult decode_mission_document(std::string_view bytes);
[[nodiscard]] MissionEncodeResult encode_mission_document(const domain::Mission &mission);
} // namespace aerocommand::infrastructure
