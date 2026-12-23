#pragma once
#include "physics/vehicles/native_tu15_vehicle_flight_control.hpp"

namespace halo2::native_vehicle_flight {
template<Word Entry>
Word run(MotionState &s, std::span<const Word> sites, Route route) {
    Control frame{s, sites, route, Entry == 0x1436d0 ? 0x1390u : 0xf20u};
    if (!frame.admit()) return ~0u;
    try {
        if constexpr (Entry == 0xf29c0) frame.limit_acceleration();
        else if constexpr (Entry == 0xf5890) frame.maneuver_weight();
        else if constexpr (Entry == 0xf5ae0) frame.maneuver_basis();
        else if constexpr (Entry == 0xf5e40) frame.update();
        else if constexpr (Entry == 0x1436d0) frame.quaternion();
        else static_assert(Entry == 0, "Unknown TU1.5 flight operation");
    } catch (const Resume &resume) {
        return resume.pc;
    }
    return 0;
}
} // namespace halo2::native_vehicle_flight
