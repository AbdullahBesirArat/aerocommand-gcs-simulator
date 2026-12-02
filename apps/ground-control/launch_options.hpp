#pragma once

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace aerocommand::presentation {

struct SnapshotTime {
    double seconds;
    std::string label;
};

struct ModeChange {
    double seconds;
    std::string mode;
};

struct CaptureWindow {
    double begin;
    double end;
};

struct LaunchOptions {
    std::string address = "127.0.0.1";
    std::uint16_t port = 14550;
    bool smoke = false;
    bool verify = false;
    bool onlineMapEnabled = false;
    bool no3d = false;
    int width = 1280;
    int height = 720;
    std::string cameraMode = "chase";
    std::string cameraInsetMode = "normal";
    std::string captureDirectory;
    bool frameless = false;
    std::vector<ModeChange> cameraScript;
    std::vector<ModeChange> insetScript;
    std::vector<CaptureWindow> captureWindows;
    int captureFps = 10;
    std::vector<SnapshotTime> snapshots;
    std::optional<int> exitAfterStaleMs;
    // Keep saving frames for this long after the link turns Stale (0 = Live only).
    int captureStaleMs = 0;
};

inline constexpr auto launchUsage =
    "Usage: ground-control [--listen ADDRESS PORT] [--online-map | --offline-map] "
    "[--no-3d] [--smoke-test | --verify-telemetry] [--window-size WxH] "
    "[--camera-mode chase|orbit|nose] [--camera-inset normal|expanded|swapped] "
    "[--camera-script T:MODE,...] [--inset-script T:MODE,...] [--frameless] "
    "[--capture-frames DIR [--capture-fps N] [--capture-window A-B,...] "
    "[--snapshot-at T1,T2,...] [--capture-stale MS]] [--exit-after-stale MS]";

// Arguments exclude the executable name. Throws std::invalid_argument on invalid input.
LaunchOptions parseLaunchOptions(const std::vector<std::string> &arguments);

} // namespace aerocommand::presentation
