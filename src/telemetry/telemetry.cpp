#include <aerocommand/telemetry/telemetry.hpp>

#include <algorithm>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <string>
#include <type_traits>

namespace aerocommand::telemetry {
namespace {
void require(bool condition, const char *message) {
    if (!condition) {
        throw std::invalid_argument{message};
    }
}
void validate(const TelemetryPacketV1 &p) {
    require(p.aircraft_id != 0, "Telemetry aircraft ID must be nonzero");
    require(p.latitude_e7 >= -900000000 && p.latitude_e7 <= 900000000, "Invalid latitude E7");
    require(p.longitude_e7 >= -1800000000 && p.longitude_e7 < 1800000000,
            "Invalid canonical longitude E7");
    require(p.altitude_mm >= 0, "Altitude must be above the zero datum");
    require(p.heading_cd < 36000 && p.yaw_cd < 36000, "Invalid heading or yaw");
    require(p.roll_cd >= -18000 && p.roll_cd <= 18000, "Invalid roll");
    require(p.pitch_cd >= -9000 && p.pitch_cd <= 9000, "Invalid pitch");
    require(p.battery_permille <= 1000, "Invalid battery permille");
    require(p.temperature_cd >= -27315, "Temperature below absolute zero");
    // Wire GPS count is 0..255; synthetic Domain measurements currently use 0..64.
    switch (p.flight_mode) {
    case FlightMode::Idle:
    case FlightMode::Climb:
    case FlightMode::Cruise:
    case FlightMode::GentleTurn:
    case FlightMode::Descent:
    case FlightMode::Landed:
        break;
    default:
        throw std::invalid_argument{"Unknown wire FlightMode"};
    }
    switch (p.system_status) {
    case SystemStatus::Standby:
    case SystemStatus::Active:
    case SystemStatus::Completed:
        break;
    default:
        throw std::invalid_argument{"Unknown wire SystemStatus"};
    }
}
template <typename T> T quantize(double value, double scale, const char *field) {
    const double rounded = std::round(value * scale);
    if (!std::isfinite(rounded) ||
        rounded < static_cast<double>(std::numeric_limits<T>::lowest()) ||
        rounded > static_cast<double>(std::numeric_limits<T>::max())) {
        throw std::out_of_range{std::string{"Telemetry measurement out of range: "} + field};
    }
    return static_cast<T>(rounded);
}
template <typename T> void write(EncodedPacket &bytes, std::size_t offset, T value) {
    using U = std::make_unsigned_t<T>;
    U bits = static_cast<U>(value); // Defined modulo 2^N, including negatives.
    for (std::size_t i = sizeof(T); i > 0; --i) {
        bytes[offset + i - 1] = static_cast<std::uint8_t>(bits & 0xffU);
        bits = static_cast<U>(bits >> 8U);
    }
}
template <typename T> T read(std::span<const std::uint8_t> bytes, std::size_t offset) {
    using U = std::make_unsigned_t<T>;
    U bits{};
    for (std::size_t i = 0; i < sizeof(T); ++i) {
        bits = static_cast<U>((bits << 8U) | bytes[offset + i]);
    }
    // C++20 integral conversion is congruent modulo 2^N; no signed shifts or aliasing.
    return static_cast<T>(bits);
}
FlightMode map_mode(domain::FlightMode mode) {
    switch (mode) {
    case domain::FlightMode::Idle:
        return FlightMode::Idle;
    case domain::FlightMode::Climb:
        return FlightMode::Climb;
    case domain::FlightMode::Cruise:
        return FlightMode::Cruise;
    case domain::FlightMode::GentleTurn:
        return FlightMode::GentleTurn;
    case domain::FlightMode::Descent:
        return FlightMode::Descent;
    case domain::FlightMode::Landed:
        return FlightMode::Landed;
    }
    throw std::invalid_argument{"Unknown domain flight mode"};
}
SystemStatus map_status(domain::SystemStatus status) {
    switch (status) {
    case domain::SystemStatus::Standby:
        return SystemStatus::Standby;
    case domain::SystemStatus::Active:
        return SystemStatus::Active;
    case domain::SystemStatus::Completed:
        return SystemStatus::Completed;
    }
    throw std::invalid_argument{"Unknown domain system status"};
}
} // namespace

std::uint32_t crc32(std::span<const std::uint8_t> bytes) noexcept {
    std::uint32_t crc = 0xffffffffU;
    for (const auto byte : bytes) {
        crc ^= byte;
        for (int bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1U) ^ ((crc & 1U) != 0 ? 0xedb88320U : 0U);
        }
    }
    return crc ^ 0xffffffffU;
}
TelemetryPacketV1 map_state(const domain::AircraftState &s, PacketMetadata metadata) {
    TelemetryPacketV1 p;
    p.metadata = metadata;
    p.aircraft_id = s.id().value();
    p.latitude_e7 = quantize<std::int32_t>(s.position().latitude_degrees(), 1e7, "latitude");
    p.longitude_e7 = quantize<std::int32_t>(s.position().longitude_degrees(), 1e7, "longitude");
    if (p.longitude_e7 == 1800000000) {
        p.longitude_e7 = -1800000000;
    }
    p.altitude_mm = quantize<std::int32_t>(s.position().altitude_meters(), 1000, "altitude");
    p.ground_speed_mmps =
        quantize<std::uint32_t>(s.velocity().ground_speed_mps(), 1000, "ground speed");
    p.vertical_speed_mmps =
        quantize<std::int32_t>(s.velocity().vertical_speed_mps(), 1000, "vertical speed");
    p.heading_cd = quantize<std::uint16_t>(s.velocity().heading_degrees(), 100, "heading") % 36000;
    p.roll_cd = quantize<std::int16_t>(s.attitude().roll_degrees(), 100, "roll");
    p.pitch_cd = quantize<std::int16_t>(s.attitude().pitch_degrees(), 100, "pitch");
    p.yaw_cd = quantize<std::uint16_t>(s.attitude().yaw_degrees(), 100, "yaw") % 36000;
    p.battery_permille = quantize<std::uint16_t>(s.battery().percentage(), 10, "battery");
    p.temperature_cd = quantize<std::int16_t>(s.temperature_celsius(), 100, "temperature");
    p.gps_satellites = static_cast<std::uint8_t>(s.gps_satellites());
    p.flight_mode = map_mode(s.flight_mode());
    p.system_status = map_status(s.system_status());
    validate(p);
    return p;
}
EncodedPacket encode(const domain::AircraftState &state, PacketMetadata metadata) {
    return encode(map_state(state, metadata));
}
EncodedPacket encode(const TelemetryPacketV1 &p) {
    validate(p);
    EncodedPacket b{};
    std::copy(magic.begin(), magic.end(), b.begin());
    b[4] = protocol_version;
    b[5] = telemetry_message_type;
    write(b, 6, header_length);
    write(b, 8, payload_length);
    write<std::uint16_t>(b, 10, 0);
    write(b, 12, p.metadata.sequence);
    write(b, 16, p.metadata.simulation_time_us);
    write(b, 24, p.aircraft_id);
    write(b, 28, p.latitude_e7);
    write(b, 32, p.longitude_e7);
    write(b, 36, p.altitude_mm);
    write(b, 40, p.ground_speed_mmps);
    write(b, 44, p.vertical_speed_mmps);
    write(b, 48, p.heading_cd);
    write(b, 50, p.roll_cd);
    write(b, 52, p.pitch_cd);
    write(b, 54, p.yaw_cd);
    write(b, 56, p.battery_permille);
    write(b, 58, p.temperature_cd);
    b[60] = p.gps_satellites;
    b[61] = static_cast<std::uint8_t>(p.flight_mode);
    b[62] = static_cast<std::uint8_t>(p.system_status);
    b[63] = 0;
    write(b, crc_offset, crc32(std::span{b}.first(crc_offset)));
    return b;
}
TelemetryPacketV1 decode(std::span<const std::uint8_t> b) {
    require(b.size() == packet_size, "Telemetry packet must contain exactly 68 bytes");
    require(std::equal(magic.begin(), magic.end(), b.begin()), "Invalid telemetry magic");
    require(b[4] == protocol_version, "Unsupported telemetry version");
    require(b[5] == telemetry_message_type, "Unsupported telemetry message type");
    require(read<std::uint16_t>(b, 6) == header_length, "Invalid header length");
    require(read<std::uint16_t>(b, 8) == payload_length, "Invalid payload length");
    require(read<std::uint16_t>(b, 10) == 0 && b[63] == 0, "Nonzero flags or reserved byte");
    require(read<std::uint32_t>(b, crc_offset) == crc32(b.first(crc_offset)),
            "Telemetry CRC mismatch");
    TelemetryPacketV1 p;
    p.metadata = {read<std::uint32_t>(b, 12), read<std::uint64_t>(b, 16)};
    p.aircraft_id = read<std::uint32_t>(b, 24);
    p.latitude_e7 = read<std::int32_t>(b, 28);
    p.longitude_e7 = read<std::int32_t>(b, 32);
    p.altitude_mm = read<std::int32_t>(b, 36);
    p.ground_speed_mmps = read<std::uint32_t>(b, 40);
    p.vertical_speed_mmps = read<std::int32_t>(b, 44);
    p.heading_cd = read<std::uint16_t>(b, 48);
    p.roll_cd = read<std::int16_t>(b, 50);
    p.pitch_cd = read<std::int16_t>(b, 52);
    p.yaw_cd = read<std::uint16_t>(b, 54);
    p.battery_permille = read<std::uint16_t>(b, 56);
    p.temperature_cd = read<std::int16_t>(b, 58);
    p.gps_satellites = b[60];
    p.flight_mode = static_cast<FlightMode>(b[61]);
    p.system_status = static_cast<SystemStatus>(b[62]);
    validate(p);
    return p;
}
} // namespace aerocommand::telemetry
