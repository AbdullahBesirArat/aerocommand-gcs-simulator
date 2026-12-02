#pragma once

#include <cstdint>
#include <span>

namespace aerocommand::communication {
// A synchronous borrowed byte sink. Implementations must consume bytes before returning.
class DatagramSink {
  public:
    virtual ~DatagramSink() = default;
    virtual void send(std::span<const std::uint8_t> bytes) = 0;
};
} // namespace aerocommand::communication
