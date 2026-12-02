#include <aerocommand/application/live_telemetry.hpp>
#include <atomic>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>
#include <condition_variable>
#include <deque>

namespace a = aerocommand::application;
namespace t = aerocommand::telemetry;
namespace c = aerocommand::communication;
using namespace std::chrono_literals;

TEST_CASE("Freshness follows local receipt time with exact threshold and recovery", "[live]") {
    a::LiveTelemetryState state{1s};
    const a::ReceiptClock::time_point now{10s};
    CHECK(state.snapshot(now).freshness == a::TelemetryFreshness::Waiting);
    CHECK(!state.snapshot(now).packet.has_value());
    t::TelemetryPacketV1 packet;
    packet.metadata = {UINT32_MAX, UINT64_MAX};
    state.ingest(t::encode(packet), now);
    CHECK(state.snapshot(now).freshness == a::TelemetryFreshness::Live);
    CHECK(state.snapshot(now + 999ms).freshness == a::TelemetryFreshness::Live);
    CHECK(state.snapshot(now + 1s).freshness == a::TelemetryFreshness::Stale);
    CHECK(state.snapshot(now + 1s).packet == packet);
    packet.metadata = {0, 0};
    packet.altitude_mm = 12345;
    state.ingest(t::encode(packet), now + 2s);
    const auto latest = state.snapshot(now + 2s);
    CHECK(latest.freshness == a::TelemetryFreshness::Live);
    CHECK(latest.packet == packet);
    CHECK(latest.received_at == now + 2s);
    CHECK(latest.valid_packets == 2);
    CHECK(latest.invalid_packets == 0);
}

TEST_CASE("Invalid telemetry preserves latest values and does not refresh receipt time", "[live]") {
    a::LiveTelemetryState state;
    const a::ReceiptClock::time_point now{10s};
    const auto good = t::encode(t::TelemetryPacketV1{});
    state.ingest(good, now);
    auto crc_bad = good;
    crc_bad[64] ^= 1;
    state.ingest(crc_bad, now + 800ms);
    state.ingest(std::span{good}.first(20), now + 1100ms);
    const auto latest = state.snapshot(now + 1100ms);
    CHECK(latest.packet == t::TelemetryPacketV1{});
    CHECK(latest.received_at == now);
    CHECK(latest.valid_packets == 1);
    CHECK(latest.invalid_packets == 2);
    CHECK(latest.freshness == a::TelemetryFreshness::Stale);
    state.ingest(good, now + 2s);
    CHECK(state.snapshot(now + 2s).valid_packets == 2);
    CHECK(state.snapshot(now + 2s).freshness == a::TelemetryFreshness::Live);
}

TEST_CASE("Snapshot times before a valid receipt have zero effective age", "[live]") {
    a::LiveTelemetryState state;
    const a::ReceiptClock::time_point receipt{10s};
    state.ingest(t::encode(t::TelemetryPacketV1{}), receipt);
    CHECK(state.snapshot(receipt - 1ns).freshness == a::TelemetryFreshness::Live);
    CHECK(state.snapshot(a::ReceiptClock::time_point::min()).freshness ==
          a::TelemetryFreshness::Live);
    CHECK(state.snapshot(receipt).freshness == a::TelemetryFreshness::Live);
    CHECK(state.snapshot(receipt + 1s).freshness == a::TelemetryFreshness::Stale);
    CHECK(state.snapshot(receipt - 1s).received_at == receipt);
    // Comparing in milliseconds avoids converting a very large valid threshold to clock ticks.
    a::LiveTelemetryState long_threshold{std::chrono::milliseconds::max()};
    long_threshold.ingest(t::encode(t::TelemetryPacketV1{}), receipt);
    CHECK(long_threshold.snapshot(receipt + 1s).freshness == a::TelemetryFreshness::Live);
}

