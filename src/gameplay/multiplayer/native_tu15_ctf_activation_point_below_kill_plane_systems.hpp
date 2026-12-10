#pragma once
// Pure native logic for CTF scenario kill-plane Z check (0x00165610).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_point_below_kill_plane {

inline constexpr std::uint32_t kScenarioAddr = 0x4ecc20u;
inline constexpr std::uint32_t kZeroFloatConstAddr = 0x46a0e8u;
inline constexpr std::uint32_t kQueryObjectPositionTarget = 0xfce50u;

struct ScenarioKillPlaneBlock {
    std::uint8_t pad0[0x318];
    std::int32_t kill_plane_count;
    std::uint32_t kill_plane_ptr;
};
static_assert(offsetof(ScenarioKillPlaneBlock, kill_plane_count) == 0x318u);
static_assert(offsetof(ScenarioKillPlaneBlock, kill_plane_ptr) == 0x31cu);

struct KillPlaneRecord {
    std::uint32_t pad0;
    std::uint32_t pad1;
    std::uint32_t plane_z_bits;
};
static_assert(offsetof(KillPlaneRecord, plane_z_bits) == 0x8u);

struct PointVec3 {
    std::uint32_t x_bits;
    std::uint32_t y_bits;
    std::uint32_t z_bits;
};
static_assert(offsetof(PointVec3, z_bits) == 0x8u);
static_assert(sizeof(PointVec3) == 0xcu);

namespace ctf_activation_point_below_kill_plane {

enum class Access : unsigned {
    scenario_r,
    plane_count_r,
    plane_ptr_r,
    plane_z_r0,
    zero_const_r,
    plane_z_r1,
    point_z_r,
};

enum class Outcome : unsigned {
    no_kill_plane,
    plane_disabled_or_null,
    above_or_equal,
    below_kill_plane,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control, std::uint32_t object_datum) {
    const std::uint32_t scen = memory.load32(Access::scenario_r, kScenarioAddr);
    const std::uint32_t count = memory.load32(
        Access::plane_count_r, scen + std::uint32_t(offsetof(ScenarioKillPlaneBlock, kill_plane_count)));
    if (!control.alloc_frame_and_test_count(count)) {
        control.finish_no_esi();
        return Outcome::no_kill_plane;
    }
    control.push_esi();
    const std::uint32_t plane_ptr = memory.load32(
        Access::plane_ptr_r, scen + std::uint32_t(offsetof(ScenarioKillPlaneBlock, kill_plane_ptr)));
    const std::uint32_t plane_z0 = memory.load32(
        Access::plane_z_r0, plane_ptr + std::uint32_t(offsetof(KillPlaneRecord, plane_z_bits)));
    const std::uint32_t zero_bits = memory.load32(Access::zero_const_r, kZeroFloatConstAddr);
    if (!control.is_plane_nonzero(plane_z0, zero_bits)) {
        control.finish_false_pop_esi();
        return Outcome::plane_disabled_or_null;
    }
    if (!control.test_object_nonnull(object_datum)) {
        control.finish_false_pop_esi();
        return Outcome::plane_disabled_or_null;
    }
    control.call_query_position(object_datum);
    const std::uint32_t plane_z1 = memory.load32(
        Access::plane_z_r1, plane_ptr + std::uint32_t(offsetof(KillPlaneRecord, plane_z_bits)));
    const std::uint32_t point_z = memory.load32(Access::point_z_r, control.esp() + 0x10u);
    if (!control.is_below_plane(plane_z1, point_z)) {
        control.finish_false_pop_esi();
        return Outcome::above_or_equal;
    }
    control.finish_true_pop_esi();
    return Outcome::below_kill_plane;
}

} // namespace ctf_activation_point_below_kill_plane
} // namespace halo2::native_ctf_activation_point_below_kill_plane
