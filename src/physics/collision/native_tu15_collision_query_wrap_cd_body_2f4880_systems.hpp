#pragma once
// Pure domain logic for TU1.5 Havok SEH + collector + child cdBody wrapper to 2F4880 (303E20).
#include <cstdint>

namespace halo2::native_collision_query_wrap_cd_body_2f4880 {

inline constexpr std::uint32_t kSehHandler = 0x37eda8u;
inline constexpr std::uint32_t kCollectorVtable = 0x41ca30u;
inline constexpr std::uint32_t kEarlyOutFltMax = 0x7f7fffffu;
inline constexpr std::uint32_t kFrameBytes = 0x1cu;
inline constexpr std::uint32_t kCleanupBytes = 0x28u;
inline constexpr std::uint32_t kTarget = 0x2f4880u;

namespace collision_query_wrap_cd_body_2f4880 {
enum class Outcome : unsigned {
    dispatched,
};

template<class Port>
Outcome run(Port &port) {
    port.setup_and_dispatch();
    return Outcome::dispatched;
}
} // namespace collision_query_wrap_cd_body_2f4880

} // namespace halo2::native_collision_query_wrap_cd_body_2f4880
