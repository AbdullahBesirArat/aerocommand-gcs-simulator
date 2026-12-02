#include "launch_options.hpp"

#include <catch2/catch_test_macros.hpp>
#include <stdexcept>

using aerocommand::presentation::parseLaunchOptions;

TEST_CASE("Ground Control validates both window dimensions") {
    const auto minimum = parseLaunchOptions({"--window-size", "1280x720"});
    CHECK(minimum.width == 1280);
    CHECK(minimum.height == 720);
    const auto maximum = parseLaunchOptions({"--window-size", "3840x2160"});
    CHECK(maximum.width == 3840);
    CHECK(maximum.height == 2160);
    for (const auto *size : {"1279x720", "1280x719", "3841x720", "1280x2161", "1600X900",
                             "1600x900junk", "1600xx900", "x900"}) {
        CHECK_THROWS_AS(parseLaunchOptions({"--window-size", size}), std::invalid_argument);
    }
    CHECK_THROWS_AS(parseLaunchOptions({"--window-size"}), std::invalid_argument);
}

TEST_CASE("Ground Control validates capture FPS") {
    CHECK(parseLaunchOptions({"--capture-frames", "frames"}).captureFps == 10);
    for (const auto *fps : {"1", "30"}) {
        CHECK(parseLaunchOptions({"--capture-frames", "frames", "--capture-fps", fps}).captureFps ==
              std::stoi(fps));
    }
    for (const auto *fps : {"0", "31", "-1", "10.5", "10fps"}) {
        CHECK_THROWS_AS(parseLaunchOptions({"--capture-frames", "frames", "--capture-fps", fps}),
                        std::invalid_argument);
    }
    CHECK_THROWS_AS(parseLaunchOptions({"--capture-fps", "10"}), std::invalid_argument);
}

TEST_CASE("Ground Control validates capture snapshot times") {
    const auto options =
        parseLaunchOptions({"--snapshot-at", "0,5.25,10", "--capture-frames", "frames"});
    REQUIRE(options.snapshots.size() == 3);
    CHECK(options.snapshots[1].seconds == 5.25);
    CHECK(options.snapshots[1].label == "5.25");
    for (const auto *times : {"", "5,4", "5,5.0", "1,", ",1", "1,,2", "-1", "nan", "inf"}) {
        CHECK_THROWS_AS(parseLaunchOptions({"--capture-frames", "frames", "--snapshot-at", times}),
                        std::invalid_argument);
    }
    const std::string twenty = "0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19";
    CHECK(parseLaunchOptions({"--capture-frames", "frames", "--snapshot-at", twenty})
              .snapshots.size() == 20);
    CHECK_THROWS_AS(
        parseLaunchOptions({"--capture-frames", "frames", "--snapshot-at", twenty + ",20"}),
        std::invalid_argument);
    CHECK_THROWS_AS(parseLaunchOptions({"--snapshot-at", "5"}), std::invalid_argument);
}

TEST_CASE("Ground Control validates the initial camera mode") {
    CHECK(parseLaunchOptions({}).cameraMode == "chase");
    for (const auto *mode : {"chase", "orbit", "nose"}) {
        CHECK(parseLaunchOptions({"--camera-mode", mode}).cameraMode == mode);
    }
    for (const auto *mode : {"top", "CHASE", ""}) {
        CHECK_THROWS_AS(parseLaunchOptions({"--camera-mode", mode}), std::invalid_argument);
    }
    CHECK_THROWS_AS(parseLaunchOptions({"--camera-mode", "chase", "--camera-mode", "nose"}),
                    std::invalid_argument);
}

TEST_CASE("Ground Control validates the unattended exit delay") {
    CHECK_FALSE(parseLaunchOptions({}).exitAfterStaleMs.has_value());
    CHECK(parseLaunchOptions({"--exit-after-stale", "0"}).exitAfterStaleMs == 0);
    CHECK(parseLaunchOptions({"--exit-after-stale", "4000"}).exitAfterStaleMs == 4000);
    CHECK_THROWS_AS(parseLaunchOptions({"--exit-after-stale", "-1"}), std::invalid_argument);
    CHECK_THROWS_AS(parseLaunchOptions({"--exit-after-stale", "2147483648"}),
                    std::invalid_argument);
}

TEST_CASE("Stale capture duration is bounded and requires a capture directory") {
    CHECK(parseLaunchOptions({}).captureStaleMs == 0);
    CHECK(
        parseLaunchOptions({"--capture-frames", "out", "--capture-stale", "6000"}).captureStaleMs ==
        6000);
    CHECK(parseLaunchOptions({"--capture-frames", "out", "--capture-stale", "0"}).captureStaleMs ==
          0);
    CHECK_THROWS_AS(parseLaunchOptions({"--capture-frames", "out", "--capture-stale", "-1"}),
                    std::invalid_argument);
    CHECK_THROWS_AS(parseLaunchOptions({"--capture-frames", "out", "--capture-stale", "60001"}),
                    std::invalid_argument);
    CHECK_THROWS_AS(parseLaunchOptions({"--capture-stale", "6000"}), std::invalid_argument);
}

TEST_CASE("Cinematic scripts validate ordered timestamps and modes") {
    const auto options =
        parseLaunchOptions({"--camera-script", "0:orbit,5:nose,25:chase", "--inset-script",
                            "0:expanded,30:swapped,50:normal", "--frameless"});
    CHECK(options.frameless);
    REQUIRE(options.cameraScript.size() == 3);
    CHECK(options.cameraScript[1].seconds == 5);
    CHECK(options.cameraScript[1].mode == "nose");
    CHECK(options.insetScript[1].mode == "swapped");
    for (const auto *script : {"", "1:CHASE", "-1:chase", "nan:chase", "inf:nose", "1:chase,1:nose",
                               "2:nose,1:orbit", "0:orbit,", "1:chase:orbit", "1e2:chase"})
        CHECK_THROWS_AS(parseLaunchOptions({"--camera-script", script}), std::invalid_argument);
    CHECK_THROWS_AS(parseLaunchOptions({"--inset-script", "0:orbit"}), std::invalid_argument);
    CHECK_THROWS_AS(parseLaunchOptions({"--camera-script"}), std::invalid_argument);
    CHECK_THROWS_AS(parseLaunchOptions({"--frameless", "--frameless"}), std::invalid_argument);
}
TEST_CASE("Capture windows validate inclusive disjoint ranges") {
    const auto options =
        parseLaunchOptions({"--capture-frames", "frames", "--capture-window", "0-0,20-35,50.5-60"});
    REQUIRE(options.captureWindows.size() == 3);
    CHECK(options.captureWindows[1].begin == 20);
    CHECK(options.captureWindows[1].end == 35);
    for (const auto *ranges :
         {"", "1", "2-1", "-1-5", "0-5,5-10", "5-10,0-2", "0-inf", "0-nan", "0-1,", "0-1-2",
          "0-1,2-3,4-5,6-7,8-9,10-11,12-13,14-15,16-17,18-19,20-21"})
        CHECK_THROWS_AS(
            parseLaunchOptions({"--capture-frames", "frames", "--capture-window", ranges}),
            std::invalid_argument);
    CHECK_THROWS_AS(parseLaunchOptions({"--capture-window", "20-35"}), std::invalid_argument);
}
