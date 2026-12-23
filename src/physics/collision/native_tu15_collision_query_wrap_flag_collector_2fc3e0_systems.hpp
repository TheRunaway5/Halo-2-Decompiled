#pragma once
// Pure domain logic for TU1.5 Havok SEH + hkFlagCdBodyPairCollector wrapper (2FC5D0).
// Sets up a stack SEH frame and flag collector (vtable 0x41CA40, hit=0), invokes 2FC3E0,
// and restores the SEH frame.
#include <cstdint>

namespace halo2::native_collision_query_wrap_flag_collector_2fc3e0 {

inline constexpr std::uint32_t kSehHandler = 0x37eb48u;
inline constexpr std::uint32_t kCollectorVtable = 0x41ca40u;
inline constexpr std::uint32_t kFrameBytes = 0xcu;
inline constexpr std::uint32_t kCleanupBytes = 0x28u;
inline constexpr std::uint32_t kTarget = 0x2fc3e0u;

namespace collision_query_wrap_flag_collector_2fc3e0 {
enum class Outcome : unsigned {
    dispatched,
};

template<class Port>
Outcome run(Port &port) {
    port.setup_flag_collector_and_dispatch();
    return Outcome::dispatched;
}
} // namespace collision_query_wrap_flag_collector_2fc3e0

} // namespace halo2::native_collision_query_wrap_flag_collector_2fc3e0
