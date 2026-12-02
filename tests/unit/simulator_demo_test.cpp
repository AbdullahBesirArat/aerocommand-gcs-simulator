#include <aerocommand/application/simulator_demo.hpp>
#include <aerocommand/domain/demo_flight.hpp>
#include <aerocommand/telemetry/telemetry.hpp>

#include "test_aircraft_id.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <algorithm>
#include <iomanip>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
class RecordingSink final : public aerocommand::communication::DatagramSink {
  public:
    std::vector<aerocommand::telemetry::TelemetryPacketV1> packets;
    void send(std::span<const std::uint8_t> bytes) override {
        packets.push_back(aerocommand::telemetry::decode(bytes));
    }
};
class FailingSink final : public aerocommand::communication::DatagramSink {
  public:
    int calls{};
    void send(std::span<const std::uint8_t>) override {
        ++calls;
        throw std::runtime_error{"injected send failure"};
    }
};
} // namespace

TEST_CASE("Application publishes every deterministic tick with sequence and simulation time",
          "[application][telemetry]") {
    RecordingSink sink;
    std::ostringstream output;
    const auto id = test_aircraft_id();
    const aerocommand::domain::GeoPosition origin{39, 32, 0};
    aerocommand::application::run_simulator_demo(output, id, origin, &sink);
    REQUIRE(sink.packets.size() == 951);
    aerocommand::domain::DemoFlight expected{id, origin};
    for (std::uint32_t i = 0; i < 951; ++i) {
        CHECK(sink.packets[i] ==
              aerocommand::telemetry::map_state(expected.state(),
                                                {i, static_cast<std::uint64_t>(i) * 100000}));
        expected.step();
    }
    CHECK(sink.packets.back().metadata.simulation_time_us == 95000000);
    CHECK(sink.packets.front().metadata == aerocommand::telemetry::PacketMetadata{0, 0});
    CHECK(sink.packets[1].metadata.simulation_time_us == 100000);
    CHECK(sink.packets[10].metadata.simulation_time_us == 1000000);
    CHECK(sink.packets.back().metadata.sequence == 950);
    CHECK(sink.packets.back().flight_mode == aerocommand::telemetry::FlightMode::Landed);
    CHECK(sink.packets.back().system_status == aerocommand::telemetry::SystemStatus::Completed);
    std::ostringstream console_only;
    aerocommand::application::run_simulator_demo(console_only, id, origin);
    CHECK(output.str() == console_only.str());
}

TEST_CASE("Publishing sequence wraps modulo 2 to the power 32", "[application][telemetry]") {
    RecordingSink sink;
    std::ostringstream output;
    aerocommand::application::run_simulator_demo(output, test_aircraft_id(), {0, 0, 0}, &sink,
                                                 UINT32_MAX - 1);
    REQUIRE(sink.packets.size() == 951);
    CHECK(sink.packets[0].metadata.sequence == UINT32_MAX - 1);
    CHECK(sink.packets[1].metadata.sequence == UINT32_MAX);
    CHECK(sink.packets[2].metadata.sequence == 0);
    CHECK(sink.packets[3].metadata.sequence == 1);
}

TEST_CASE("Application propagates transport failure without silent retries",
          "[application][telemetry]") {
    FailingSink sink;
    std::ostringstream output;
    CHECK_THROWS_WITH(
        aerocommand::application::run_simulator_demo(output, test_aircraft_id(), {0, 0, 0}, &sink),
        "injected send failure");
    CHECK(sink.calls == 1);
}

TEST_CASE("Application prints a bounded repeatable demo including its terminal state",
          "[application][simulation]") {
    const auto id = test_aircraft_id(42);
    const aerocommand::domain::GeoPosition origin{39.0, 32.0, 0.0};
    std::ostringstream first;
    std::ostringstream second;
    aerocommand::application::run_simulator_demo(first, id, origin);
    aerocommand::application::run_simulator_demo(second, id, origin);
    const auto output = first.str();
    CHECK(output == second.str());
    CHECK(output.find("Aircraft: UAV-42") != std::string::npos);
    CHECK(output.find("t=0.0s LAT=39.000000 LON=32.000000 ALT=0.00m") != std::string::npos);
    CHECK(output.find("t=95.0s") != std::string::npos);
    CHECK(output.ends_with("MODE=Landed STATUS=Completed\n"));
    // Four header lines and 96 snapshots, one per simulated second including both endpoints.
    CHECK(std::count(output.begin(), output.end(), '\n') == 100);
    for (const auto *mode : {"Idle", "Climb", "Cruise", "GentleTurn", "Descent", "Landed"}) {
        CHECK(output.find(std::string{"MODE="} + mode) != std::string::npos);
    }
    std::istringstream records{output};
    std::string line;
    for (int header = 0; header < 4; ++header) {
        REQUIRE(static_cast<bool>(std::getline(records, line)));
    }
    for (int simulated_second = 0; simulated_second <= 95; ++simulated_second) {
        REQUIRE(static_cast<bool>(std::getline(records, line)));
        CHECK(line.starts_with("t=" + std::to_string(simulated_second) + ".0s "));
        for (const auto *field : {"LAT=", "LON=", "ALT=", "SPD=", "VS=", "HDG=", "ROLL=", "PITCH=",
                                  "YAW=", "BAT=", "TEMP=", "GPS=", "MODE=", "STATUS="}) {
            CHECK(line.find(field) != std::string::npos);
        }
    }
    CHECK(!static_cast<bool>(std::getline(records, line)));
}

TEST_CASE("Application leaves caller output formatting unchanged", "[application][simulation]") {
    const auto id = test_aircraft_id();
    std::ostringstream output;
    output << std::scientific << std::setprecision(3);
    const auto flags = output.flags();
    const auto precision = output.precision();
    aerocommand::application::run_simulator_demo(output, id, {0.0, 0.0, 0.0});
    CHECK(output.flags() == flags);
    CHECK(output.precision() == precision);
}

TEST_CASE("Pacing hook follows every publication without changing the demo",
          "[application][simulation]") {
    RecordingSink paced;
    RecordingSink unpaced;
    std::ostringstream paced_output;
    std::ostringstream unpaced_output;
    const auto id = test_aircraft_id();
    const aerocommand::domain::GeoPosition origin{39, 32, 0};
    std::size_t ticks{};
    aerocommand::application::run_simulator_demo(paced_output, id, origin, &paced, 0,
                                                 [&] { CHECK(paced.packets.size() == ++ticks); });
    aerocommand::application::run_simulator_demo(unpaced_output, id, origin, &unpaced);
    CHECK(ticks == 951);
    CHECK(paced.packets == unpaced.packets);
    CHECK(paced_output.str() == unpaced_output.str());

    std::ostringstream console;
    ticks = 0;
    aerocommand::application::run_simulator_demo(console, id, origin, nullptr, 0, [&] { ++ticks; });
    CHECK(ticks == 951);
    CHECK(console.str() == unpaced_output.str());
}
