#include <aerocommand/application/simulator_demo.hpp>
#include <aerocommand/communication/udp.hpp>

#include <charconv>
#include <chrono>
#include <cmath>
#include <exception>
#include <functional>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string_view>
#include <thread>

namespace {
constexpr auto usage = "Usage: simulator [--udp HOST PORT] [--realtime [--speed FACTOR]]";

template <typename Number> Number parse(std::string_view text, const char *message) {
    Number value{};
    const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), value);
    if (error != std::errc{} || end != text.data() + text.size()) {
        throw std::invalid_argument{message};
    }
    return value;
}
} // namespace

int main(int argc, char *argv[]) {
    try {
        const char *host = nullptr;
        unsigned int port{};
        bool realtime = false;
        std::optional<double> speed;
        for (int i = 1; i < argc; ++i) {
            const std::string_view argument{argv[i]};
            if (argument == "--udp" && host == nullptr && argc - i >= 3) {
                host = argv[++i];
                if (std::string_view{host}.empty() || std::string_view{host}.starts_with('-')) {
                    throw std::invalid_argument{usage};
                }
                constexpr auto port_error = "UDP port must be an integer in 1..65535";
                port = parse<unsigned int>(argv[++i], port_error);
                if (port == 0 || port > 65535) {
                    throw std::invalid_argument{port_error};
                }
            } else if (argument == "--realtime" && !realtime) {
                realtime = true;
            } else if (argument == "--speed" && !speed && argc - i >= 2) {
                constexpr auto speed_error = "Speed factor must be a finite number in 0.25..20";
                speed = parse<double>(argv[++i], speed_error);
                if (!std::isfinite(*speed) || *speed < 0.25 || *speed > 20.0) {
                    throw std::invalid_argument{speed_error};
                }
            } else {
                throw std::invalid_argument{usage};
            }
        }
        if (speed && !realtime) {
            throw std::invalid_argument{"--speed requires --realtime"};
        }

        std::optional<aerocommand::communication::UdpSender> sender;
        if (host != nullptr) {
            sender.emplace(host, static_cast<std::uint16_t>(port));
            if (!sender->destination_is_loopback()) {
                std::cerr << "Warning: UDP destination is outside the IPv4 loopback range\n";
            }
        }
        std::function<void()> pace;
        if (realtime) {
            const auto interval = std::chrono::duration_cast<std::chrono::steady_clock::duration>(
                std::chrono::duration<double, std::milli>{100.0 / speed.value_or(1.0)});
            pace = [interval, next = std::chrono::steady_clock::now()]() mutable {
                next += interval;
                std::this_thread::sleep_until(next);
            };
        }
        const auto id = aerocommand::domain::VehicleId::from_value(1);
        if (!id.has_value()) {
            std::cerr << "Invalid demonstration aircraft identity\n";
            return 1;
        }
        const aerocommand::domain::GeoPosition origin{39.0, 32.0, 0.0};
        aerocommand::application::run_simulator_demo(std::cout, *id, origin,
                                                     sender ? &*sender : nullptr, 0, pace);
        return std::cout ? 0 : 1;
    } catch (const std::exception &error) {
        std::cerr << "Simulator failed: " << error.what() << '\n';
        return 1;
    }
}
