#include <aerocommand/communication/udp.hpp>
#include <aerocommand/telemetry/telemetry.hpp>

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <array>
#include <stdexcept>

namespace c = aerocommand::communication;
namespace t = aerocommand::telemetry;
using namespace std::chrono_literals;

TEST_CASE("Loopback preserves complete telemetry datagram bytes and values", "[udp]") {
    c::UdpReceiver receiver{"127.0.0.1", 0};
    REQUIRE(receiver.local_port() != 0);
    c::UdpSender sender{"localhost", receiver.local_port()};
    t::TelemetryPacketV1 expected;
    expected.metadata = {73, 95000000};
    expected.latitude_e7 = -123456789;
    expected.longitude_e7 = 1799999999;
    expected.vertical_speed_mmps = -2000;
    expected.battery_permille = 825;
    expected.flight_mode = t::FlightMode::Descent;
    expected.system_status = t::SystemStatus::Active;
    const auto encoded = t::encode(expected);
    sender.send(encoded);
    const auto received = receiver.receive(68, 2s);
    CHECK(received == std::vector<std::uint8_t>{encoded.begin(), encoded.end()});
    CHECK(t::decode(received) == expected);
}

TEST_CASE("UDP preserves datagram boundaries and binary content including empty payloads",
          "[udp]") {
    c::UdpReceiver receiver{"127.0.0.1", 0};
    c::UdpSender sender{"127.0.0.1", receiver.local_port()};
    const std::array<std::uint8_t, 4> first{0, 255, 128, 1};
    const std::array<std::uint8_t, 2> second{42, 0};
    sender.send(first);
    sender.send(second);
    sender.send({});
    CHECK(receiver.receive(8, 2s) == std::vector<std::uint8_t>{0, 255, 128, 1});
    CHECK(receiver.receive(8, 2s) == std::vector<std::uint8_t>{42, 0});
    CHECK(receiver.receive(8, 2s).empty());
}

TEST_CASE("UDP timeout and invalid receive bounds fail cleanly", "[udp]") {
    c::UdpReceiver receiver{"127.0.0.1", 0};
    CHECK_THROWS_WITH(receiver.receive(68, 10ms), "UDP receive timeout");
    CHECK_THROWS_AS(receiver.receive(0, 1ms), std::invalid_argument);
    CHECK_THROWS_AS(receiver.receive(65508, 1ms), std::invalid_argument);
    CHECK_THROWS_AS(receiver.receive(68, -1ms), std::invalid_argument);
    CHECK_THROWS_AS(receiver.receive(68, 60001ms), std::invalid_argument);
}

TEST_CASE("UDP rejects oversized datagrams then receives the next complete datagram", "[udp]") {
    c::UdpReceiver receiver{"127.0.0.1", 0};
    c::UdpSender sender{"127.0.0.1", receiver.local_port()};
    const auto valid = t::encode(t::TelemetryPacketV1{});
    // A truncated 68-byte prefix would decode successfully if transport lost the boundary.
    for (const std::size_t size : {69U, 70U, 512U}) {
        std::vector<std::uint8_t> oversized(valid.begin(), valid.end());
        oversized.resize(size, 42);
        sender.send(oversized);
        CHECK_THROWS_AS(receiver.receive(68, 2s), std::length_error);
        sender.send(valid);
        CHECK(t::decode(receiver.receive(68, 2s)) == t::TelemetryPacketV1{});
    }
    CHECK_THROWS_AS(sender.send(std::vector<std::uint8_t>(65508)), std::length_error);
}

TEST_CASE("UDP rejects invalid endpoints and conflicting binds", "[udp]") {
    CHECK_THROWS_AS((c::UdpSender{"127.0.0.1", 0}), std::invalid_argument);
    CHECK_THROWS_AS((c::UdpSender{"", 1234}), std::invalid_argument);
    CHECK_THROWS_AS((c::UdpSender{"invalid host!", 1234}), std::runtime_error);
    CHECK_THROWS_AS((c::UdpReceiver{"not-an-address", 0}), std::invalid_argument);
    c::UdpReceiver receiver{"127.0.0.1", 0};
    CHECK_THROWS_AS((c::UdpReceiver{"127.0.0.1", receiver.local_port()}), std::runtime_error);
}

TEST_CASE("Destroying a UDP owner preserves other sockets and releases its bind", "[udp]") {
    c::UdpReceiver receiver{"127.0.0.1", 0};
    c::UdpSender sender{"127.0.0.1", receiver.local_port()};
    for (int iteration = 0; iteration < 8; ++iteration) {
        std::uint16_t released_port{};
        {
            c::UdpReceiver temporary{"127.0.0.1", 0};
            released_port = temporary.local_port();
            c::UdpSender temporary_sender{"127.0.0.1", temporary.local_port()};
            temporary_sender.send(std::array<std::uint8_t, 1>{42});
            CHECK(temporary.receive(1, 2s) == std::vector<std::uint8_t>{42});
        }
        c::UdpReceiver rebound{"127.0.0.1", released_port};
        CHECK(rebound.local_port() == released_port);
        // Failed constructors must also leave the live owners' Winsock references intact.
        CHECK_THROWS_AS((c::UdpReceiver{"127.0.0.1", receiver.local_port()}), std::runtime_error);
        CHECK_THROWS_AS((c::UdpSender{"invalid host!", receiver.local_port()}), std::runtime_error);
        sender.send(std::array<std::uint8_t, 1>{7});
        CHECK(receiver.receive(1, 2s) == std::vector<std::uint8_t>{7});
    }
}
