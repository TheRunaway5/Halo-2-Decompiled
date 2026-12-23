#pragma once
// Pure domain logic for TU1.5 Havok linear-cast body-swap wrapper to 2F4690 (303A30).
// Negates the linear-cast displacement vector, wraps castCollector (and optional
// startCollector) in hkSwappedCdPointCollector(0x41CA38), builds a child hkCdBody,
// and calls 2F4690(__cdecl).
#include <cstdint>

namespace halo2::native_collision_query_linear_cast_swap_wrapper_2f4690 {

namespace globals {
inline constexpr std::uint32_t kNegateMask = 0x461960u;
} // namespace globals

inline constexpr std::uint32_t kSehHandler = 0x37edd0u;
inline constexpr std::uint32_t kFrameBytes = 0xa4u;
inline constexpr std::uint32_t kSwappedCollectorVtable = 0x41ca38u;
inline constexpr std::uint32_t kEarlyOutFltMax = 0x7f7fffffu;
inline constexpr std::uint32_t kTarget = 0x2f4690u;

namespace collision_query_linear_cast_swap_wrapper_2f4690 {
enum class Outcome : unsigned {
    with_start_collector,
    without_start_collector,
};

template<class Port>
Outcome run(Port &port) {
    const bool has_start = port.prologue_and_setup_input();
    if (has_start) {
        port.prepare_with_start_collector();
    } else {
        port.prepare_without_start_collector();
    }
    port.invoke_and_epilogue();
    return has_start ? Outcome::with_start_collector : Outcome::without_start_collector;
}
} // namespace collision_query_linear_cast_swap_wrapper_2f4690

} // namespace halo2::native_collision_query_linear_cast_swap_wrapper_2f4690
