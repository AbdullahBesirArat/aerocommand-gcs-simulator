#pragma once
#include <aerocommand/communication/datagram_source.hpp>
#include <aerocommand/telemetry/telemetry.hpp>
#include <chrono>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <thread>

namespace aerocommand::application {
using ReceiptClock = std::chrono::steady_clock;
enum class TelemetryFreshness : std::uint8_t { Waiting, Live, Stale, Stopped };
struct TelemetrySnapshot {
    std::optional<telemetry::TelemetryPacketV1> packet;
    std::optional<ReceiptClock::time_point> received_at;
    TelemetryFreshness freshness{TelemetryFreshness::Waiting};
    std::uint64_t valid_packets{};
    std::uint64_t invalid_packets{};
    std::string error;
};

// Arrival order is authoritative; invalid input never replaces a valid packet or its receipt time.
class LiveTelemetryState final {
  public:
    explicit LiveTelemetryState(std::chrono::milliseconds stale_after = std::chrono::seconds{1});
    void ingest(std::span<const std::uint8_t> bytes, ReceiptClock::time_point received_at);
    void record_invalid();
    void stop(std::string error = {});
    // A time sampled before the latest receipt is treated as zero age (Live).
    [[nodiscard]] TelemetrySnapshot snapshot(ReceiptClock::time_point now) const;

  private:
    std::chrono::milliseconds stale_after_;
    mutable std::mutex mutex_;
    TelemetrySnapshot state_;
    bool stopped_{};
};

// Construction starts one worker; stop is idempotent, and restart is not supported.
// Lifecycle calls belong to the owner thread. Snapshot reads may run concurrently.
class LiveTelemetryService final {
  public:
    explicit LiveTelemetryService(std::unique_ptr<communication::DatagramSource> source,
                                  std::chrono::milliseconds stale_after = std::chrono::seconds{1});
    ~LiveTelemetryService();
    LiveTelemetryService(const LiveTelemetryService &) = delete;
    LiveTelemetryService &operator=(const LiveTelemetryService &) = delete;
    void stop();
    [[nodiscard]] TelemetrySnapshot
    snapshot(ReceiptClock::time_point now = ReceiptClock::now()) const;

  private:
    void receive_loop(const std::stop_token &stop);
    std::unique_ptr<communication::DatagramSource> source_;
    LiveTelemetryState state_;
    // Last member: worker must join before the source/state are destroyed.
    std::jthread worker_;
};
} // namespace aerocommand::application
