#include "test_aircraft_id.hpp"
#include <aerocommand/telemetry/telemetry.hpp>

#include <algorithm>
#include <array>
#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <cmath>
#include <limits>
#include <stdexcept>
#include <vector>

namespace t = aerocommand::telemetry;
namespace d = aerocommand::domain;
namespace {
t::TelemetryPacketV1 known_packet() {
    t::TelemetryPacketV1 p;
    p.metadata = {0x12345678, 0x0102030405060708ULL};
    p.aircraft_id = 0x11223344;
    p.latitude_e7 = 410151370;
    p.longitude_e7 = -123456789;
    p.altitude_mm = 123456;
    p.ground_speed_mmps = 0x01020304;
    p.vertical_speed_mmps = -2000;
    p.heading_cd = 0x1234;
    p.roll_cd = -1234;
    p.pitch_cd = 567;
    p.yaw_cd = 35999;
    p.battery_permille = 825;
    p.temperature_cd = -1250;
    p.gps_satellites = 17;
    p.flight_mode = t::FlightMode::Descent;
    p.system_status = t::SystemStatus::Active;
    return p;
}
void repair_crc(t::EncodedPacket &bytes) {
    const auto crc = t::crc32(std::span{bytes}.first(64));
    bytes[64] = static_cast<std::uint8_t>(crc >> 24U);
    bytes[65] = static_cast<std::uint8_t>(crc >> 16U);
    bytes[66] = static_cast<std::uint8_t>(crc >> 8U);
    bytes[67] = static_cast<std::uint8_t>(crc);
}
d::AircraftState state(d::GeoPosition position, d::Attitude attitude = {0, 0, 0},
                       d::Velocity velocity = {0, 0, 0}, double battery = 100,
                       double temperature = 22) {
    return {test_aircraft_id(42),   position,    attitude, velocity,
            d::Battery{battery},    temperature, 12,       d::FlightMode::Cruise,
            d::SystemStatus::Active};
}
} // namespace

