#include <aerocommand/application/simulator_demo.hpp>
#include <aerocommand/domain/demo_flight.hpp>
#include <aerocommand/telemetry/telemetry.hpp>

#include <chrono>
#include <iomanip>
#include <locale>
#include <ostream>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>

namespace aerocommand::application {
namespace {
std::string_view name(domain::FlightMode mode) {
    switch (mode) {
    case domain::FlightMode::Idle:
        return "Idle";
    case domain::FlightMode::Climb:
        return "Climb";
    case domain::FlightMode::Cruise:
        return "Cruise";
    case domain::FlightMode::GentleTurn:
        return "GentleTurn";
    case domain::FlightMode::Descent:
        return "Descent";
    case domain::FlightMode::Landed:
        return "Landed";
    }
    throw std::logic_error{"Unknown flight mode"};
}

std::string_view name(domain::SystemStatus status) {
    switch (status) {
    case domain::SystemStatus::Standby:
        return "Standby";
    case domain::SystemStatus::Active:
        return "Active";
    case domain::SystemStatus::Completed:
        return "Completed";
    }
    throw std::logic_error{"Unknown system status"};
}

void print_state(std::ostream &output, const domain::DemoFlight &flight) {
    const auto &state = flight.state();
    // Keep formatting and locale local, without altering the caller's stream settings.
    std::ostringstream line;
    line.imbue(std::locale::classic());
    line << std::fixed << std::setprecision(1)
         << "t=" << std::chrono::duration<double>{flight.elapsed()}.count() << "s "
         << std::setprecision(6) << "LAT=" << state.position().latitude_degrees()
         << " LON=" << state.position().longitude_degrees() << std::setprecision(2)
         << " ALT=" << state.position().altitude_meters() << "m"
         << " SPD=" << state.velocity().ground_speed_mps() << "m/s"
         << " VS=" << state.velocity().vertical_speed_mps() << "m/s"
         << " HDG=" << state.velocity().heading_degrees() << "deg"
         << " ROLL=" << state.attitude().roll_degrees() << "deg"
         << " PITCH=" << state.attitude().pitch_degrees() << "deg"
         << " YAW=" << state.attitude().yaw_degrees() << "deg"
         << " BAT=" << state.battery().percentage() << "%"
         << " TEMP=" << state.temperature_celsius() << "C"
         << " GPS=" << state.gps_satellites() << " MODE=" << name(state.flight_mode())
         << " STATUS=" << name(state.system_status()) << '\n';
    output << line.str();
}
} // namespace

void run_simulator_demo(std::ostream &output, domain::VehicleId id, domain::GeoPosition origin,
                        communication::DatagramSink *sink, std::uint32_t initial_sequence,
                        const std::function<void()> &after_tick) {
    domain::DemoFlight flight{id, origin};
    auto sequence = initial_sequence;
    const auto publish = [&] {
        if (sink != nullptr) {
            const auto time =
                std::chrono::duration_cast<std::chrono::microseconds>(flight.elapsed());
            const auto bytes = telemetry::encode(
                flight.state(), {sequence, static_cast<std::uint64_t>(time.count())});
            ++sequence;
            sink->send(bytes);
        }
        if (after_tick) {
            after_tick();
        }
    };
    output << "AeroCommand UAV Simulator\nBuilt on the Sprint 0 console foundation.\nAircraft: UAV-"
           << std::to_string(id.value())
           << "\n10 Hz simulation; output every 1 simulated second.\n";
    print_state(output, flight);
    publish();
    while (!flight.completed()) {
        flight.step();
        publish();
        if (flight.elapsed() % std::chrono::seconds{1} == std::chrono::milliseconds{0}) {
            print_state(output, flight);
        }
    }
}

} // namespace aerocommand::application
