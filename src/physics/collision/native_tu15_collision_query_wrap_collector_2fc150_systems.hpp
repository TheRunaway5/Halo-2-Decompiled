#pragma once
// Pure domain logic for TU1.5 Havok SEH + hkAllCdPointCollector wrapper (2FC690).
// Sets up a stack SEH frame and a local collector (vtable 0x41CA30, earlyOut FLT_MAX),
// invokes 2FC150, and tears down the SEH frame.
#include <cstdint>

namespace halo2::native_collision_query_wrap_collector_2fc150 {

inline constexpr std::uint32_t kSehHandler = 0x37eb68u;
inline constexpr std::uint32_t kCollectorVtable = 0x41ca30u;
inline constexpr std::uint32_t kEarlyOutFltMax = 0x7f7fffffu;
inline constexpr std::uint32_t kFrameBytes = 0xcu;
inline constexpr std::uint32_t kCleanupBytes = 0x28u;
inline constexpr std::uint32_t kTarget = 0x2fc150u;

namespace collision_query_wrap_collector_2fc150 {
enum class Outcome : unsigned {
    dispatched,
};

template<class Port>
Outcome run(Port &port) {
    port.setup_collector_and_dispatch();
    return Outcome::dispatched;
}
} // namespace collision_query_wrap_collector_2fc150

} // namespace halo2::native_collision_query_wrap_collector_2fc150
