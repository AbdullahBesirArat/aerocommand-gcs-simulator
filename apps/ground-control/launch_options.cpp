#include "launch_options.hpp"

#include <algorithm>
#include <charconv>
#include <cmath>
#include <initializer_list>
#include <limits>
#include <set>
#include <stdexcept>
#include <string_view>

namespace aerocommand::presentation {
namespace {

int parseInteger(std::string_view value, int minimum, int maximum, const char *message) {
    int number{};
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), number);
    if (value.empty() || value.front() == '-' || error != std::errc{} ||
        end != value.data() + value.size() || number < minimum || number > maximum) {
        throw std::invalid_argument{message};
    }
    return number;
}

double parseSeconds(std::string_view value, const char *message) {
    if (value.empty() || value.front() == '-')
        throw std::invalid_argument{message};
    double seconds{};
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), seconds,
                                              std::chars_format::fixed);
    if (error != std::errc{} || end != value.data() + value.size() || !std::isfinite(seconds))
        throw std::invalid_argument{message};
    return seconds;
}

template <typename Consume> void parseList(std::string_view list, Consume consume) {
    for (;;) {
        const auto comma = list.find(',');
        consume(list.substr(0, comma));
        if (comma == std::string_view::npos)
            return;
        list.remove_prefix(comma + 1);
    }
}

std::vector<ModeChange> parseModeScript(std::string_view list,
                                        std::initializer_list<std::string_view> modes,
                                        const char *message) {
    std::vector<ModeChange> script;
    parseList(list, [&](std::string_view entry) {
        const auto separator = entry.find(':');
        if (separator == std::string_view::npos)
            throw std::invalid_argument{message};
        const auto seconds = parseSeconds(entry.substr(0, separator), message);
        const auto mode = entry.substr(separator + 1);
        if ((!script.empty() && seconds <= script.back().seconds) ||
            std::find(modes.begin(), modes.end(), mode) == modes.end())
            throw std::invalid_argument{message};
        script.push_back({seconds, std::string{mode}});
    });
    return script;
}

std::vector<CaptureWindow> parseCaptureWindows(std::string_view list) {
    std::vector<CaptureWindow> windows;
    parseList(list, [&](std::string_view entry) {
        constexpr auto message =
            "Capture windows must be 1..10 ascending, non-overlapping A-B ranges";
        const auto separator = entry.find('-');
        if (separator == std::string_view::npos)
            throw std::invalid_argument{message};
        const auto begin = parseSeconds(entry.substr(0, separator), message);
        const auto end = parseSeconds(entry.substr(separator + 1), message);
        if (end < begin || windows.size() == 10 ||
            (!windows.empty() && begin <= windows.back().end))
            throw std::invalid_argument{message};
        windows.push_back({begin, end});
    });
    return windows;
}

std::vector<SnapshotTime> parseSnapshots(std::string_view list) {
    std::vector<SnapshotTime> snapshots;
    parseList(list, [&](std::string_view value) {
        constexpr auto message =
            "Snapshot times must be a strictly ascending list of 1..20 nonnegative decimal seconds";
        const auto seconds = parseSeconds(value, message);
        if ((!snapshots.empty() && seconds <= snapshots.back().seconds) || snapshots.size() == 20)
            throw std::invalid_argument{message};
        snapshots.push_back({seconds, std::string{value}});
    });
    return snapshots;
}

} // namespace

LaunchOptions parseLaunchOptions(const std::vector<std::string> &arguments) {
    LaunchOptions options;
    std::set<std::string_view> seen;
    for (std::size_t index = 0; index < arguments.size(); ++index) {
        const std::string_view flag = arguments[index];
        const bool mapMode = flag == "--online-map" || flag == "--offline-map";
        if (!seen.insert(mapMode ? "--map-mode" : flag).second) {
            throw std::invalid_argument{"Repeated option " + std::string{flag}};
        }
        const auto operand = [&]() -> const std::string & {
            ++index;
            if (index >= arguments.size() || arguments[index].empty() ||
                arguments[index].starts_with("--")) {
                throw std::invalid_argument{"Missing value for " + std::string{flag}};
            }
            return arguments[index];
        };
        if (mapMode) {
            options.onlineMapEnabled = flag == "--online-map";
        } else if (flag == "--no-3d") {
            options.no3d = true;
        } else if (flag == "--smoke-test") {
            options.smoke = true;
        } else if (flag == "--verify-telemetry") {
            options.verify = true;
        } else if (flag == "--listen") {
            options.address = operand();
            options.port = static_cast<std::uint16_t>(
                parseInteger(operand(), 0, 65535, "Listen port must be an integer in 0..65535"));
        } else if (flag == "--window-size") {
            const std::string_view size = operand();
            const auto separator = size.find('x');
            constexpr auto message = "Window size must be WxH within 1280x720..3840x2160";
            if (separator == std::string_view::npos) {
                throw std::invalid_argument{message};
            }
            options.width = parseInteger(size.substr(0, separator), 1280, 3840, message);
            options.height = parseInteger(size.substr(separator + 1), 720, 2160, message);
        } else if (flag == "--camera-mode") {
            options.cameraMode = operand();
            if (options.cameraMode != "chase" && options.cameraMode != "orbit" &&
                options.cameraMode != "nose") {
                throw std::invalid_argument{"Camera mode must be chase, orbit, or nose"};
            }
        } else if (flag == "--camera-inset") {
            options.cameraInsetMode = operand();
            if (options.cameraInsetMode != "normal" && options.cameraInsetMode != "expanded" &&
                options.cameraInsetMode != "swapped") {
                throw std::invalid_argument{"Camera inset must be normal, expanded, or swapped"};
            }
        } else if (flag == "--frameless") {
            options.frameless = true;
        } else if (flag == "--camera-script") {
            options.cameraScript =
                parseModeScript(operand(), {"chase", "orbit", "nose"},
                                "Camera script requires ascending T:chase|orbit|nose entries");
        } else if (flag == "--inset-script") {
            options.insetScript = parseModeScript(
                operand(), {"normal", "expanded", "swapped"},
                "Inset script requires ascending T:normal|expanded|swapped entries");
        } else if (flag == "--capture-window") {
            options.captureWindows = parseCaptureWindows(operand());
        } else if (flag == "--capture-frames") {
            options.captureDirectory = operand();
        } else if (flag == "--capture-fps") {
            options.captureFps = parseInteger(operand(), 1, 30, "Capture FPS must be in 1..30");
        } else if (flag == "--snapshot-at") {
            options.snapshots = parseSnapshots(operand());
        } else if (flag == "--capture-stale") {
            options.captureStaleMs =
                parseInteger(operand(), 0, 60000, "Stale capture must be in 0..60000 ms");
        } else if (flag == "--exit-after-stale") {
            options.exitAfterStaleMs =
                parseInteger(operand(), 0, std::numeric_limits<int>::max(),
                             "Stale exit delay must be a nonnegative integer");
        } else {
            throw std::invalid_argument{"Unknown option " + std::string{flag}};
        }
    }
    if (options.smoke && options.verify) {
        throw std::invalid_argument{"Choose one verification mode"};
    }
    if (options.captureDirectory.empty() &&
        (seen.contains("--snapshot-at") || seen.contains("--capture-fps") ||
         seen.contains("--capture-window") || seen.contains("--capture-stale"))) {
        throw std::invalid_argument{"--snapshot-at, --capture-fps, --capture-window and "
                                    "--capture-stale require --capture-frames"};
    }
    return options;
}

} // namespace aerocommand::presentation
