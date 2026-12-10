#pragma once
#include "gameplay/objects/native_tu15_object_body_raw_frame.hpp"

namespace halo2::native_vehicle_object_lookup_owner_detail {
inline std::uint64_t&activity(){thread_local std::uint64_t value{};return value;}
// The raw view preserves arbitrary callbacks and source provider side effects;
// it introduces no floating-point admission or observer capability contract.
template<class State>void run(State &s) {
    ++activity();
    native_object_body_detail::run_raw_frame(s);
}
} // namespace halo2::native_vehicle_object_lookup_owner_detail
