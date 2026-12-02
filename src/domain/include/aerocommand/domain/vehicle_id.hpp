#pragma once

#include <cstdint>
#include <optional>

namespace aerocommand::domain {

// Internal identity only; wire-protocol identifiers will need explicit mapping.
class VehicleId final {
  public:
    [[nodiscard]] static constexpr std::optional<VehicleId>
    from_value(std::uint32_t value) noexcept {
        if (value == 0) {
            return std::nullopt;
        }
        return VehicleId{value};
    }

    [[nodiscard]] constexpr std::uint32_t value() const noexcept { return value_; }

    friend constexpr bool operator==(VehicleId, VehicleId) noexcept = default;

  private:
    explicit constexpr VehicleId(std::uint32_t value) noexcept : value_{value} {}

    std::uint32_t value_;
};

} // namespace aerocommand::domain
