#pragma once
#include <cstdint>
#include <stdexcept>

namespace aerocommand::domain {
enum class ValidationErrorCode : std::uint8_t {
    InvalidLatitude,
    InvalidLongitude,
    InvalidAltitude,
    InvalidSpeed,
    InvalidAction,
    InvalidMissionName,
    DuplicateWaypointId,
    WaypointLimitReached,
    WaypointNotFound,
    InvalidMove
};
// Expected invalid input, retaining compatibility with existing invalid_argument callers.
class ValidationError final : public std::invalid_argument {
  public:
    ValidationError(ValidationErrorCode code, const char *message)
        : std::invalid_argument{message}, code_{code} {}
    [[nodiscard]] ValidationErrorCode code() const noexcept { return code_; }

  private:
    ValidationErrorCode code_;
};
} // namespace aerocommand::domain
