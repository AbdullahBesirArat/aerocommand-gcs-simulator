#include <aerocommand/application/live_telemetry.hpp>
#include <stdexcept>
#include <utility>

namespace aerocommand::application {
LiveTelemetryState::LiveTelemetryState(std::chrono::milliseconds stale_after)
    : stale_after_{stale_after} {
    if (stale_after.count() <= 0) {
        throw std::invalid_argument{"Stale threshold must be positive"};
    }
}
void LiveTelemetryState::ingest(std::span<const std::uint8_t> bytes,
                                ReceiptClock::time_point received_at) {
    telemetry::TelemetryPacketV1 packet;
    try {
        packet = telemetry::decode(bytes);
    } catch (const std::invalid_argument &) {
        record_invalid();
        return;
    }
    const std::lock_guard lock{mutex_};
    if (stopped_) {
        return;
    }
    state_.packet = packet;
    state_.received_at = received_at;
    ++state_.valid_packets;
}
void LiveTelemetryState::record_invalid() {
    const std::lock_guard lock{mutex_};
    if (!stopped_) {
        ++state_.invalid_packets;
    }
}
void LiveTelemetryState::stop(std::string error) {
    const std::lock_guard lock{mutex_};
    stopped_ = true;
    if (!error.empty()) {
        state_.error = std::move(error);
    }
}
TelemetrySnapshot LiveTelemetryState::snapshot(ReceiptClock::time_point now) const {
    const std::lock_guard lock{mutex_};
    auto result = state_;
    result.freshness = stopped_                                ? TelemetryFreshness::Stopped
                       : !result.packet || !result.received_at ? TelemetryFreshness::Waiting
                       : now < *result.received_at             ? TelemetryFreshness::Live
                       : std::chrono::duration_cast<std::chrono::milliseconds>(
                             now - *result.received_at) >= stale_after_
                           ? TelemetryFreshness::Stale
                           : TelemetryFreshness::Live;
    return result;
}
LiveTelemetryService::LiveTelemetryService(std::unique_ptr<communication::DatagramSource> source,
                                           std::chrono::milliseconds stale_after)
    : source_{std::move(source)}, state_{stale_after} {
    if (!source_) {
        throw std::invalid_argument{"Telemetry service requires a datagram source"};
    }
    worker_ = std::jthread{[this](const std::stop_token &token) { receive_loop(token); }};
}
LiveTelemetryService::~LiveTelemetryService() {
    stop();
}
void LiveTelemetryService::stop() {
    if (worker_.joinable()) {
        worker_.request_stop();
        worker_.join();
    }
    state_.stop();
}
TelemetrySnapshot LiveTelemetryService::snapshot(ReceiptClock::time_point now) const {
    return state_.snapshot(now);
}
void LiveTelemetryService::receive_loop(const std::stop_token &stop) {
    try {
        while (!stop.stop_requested()) {
            try {
                const auto bytes =
                    source_->receive(telemetry::packet_size, std::chrono::milliseconds{100});
                if (!stop.stop_requested()) {
                    state_.ingest(bytes, ReceiptClock::now());
                }
            } catch (const communication::ReceiveTimeout &) {
                // Expected idle receive; it is not malformed telemetry.
                continue;
            } catch (const std::length_error &) {
                state_.record_invalid();
            }
        }
    } catch (const std::exception &error) {
        state_.stop(error.what());
    } catch (...) {
        state_.stop("Unknown telemetry transport failure");
    }
}
} // namespace aerocommand::application
