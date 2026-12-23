#pragma once
// Pure domain logic for TU1.5 Havok child cdBody wrapper dispatch to 2F3260 (303EA0).
// Extracts the child shape from a parent hkCdBody, builds a local 16-byte hkCdBody
// on the stack, and invokes 2F3260(bodyB, &localBodyA, collector).
#include <cstdint>

namespace halo2::native_collision_query_dispatch_cd_body_2f3260 {

inline constexpr std::uint32_t kFrameBytes = 0x10u;
inline constexpr std::uint32_t kChildCastTarget = 0x2f3260u;

namespace collision_query_dispatch_cd_body_2f3260 {
enum class Outcome : unsigned {
    dispatched,
};

template<class Port>
Outcome run(Port &port) {
    port.build_child_cd_body_and_invoke();
    return Outcome::dispatched;
}
} // namespace collision_query_dispatch_cd_body_2f3260

} // namespace halo2::native_collision_query_dispatch_cd_body_2f3260
