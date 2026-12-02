#include "../unit/test_aircraft_id.hpp"
#include <aerocommand/application/live_telemetry.hpp>
#include <aerocommand/communication/udp.hpp>
#include <aerocommand/domain/demo_flight.hpp>
#include <catch2/catch_test_macros.hpp>

using namespace std::chrono_literals;
namespace a = aerocommand::application;
namespace t = aerocommand::telemetry;

TEST_CASE("Small simulator UDP sequence reaches GCS state and survives invalid input",
          "[live][system]") {
    auto receiver = std::make_unique<aerocommand::communication::UdpReceiver>("127.0.0.1", 0);
    const auto port = receiver->local_port();
    a::LiveTelemetryService service{std::move(receiver)};
    aerocommand::communication::UdpSender sender{"127.0.0.1", port};
    aerocommand::domain::DemoFlight flight{test_aircraft_id(), {39, 32, 0}};
    const auto wait_for = [&](std::uint64_t valid, std::uint64_t invalid) {
        const auto deadline = a::ReceiptClock::now() + 2s;
        do {
            const auto snapshot = service.snapshot();
            if (snapshot.valid_packets == valid && snapshot.invalid_packets == invalid) {
                return true;
            }
            std::this_thread::yield();
        } while (a::ReceiptClock::now() < deadline);
        return false;
    };
    CHECK(service.snapshot().freshness == a::TelemetryFreshness::Waiting);
    sender.send(t::encode(flight.state(), {0, 0}));
    REQUIRE(wait_for(1, 0));
    const auto first = service.snapshot();
    CHECK(first.packet == t::map_state(flight.state(), {0, 0}));
    auto corrupt = t::encode(flight.state(), {});
    corrupt[64] ^= 1;
    sender.send(corrupt);
    REQUIRE(wait_for(1, 1));
    CHECK(service.snapshot().packet == first.packet);
    CHECK(service.snapshot().received_at == first.received_at);
    for (int step = 0; step < 600; ++step) {
        flight.step();
    }
    const auto middle = t::map_state(flight.state(), {UINT32_MAX, 60000000});
    sender.send(t::encode(middle));
    REQUIRE(wait_for(2, 1));
    CHECK(service.snapshot().packet == middle);
    CHECK(service.snapshot().freshness == a::TelemetryFreshness::Live);
    while (!flight.completed()) {
        flight.step();
    }
    const auto terminal = t::map_state(flight.state(), {0, 95000000});
    sender.send(t::encode(terminal));
    REQUIRE(wait_for(3, 1));
    const auto latest = service.snapshot();
    CHECK(latest.packet == terminal);
    if (latest.packet) {
        CHECK(latest.packet->flight_mode == t::FlightMode::Landed);
    } else {
        FAIL("Terminal telemetry snapshot is missing");
    }
    service.stop();
    CHECK(service.snapshot().freshness == a::TelemetryFreshness::Stopped);
}

TEST_CASE("OS UDP shutdown is bounded in Waiting Live and explicitly sampled Stale",
          "[live][system]") {
    for (const auto freshness : {a::TelemetryFreshness::Waiting, a::TelemetryFreshness::Live,
                                 a::TelemetryFreshness::Stale}) {
        auto receiver = std::make_unique<aerocommand::communication::UdpReceiver>("127.0.0.1", 0);
        const auto port = receiver->local_port();
        a::LiveTelemetryService service{std::move(receiver)};
        if (freshness != a::TelemetryFreshness::Waiting) {
            aerocommand::communication::UdpSender sender{"127.0.0.1", port};
            sender.send(t::encode(t::TelemetryPacketV1{}));
            const auto deadline = a::ReceiptClock::now() + 2s;
            while (service.snapshot().valid_packets == 0 && a::ReceiptClock::now() < deadline) {
                std::this_thread::yield();
            }
            REQUIRE(service.snapshot().valid_packets == 1);
        }
        auto snapshot = service.snapshot();
        if (freshness == a::TelemetryFreshness::Stale && snapshot.received_at) {
            snapshot = service.snapshot(*snapshot.received_at + 1s);
        }
        CHECK(snapshot.freshness == freshness);
        const auto begin = a::ReceiptClock::now();
        service.stop();
        const auto elapsed = a::ReceiptClock::now() - begin;
        INFO("State " << static_cast<int>(freshness) << ": shutdown "
                      << std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count()
                      << " ms");
        CHECK(elapsed < 500ms);
        CHECK(service.snapshot().freshness == a::TelemetryFreshness::Stopped);
        CHECK(service.snapshot().packet == snapshot.packet);
        service.stop();
    }
}
