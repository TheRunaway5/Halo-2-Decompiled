#pragma once
// Pure domain logic for TU1.5 Havok swapped-body closest-points wrapper (2F7480).
// Saves the output contact count, invokes 2F6CA0 with swapped bodyA/bodyB,
// and flips the sign of each newly appended contact normal (stride 0x30, normal at +0x10).
#include <cstdint>

namespace halo2::native_collision_query_transform_swap_and_negate_normals {

namespace globals {
inline constexpr std::uint32_t kNormalNegateMask = 0x461960u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x8u;
inline constexpr std::uint32_t kContactStride = 0x30u;
inline constexpr std::uint32_t kNormalOffset = 0x10u;
inline constexpr std::uint32_t kTarget = 0x2f6ca0u;

namespace collision_query_transform_swap_and_negate_normals {
enum class Outcome : unsigned {
    no_new_contacts,
    negated_contacts,
};

template<class Port>
Outcome run(Port &port) {
    port.prologue_and_invoke();
    if (!port.has_new_contacts()) {
        port.epilogue();
        return Outcome::no_new_contacts;
    }
    port.negate_new_normals();
    port.epilogue();
    return Outcome::negated_contacts;
}
} // namespace collision_query_transform_swap_and_negate_normals

} // namespace halo2::native_collision_query_transform_swap_and_negate_normals