TEST_CASE("Later arrival replaces higher sequence without ordering or deduplication", "[live]") {
    a::LiveTelemetryState state;
    const a::ReceiptClock::time_point receipt{10s};
    t::TelemetryPacketV1 packet;
    packet.metadata = {100, 1000000};
    packet.altitude_mm = 10000;
    state.ingest(t::encode(packet), receipt);
    packet.metadata = {99, 900000};
    packet.altitude_mm = 20000;
    state.ingest(t::encode(packet), receipt + 100ms);
    auto latest = state.snapshot(receipt + 100ms);
    CHECK(latest.packet == packet);
    CHECK(latest.received_at == receipt + 100ms);
    CHECK(latest.valid_packets == 2);
    state.ingest(t::encode(packet), receipt + 200ms);
    latest = state.snapshot(receipt + 200ms);
    CHECK(latest.packet == packet);
    CHECK(latest.received_at == receipt + 200ms);
    CHECK(latest.valid_packets == 3);
}

TEST_CASE("Concurrent snapshot reads preserve correlated packet fields and counters", "[live]") {
    a::LiveTelemetryState state;
    std::atomic_bool finished{false};
    std::jthread publisher{[&] {
        for (std::uint32_t i = 0; i < 1000; ++i) {
            t::TelemetryPacketV1 packet;
            packet.aircraft_id = i + 1;
            packet.metadata.sequence = i;
            packet.altitude_mm = static_cast<std::int32_t>(i);
            packet.battery_permille = static_cast<std::uint16_t>(i);
            state.ingest(t::encode(packet),
                         a::ReceiptClock::time_point{std::chrono::milliseconds{i}});
        }
        finished.store(true);
    }};
    do {
        const auto snapshot = state.snapshot(a::ReceiptClock::time_point{});
        if (snapshot.packet) {
            const auto &p = *snapshot.packet;
            CHECK(p.aircraft_id == p.metadata.sequence + 1);
            CHECK(p.altitude_mm == static_cast<std::int32_t>(p.metadata.sequence));
            CHECK(p.battery_permille == p.metadata.sequence);
            CHECK(snapshot.valid_packets == p.aircraft_id);
            CHECK(snapshot.received_at ==
                  a::ReceiptClock::time_point{std::chrono::milliseconds{p.metadata.sequence}});
            CHECK(snapshot.invalid_packets == 0);
        }
        std::this_thread::yield();
    } while (!finished.load());
    publisher.join();
    CHECK(state.snapshot(a::ReceiptClock::time_point{}).valid_packets == 1000);
}

TEST_CASE("Stopped state preserves last valid telemetry and rejects further ingestion", "[live]") {
    a::LiveTelemetryState state;
    const auto now = a::ReceiptClock::time_point{};
    state.ingest(t::encode(t::TelemetryPacketV1{}), now);
    state.stop("transport failed");
    state.stop();
    state.ingest(t::encode(t::TelemetryPacketV1{}), now);
    state.record_invalid();
    CHECK(state.snapshot(now).freshness == a::TelemetryFreshness::Stopped);
    CHECK(state.snapshot(now).error == "transport failed");
    CHECK(state.snapshot(now).valid_packets == 1);
    CHECK(state.snapshot(now).invalid_packets == 0);
    CHECK_THROWS_AS(a::LiveTelemetryState{0ms}, std::invalid_argument);
    CHECK_THROWS_AS(a::LiveTelemetryState{-1ms}, std::invalid_argument);
    CHECK_THROWS_AS(a::LiveTelemetryService{nullptr}, std::invalid_argument);
}

namespace {
struct Probe {
    std::mutex mutex;
    std::condition_variable changed;
    std::deque<std::vector<std::uint8_t>> queue;
    bool fail{};
    bool active{};
    bool destroyed{};
    unsigned calls{};
    unsigned timeouts{};
};
class Source final : public c::DatagramSource {
  public:
    explicit Source(Probe &probe) : probe_{probe} {}
    ~Source() override {
        const std::lock_guard lock{probe_.mutex};
        probe_.destroyed = true;
    }
    std::vector<std::uint8_t> receive(std::size_t capacity,
                                      std::chrono::milliseconds timeout) override {
        std::unique_lock lock{probe_.mutex};
        ++probe_.calls;
        probe_.active = true;
        probe_.changed.notify_all();
        const bool ready = probe_.changed.wait_for(
            lock, timeout, [&] { return !probe_.queue.empty() || probe_.fail; });
        probe_.active = false;
        if (probe_.fail) {
            throw std::runtime_error{"injected transport failure"};
        }
        if (!ready) {
            ++probe_.timeouts;
            throw c::ReceiveTimeout{};
        }
        auto result = std::move(probe_.queue.front());
        probe_.queue.pop_front();
        if (result.size() > capacity) {
            throw std::length_error{"oversized"};
        }
        return result;
    }

