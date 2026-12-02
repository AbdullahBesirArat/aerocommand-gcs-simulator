#pragma once
#include <chrono>
#include <cstdint>
#include <stdexcept>
#include <vector>

namespace aerocommand::communication {
class ReceiveTimeout final : public std::runtime_error {
  public:
    ReceiveTimeout() : std::runtime_error{"UDP receive timeout"} {}
};
// Single-caller bounded receive. Timeout is normal; oversized input throws length_error.
class DatagramSource {
  public:
    virtual ~DatagramSource() = default;
    [[nodiscard]] virtual std::vector<std::uint8_t> receive(std::size_t capacity,
                                                            std::chrono::milliseconds timeout) = 0;
};
} // namespace aerocommand::communication
