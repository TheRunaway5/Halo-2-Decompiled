#pragma once
// Pure domain logic for TU1.5 Havok SEH + flag collector + child cdBody wrapper to 2F4DE0 (303930).
#include <cstdint>

namespace halo2::native_collision_query_wrap_flag_cd_body_2f4de0_disp {

inline constexpr std::uint32_t kSehHandler = 0x37ed88u;
inline constexpr std::uint32_t kCollectorVtable = 0x41ca40u;
inline constexpr std::uint32_t kFrameBytes = 0x1cu;
inline constexpr std::uint32_t kCleanupBytes = 0x38u;
inline constexpr std::uint32_t kTarget = 0x2f4de0u;

namespace collision_query_wrap_flag_cd_body_2f4de0_disp {
enum class Outcome : unsigned {
    dispatched,
};

template<class Port>
Outcome run(Port &port) {
    port.setup_and_dispatch();
    return Outcome::dispatched;
}
} // namespace collision_query_wrap_flag_cd_body_2f4de0_disp

} // namespace halo2::native_collision_query_wrap_flag_cd_body_2f4de0_disp