  private:
    Probe &probe_;
};
template <typename Predicate> bool await(Probe &probe, Predicate predicate) {
    std::unique_lock lock{probe.mutex};
    return probe.changed.wait_for(lock, 2s, predicate);
}
void enqueue(Probe &probe, std::vector<std::uint8_t> bytes) {
    const std::lock_guard lock{probe.mutex};
    probe.queue.push_back(std::move(bytes));
    probe.changed.notify_all();
}
} // namespace

TEST_CASE("Worker survives timeouts malformed CRC and oversized input then accepts telemetry",
          "[live][worker]") {
    Probe probe;
    a::LiveTelemetryService service{std::make_unique<Source>(probe)};
    REQUIRE(await(probe, [&] { return probe.timeouts > 0; }));
    CHECK(service.snapshot().invalid_packets == 0);
    auto good = t::encode(t::TelemetryPacketV1{});
    auto bad = good;
    bad[64] ^= 1;
    enqueue(probe, {bad.begin(), bad.end()});
    enqueue(probe, std::vector<std::uint8_t>(70));
    enqueue(probe, {good.begin(), good.end()});
    REQUIRE(await(probe, [&] { return service.snapshot().valid_packets == 1; }));
    CHECK(service.snapshot().invalid_packets == 2);
    CHECK(service.snapshot().packet == t::TelemetryPacketV1{});
    const auto first = service.snapshot();
    unsigned timeouts_before{};
    {
        const std::lock_guard lock{probe.mutex};
        timeouts_before = probe.timeouts;
    }
    REQUIRE(await(probe, [&] { return probe.timeouts >= timeouts_before + 2; }));
    CHECK(service.snapshot().received_at == first.received_at);
    CHECK(service.snapshot().valid_packets == 1);
    CHECK(service.snapshot().invalid_packets == 2);
    CHECK(service.snapshot().error.empty());
    if (first.received_at) {
        CHECK(service.snapshot(*first.received_at + 1s).freshness == a::TelemetryFreshness::Stale);
    } else {
        FAIL("Valid packet has no receipt time");
    }
    enqueue(probe, {good.begin(), good.end()});
    REQUIRE(await(probe, [&] { return service.snapshot().valid_packets == 2; }));
    CHECK(service.snapshot().freshness == a::TelemetryFreshness::Live);
    service.stop();
    service.stop();
    CHECK(service.snapshot().freshness == a::TelemetryFreshness::Stopped);
}

TEST_CASE("Fatal worker failures are observable and stop processing", "[live][worker]") {
    Probe probe;
    probe.fail = true;
    a::LiveTelemetryService service{std::make_unique<Source>(probe)};
    // Awaiting a state predicate is bounded; no sleep is used to guess worker progress.
    REQUIRE(await(probe,
                  [&] { return service.snapshot().freshness == a::TelemetryFreshness::Stopped; }));
    CHECK(service.snapshot().error == "injected transport failure");
    CHECK(service.snapshot().invalid_packets == 0);
    service.stop();
}

TEST_CASE("Destruction joins a bounded blocked worker before destroying its source",
          "[live][worker]") {
    for (int iteration = 0; iteration < 4; ++iteration) {
        Probe probe;
        const auto begin = a::ReceiptClock::now();
        {
            a::LiveTelemetryService service{std::make_unique<Source>(probe)};
            REQUIRE(await(probe, [&] { return probe.active; }));
        }
        CHECK(a::ReceiptClock::now() - begin < 2s);
        const std::lock_guard lock{probe.mutex};
        CHECK(probe.destroyed);
        CHECK(!probe.active);
        CHECK(probe.calls >= 1);
    }
}
