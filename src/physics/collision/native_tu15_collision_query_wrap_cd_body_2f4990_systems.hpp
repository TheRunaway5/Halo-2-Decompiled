#pragma once
// Pure domain logic for TU1.5 Havok SEH + collector + child cdBody wrapper to 2F4990 (3039B0).
#include <cstdint>

namespace halo2::native_collision_query_wrap_cd_body_2f4990 {

inline constexpr std::uint32_t kSehHandler = 0x37eda8u;
inline constexpr std::uint32_t kCollectorVtable = 0x41ca30u;
inline constexpr std::uint32_t kEarlyOutFltMax = 0x7f7fffffu;
inline constexpr std::uint32_t kFrameBytes = 0x1cu;
inline constexpr std::uint32_t kCleanupBytes = 0x38u;
inline constexpr std::uint32_t kTarget = 0x2f4990u;

namespace collision_query_wrap_cd_body_2f4990 {
enum class Outcome : unsigned {
    dispatched,
};

template<class Port>
Outcome run(Port &port) {
    port.setup_and_dispatch();
    return Outcome::dispatched;
}
} // namespace collision_query_wrap_cd_body_2f4990

} // namespace halo2::native_collision_query_wrap_cd_body_2f4990
