#pragma once

#include <aerocommand/domain/aircraft_state.hpp>

#include <chrono>

namespace aerocommand::domain {

class DemoFlight final {
  public:
    static constexpr std::chrono::milliseconds timestep{100};
    static constexpr std::chrono::seconds duration{95};

    DemoFlight(VehicleId id, GeoPosition origin);
    // Advances exactly one 100 ms interval. Completed flights remain unchanged.
    void step();
    [[nodiscard]] const AircraftState &state() const noexcept { return state_; }
    [[nodiscard]] std::chrono::milliseconds elapsed() const noexcept { return elapsed_; }
    [[nodiscard]] bool completed() const noexcept { return elapsed_ == duration; }

  private:
    GeoPosition origin_;
    AircraftState state_;
    std::chrono::milliseconds elapsed_{0};
};

} // namespace aerocommand::domain
