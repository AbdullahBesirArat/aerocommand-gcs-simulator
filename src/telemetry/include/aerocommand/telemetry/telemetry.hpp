#pragma once

#include <aerocommand/domain/aircraft_state.hpp>

#include <array>
#include <cstdint>
#include <span>

namespace aerocommand::telemetry {

inline constexpr std::size_t packet_size = 68;
inline constexpr std::size_t crc_offset = 64;
inline constexpr std::array<std::uint8_t, 4> magic{0x41, 0x43, 0x4d, 0x44};
inline constexpr std::uint8_t protocol_version = 1;
inline constexpr std::uint8_t telemetry_message_type = 1;
inline constexpr std::uint16_t header_length = 28;
inline constexpr std::uint16_t payload_length = 36;
using EncodedPacket = std::array<std::uint8_t, packet_size>;

enum class FlightMode : std::uint8_t {
    Idle = 0,
    Climb = 1,
    Cruise = 2,
    GentleTurn = 3,
    Descent = 4,
    Landed = 5
};
enum class SystemStatus : std::uint8_t { Standby = 0, Active = 1, Completed = 2 };

struct PacketMetadata {
    std::uint32_t sequence{};
    std::uint64_t simulation_time_us{};
    friend bool operator==(const PacketMetadata &, const PacketMetadata &) = default;
};

// Protocol values, not a memory layout. Encode/decode validate even caller-built values.
struct TelemetryPacketV1 {
    PacketMetadata metadata{};
    std::uint32_t aircraft_id{1};
    std::int32_t latitude_e7{};
    std::int32_t longitude_e7{};
    std::int32_t altitude_mm{};
    std::uint32_t ground_speed_mmps{};
    std::int32_t vertical_speed_mmps{};
    std::uint16_t heading_cd{};
    std::int16_t roll_cd{};
    std::int16_t pitch_cd{};
    std::uint16_t yaw_cd{};
    std::uint16_t battery_permille{};
    std::int16_t temperature_cd{};
    std::uint8_t gps_satellites{};
    FlightMode flight_mode{FlightMode::Idle};
    SystemStatus system_status{SystemStatus::Standby};
    friend bool operator==(const TelemetryPacketV1 &, const TelemetryPacketV1 &) = default;
};

// Nearest integer, ties away from zero; circular longitude/heading/yaw wrap after rounding.
// Invalid input throws invalid_argument; unrepresentable measurements throw out_of_range.
[[nodiscard]] TelemetryPacketV1 map_state(const domain::AircraftState &, PacketMetadata);
[[nodiscard]] EncodedPacket encode(const TelemetryPacketV1 &);
[[nodiscard]] EncodedPacket encode(const domain::AircraftState &, PacketMetadata);
// Throws invalid_argument for any malformed datagram. Does not allocate from input lengths.
[[nodiscard]] TelemetryPacketV1 decode(std::span<const std::uint8_t>);
[[nodiscard]] std::uint32_t crc32(std::span<const std::uint8_t>) noexcept;

} // namespace aerocommand::telemetry
