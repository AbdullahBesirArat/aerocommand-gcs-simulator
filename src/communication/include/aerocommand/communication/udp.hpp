#pragma once

#include <aerocommand/communication/datagram_sink.hpp>
#include <aerocommand/communication/datagram_source.hpp>

#include <chrono>
#include <memory>
#include <string>
#include <vector>

namespace aerocommand::communication {
// IPv4, synchronous, single-caller objects. No telemetry knowledge or global runtime owner.
class UdpSender final : public DatagramSink {
  public:
    UdpSender(const std::string &host, std::uint16_t port);
    ~UdpSender() override;
    UdpSender(const UdpSender &) = delete;
    UdpSender &operator=(const UdpSender &) = delete;
    [[nodiscard]] bool destination_is_loopback() const;
    void send(std::span<const std::uint8_t> bytes) override;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
class UdpReceiver final : public DatagramSource {
  public:
    // Numeric IPv4 bind address; port 0 asks the OS for an ephemeral port.
    UdpReceiver(const std::string &address, std::uint16_t port);
    ~UdpReceiver() override;
    UdpReceiver(const UdpReceiver &) = delete;
    UdpReceiver &operator=(const UdpReceiver &) = delete;
    [[nodiscard]] std::uint16_t local_port() const;
    // Timeout 0..60s, capacity 1..65507. Oversize datagrams are consumed and rejected.
    // Throws ReceiveTimeout on idle receive, runtime_error on socket failure,
    // and length_error on oversized input.
    [[nodiscard]] std::vector<std::uint8_t> receive(std::size_t capacity,
                                                    std::chrono::milliseconds timeout) override;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
} // namespace aerocommand::communication