TEST_CASE("IEEE CRC matches standard check vector", "[telemetry][crc]") {
    const std::array<std::uint8_t, 9> check{'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK(t::crc32(check) == 0xcbf43926U);
    CHECK(t::crc32({}) == 0U);
}

TEST_CASE("V1 matches independent complete big endian wire vector", "[telemetry][wire]") {
    // Independently generated with Python struct.pack('>...') and zlib.crc32.
    const t::EncodedPacket expected{
        0x41, 0x43, 0x4d, 0x44, 0x01, 0x01, 0x00, 0x1c, 0x00, 0x24, 0x00, 0x00, 0x12, 0x34,
        0x56, 0x78, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x11, 0x22, 0x33, 0x44,
        0x18, 0x72, 0x69, 0xca, 0xf8, 0xa4, 0x32, 0xeb, 0x00, 0x01, 0xe2, 0x40, 0x01, 0x02,
        0x03, 0x04, 0xff, 0xff, 0xf8, 0x30, 0x12, 0x34, 0xfb, 0x2e, 0x02, 0x37, 0x8c, 0x9f,
        0x03, 0x39, 0xfb, 0x1e, 0x11, 0x04, 0x01, 0x00, 0x8a, 0x53, 0xb2, 0x55};
    const auto packet = known_packet();
    const auto bytes = t::encode(packet);
    CHECK(bytes.size() == 68);
    CHECK(bytes == expected);
    CHECK(t::decode(expected) == packet);
    CHECK(t::decode(bytes) == packet);
    // Independent physical inputs also exercise scaling against the same fixed bytes.
    const d::AircraftState aircraft{test_aircraft_id(0x11223344),
                                    {41.015137, -12.3456789, 123.456},
                                    {-12.34, 5.67, 359.99},
                                    {16909.060, -2.0, 46.60},
                                    d::Battery{82.5},
                                    -12.5,
                                    17,
                                    d::FlightMode::Descent,
                                    d::SystemStatus::Active};
    CHECK(t::map_state(aircraft, packet.metadata) == packet);
    CHECK(t::encode(aircraft, packet.metadata) == expected);
}

TEST_CASE("Domain aircraft identity boundaries map without truncation", "[telemetry][mapping]") {
    CHECK(!d::VehicleId::from_value(0).has_value());
    for (const std::uint32_t id : {1U, UINT32_MAX}) {
        const d::AircraftState aircraft{
            test_aircraft_id(id),    {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
            d::Battery{100},         22,        0,         d::FlightMode::Idle,
            d::SystemStatus::Standby};
        const auto packet = t::decode(t::encode(aircraft, {}));
        CHECK(packet.aircraft_id == id);
        const auto bytes = t::encode(packet);
        if (id == UINT32_MAX) {
            CHECK(bytes[24] == 0xff);
            CHECK(bytes[25] == 0xff);
            CHECK(bytes[26] == 0xff);
            CHECK(bytes[27] == 0xff);
        }
    }
}

TEST_CASE("Mapping accepts representable numeric limits before rejecting overflow",
          "[telemetry][mapping]") {
    const auto aircraft = state(
        {0, 0, static_cast<double>(INT32_MAX) / 1000.0}, {0, 0, 0},
        {static_cast<double>(UINT32_MAX) / 1000.0, static_cast<double>(INT32_MIN) / 1000.0, 0}, 100,
        static_cast<double>(INT16_MAX) / 100.0);
    const auto packet = t::decode(t::encode(aircraft, {}));
    CHECK(packet.altitude_mm == INT32_MAX);
    CHECK(packet.ground_speed_mmps == UINT32_MAX);
    CHECK(packet.vertical_speed_mmps == INT32_MIN);
    CHECK(packet.temperature_cd == INT16_MAX);
    CHECK(t::map_state(state({0, 0, 0}, {0, 0, 0}, {0, static_cast<double>(INT32_MAX) / 1000.0, 0}),
                       {})
              .vertical_speed_mmps == INT32_MAX);
}

TEST_CASE("Domain mapping quantizes measurements within half a wire unit", "[telemetry][mapping]") {
    const auto aircraft = state({41.01513704, -12.34567894, 123.4564}, {-12.344, 5.674, -0.014},
                                {12.3454, -2.0004, 359.994}, 82.54, -12.504);
    const auto p = t::decode(t::encode(aircraft, {7, 100000}));
    CHECK(p == t::map_state(aircraft, {7, 100000}));
    CHECK(p.metadata == t::PacketMetadata{7, 100000});
    CHECK(p.aircraft_id == 42);
    CHECK(p.latitude_e7 == 410151370);
    CHECK(p.longitude_e7 == -123456789);
    CHECK(p.altitude_mm == 123456);
    CHECK(p.ground_speed_mmps == 12345);
    CHECK(p.vertical_speed_mmps == -2000);
    CHECK(p.heading_cd == 35999);
    CHECK(p.yaw_cd == 35999);
    CHECK(p.roll_cd == -1234);
    CHECK(p.pitch_cd == 567);
    CHECK(p.battery_permille == 825);
    CHECK(p.temperature_cd == -1250);
    CHECK(p.gps_satellites == 12);
    CHECK(p.flight_mode == t::FlightMode::Cruise);
    CHECK(p.system_status == t::SystemStatus::Active);
    CHECK(static_cast<double>(p.latitude_e7) / 1e7 ==
          Catch::Approx(aircraft.position().latitude_degrees()).epsilon(0).margin(5e-8));
    CHECK(static_cast<double>(p.altitude_mm) / 1000 ==
          Catch::Approx(aircraft.position().altitude_meters()).epsilon(0).margin(0.0005));
}

TEST_CASE("Coordinates and circular angles retain canonical boundaries after quantization",
          "[telemetry][mapping]") {
    for (double latitude : {-90.0, 0.0, 90.0}) {
        for (double longitude : {-180.0, 180.0, 179.99999999, -179.99999999}) {
            const auto p = t::decode(t::encode(
                state({latitude, longitude, 0}, {-180, 90, 359.999}, {0, 0, 359.999}), {}));
            CHECK(p.latitude_e7 == static_cast<std::int32_t>(latitude * 1e7));
            CHECK(p.longitude_e7 == -1800000000);
            CHECK(p.heading_cd == 0);
            CHECK(p.yaw_cd == 0);
            CHECK(p.roll_cd == -18000);
            CHECK(p.pitch_cd == 9000);
            CHECK(p.altitude_mm == 0);
            CHECK(p.battery_permille == 1000);
        }
    }
    CHECK(t::map_state(state({0, 179.9999999, 0}), {}).longitude_e7 == 1799999999);
    CHECK(t::map_state(state({0, -179.9999999, 0}), {}).longitude_e7 == -1799999999);
    const auto zero = t::map_state(state({0, 0, 0}, {180, -90, 720}, {0, 0, 0}, 0, -273.15), {});
    CHECK(zero.battery_permille == 0);
    CHECK(zero.heading_cd == 0);
    CHECK(zero.yaw_cd == 0);
    CHECK(zero.temperature_cd == -27315);
    // Exactly representable half units verify ties away from zero.
    const auto ties = t::map_state(
        state({0, 0, 0.0625}, {-0.125, 0.125, 0}, {0.0625, -0.0625, 0}, 0.25, -0.125), {});
    CHECK(ties.altitude_mm == 63);
    CHECK(ties.vertical_speed_mmps == -63);
    CHECK(ties.roll_cd == -13);
    CHECK(ties.pitch_cd == 13);
    CHECK(ties.battery_permille == 3);
    CHECK(ties.temperature_cd == -13);
}

TEST_CASE("Wire integer extremes round trip without truncation", "[telemetry][wire]") {
    auto p = known_packet();
    p.metadata = {UINT32_MAX, UINT64_MAX};
    p.aircraft_id = UINT32_MAX;
    p.altitude_mm = INT32_MAX;
    p.ground_speed_mmps = UINT32_MAX;
    p.vertical_speed_mmps = INT32_MIN;
    p.temperature_cd = INT16_MAX;
    p.gps_satellites = UINT8_MAX;
    CHECK(t::decode(t::encode(p)) == p);
    p.vertical_speed_mmps = INT32_MAX;
    p.gps_satellites = 0;
    CHECK(t::decode(t::encode(p)) == p);
}

TEST_CASE("Mapping rejects unrepresentable finite Domain measurements", "[telemetry][validation]") {
    CHECK_THROWS_AS(t::map_state(state({0, 0, 2147483.648}), {}), std::out_of_range);
    CHECK_THROWS_AS(t::map_state(state({0, 0, 0}, {0, 0, 0}, {4294967.296, 0, 0}), {}),
                    std::out_of_range);
    CHECK_THROWS_AS(t::map_state(state({0, 0, 0}, {0, 0, 0}, {0, -2147483.649, 0}), {}),
                    std::out_of_range);
    CHECK_THROWS_AS(t::map_state(state({0, 0, 0}, {0, 0, 0}, {0, 2147483.648, 0}), {}),
                    std::out_of_range);
    CHECK_THROWS_AS(t::map_state(state({0, 0, 0}, {0, 0, 0}, {0, 0, 0}, 100, 327.68), {}),
                    std::out_of_range);
    CHECK_THROWS_AS(t::map_state(state({0, 0, std::numeric_limits<double>::max()}), {}),
                    std::out_of_range);
}

TEST_CASE("Decoder rejects every truncated size and extra bytes", "[telemetry][validation]") {
    const auto good = t::encode(known_packet());
    for (std::size_t size = 0; size < good.size(); ++size) {
        CAPTURE(size);
        CHECK_THROWS_AS(t::decode(std::span{good}.first(size)), std::invalid_argument);
    }
    std::vector<std::uint8_t> oversized(good.begin(), good.end());
    oversized.push_back(0);
    CHECK_THROWS_AS(t::decode(oversized), std::invalid_argument);
}

TEST_CASE("Decoder rejects structural and semantic violations with valid CRC",
          "[telemetry][validation]") {
    struct Mutation {
        std::size_t offset;
        std::vector<std::uint8_t> bytes;
        const char *error;
    };
    const std::vector<Mutation> invalid{
        {0, {0}, "Invalid telemetry magic"},
        {4, {2}, "Unsupported telemetry version"},
        {5, {2}, "Unsupported telemetry message type"},
        {6, {0, 27}, "Invalid header length"},
        {8, {0, 35}, "Invalid payload length"},
        {10, {0, 1}, "Nonzero flags or reserved byte"},
        {63, {1}, "Nonzero flags or reserved byte"},
        {24, {0, 0, 0, 0}, "Telemetry aircraft ID must be nonzero"},
        {28, {0x35, 0xa4, 0xe9, 0x01}, "Invalid latitude E7"},            // +900000001
        {28, {0xca, 0x5b, 0x16, 0xff}, "Invalid latitude E7"},            // -900000001
        {32, {0x6b, 0x49, 0xd2, 0x00}, "Invalid canonical longitude E7"}, // +1800000000
        {32, {0x94, 0xb6, 0x2d, 0xff}, "Invalid canonical longitude E7"}, // -1800000001
        {36, {0xff, 0xff, 0xff, 0xff}, "Altitude must be above the zero datum"},
        {48, {0x8c, 0xa0}, "Invalid heading or yaw"},
        {54, {0x8c, 0xa0}, "Invalid heading or yaw"},
        {50, {0x46, 0x51}, "Invalid roll"},
        {52, {0x23, 0x29}, "Invalid pitch"},
        {56, {0x03, 0xe9}, "Invalid battery permille"},
        {58, {0x95, 0x4c}, "Temperature below absolute zero"}, // -27316
        {61, {6}, "Unknown wire FlightMode"},
        {62, {3}, "Unknown wire SystemStatus"},
        {61, {255}, "Unknown wire FlightMode"},
        {62, {255}, "Unknown wire SystemStatus"}};
    for (const auto &mutation : invalid) {
        CAPTURE(mutation.offset, mutation.bytes);
        auto bytes = t::encode(known_packet());
        std::copy(mutation.bytes.begin(), mutation.bytes.end(),
                  bytes.begin() + static_cast<std::ptrdiff_t>(mutation.offset));
        repair_crc(bytes);
        const std::uint32_t stored_crc = (static_cast<std::uint32_t>(bytes[64]) << 24U) |
                                         (static_cast<std::uint32_t>(bytes[65]) << 16U) |
                                         (static_cast<std::uint32_t>(bytes[66]) << 8U) | bytes[67];
        REQUIRE(stored_crc == t::crc32(std::span{bytes}.first(64)));
        CHECK_THROWS_AS(t::decode(bytes), std::invalid_argument);
        CHECK_THROWS_WITH(t::decode(bytes), mutation.error);
    }
}

TEST_CASE("Every single bit corruption is rejected including the CRC field", "[telemetry][crc]") {
    const auto good = t::encode(known_packet());
    for (std::size_t index = 0; index < good.size(); ++index) {
        for (unsigned bit = 0; bit < 8; ++bit) {
            auto bad = good;
            bad[index] ^= static_cast<std::uint8_t>(1U << bit);
            CHECK_THROWS_AS(t::decode(bad), std::invalid_argument);
        }
    }
}

TEST_CASE("Encoder validates caller built protocol objects", "[telemetry][validation]") {
    auto p = known_packet();
    SECTION("identity") {
        p.aircraft_id = 0;
    }
    SECTION("latitude") {
        p.latitude_e7 = 900000001;
    }
    SECTION("longitude") {
        p.longitude_e7 = 1800000000;
    }
    SECTION("altitude") {
        p.altitude_mm = -1;
    }
    SECTION("heading") {
        p.heading_cd = 36000;
    }
    SECTION("yaw") {
        p.yaw_cd = 36000;
    }
    SECTION("roll") {
        p.roll_cd = -18001;
    }
    SECTION("pitch") {
        p.pitch_cd = -9001;
    }
    SECTION("battery") {
        p.battery_permille = 1001;
    }
    SECTION("temperature") {
        p.temperature_cd = -27316;
    }
    SECTION("mode") {
        // Intentionally construct an unknown enumerator to verify encoder rejection.
        // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
        p.flight_mode = static_cast<t::FlightMode>(255);
    }
    SECTION("status") {
        // Intentionally construct an unknown enumerator to verify encoder rejection.
        // NOLINTNEXTLINE(clang-analyzer-optin.core.EnumCastOutOfRange)
        p.system_status = static_cast<t::SystemStatus>(255);
    }
    CHECK_THROWS_AS(t::encode(p), std::invalid_argument);
}

TEST_CASE("Every explicit wire enum maps independently from Domain ordinals",
          "[telemetry][mapping]") {
    const std::array modes{d::FlightMode::Idle,    d::FlightMode::Climb,
                           d::FlightMode::Cruise,  d::FlightMode::GentleTurn,
                           d::FlightMode::Descent, d::FlightMode::Landed};
    const std::array statuses{d::SystemStatus::Standby, d::SystemStatus::Active,
                              d::SystemStatus::Completed};
    for (std::size_t mode = 0; mode < modes.size(); ++mode) {
        for (std::size_t status = 0; status < statuses.size(); ++status) {
            const d::AircraftState s{test_aircraft_id(), {0, 0, 0}, {0, 0, 0}, {0, 0, 0},
                                     d::Battery{0},      0,         0,         modes[mode],
                                     statuses[status]};
            const auto bytes = t::encode(s, {});
            CHECK(bytes[61] == mode);
            CHECK(bytes[62] == status);
            CHECK(t::decode(bytes) == t::map_state(s, {}));
        }
    }
}
