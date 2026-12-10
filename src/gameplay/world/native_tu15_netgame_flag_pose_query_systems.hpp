#pragma once
// Native TU1.5 scenario netgame flag position/facing query (11EF30).
// Pure logic: resolves scenario->netgame_flags[index] (stride 0x20) and
// optionally writes its 3D position to ECX and yaw facing to EDX.
#include <cstddef>
#include <cstdint>

namespace halo2::native_netgame_flag_pose_query {

inline constexpr std::uint32_t scenario_ptr_global = 0x4ecc20u;
inline constexpr std::uint32_t netgame_flag_stride_shift = 5u;

struct ScenarioHeader {
    std::uint8_t reserved[0x11c];
    std::uint32_t netgame_flags_ptr;
};
static_assert(offsetof(ScenarioHeader, netgame_flags_ptr) == 0x11cu);

struct NetgameFlag {
    std::uint32_t pos_x_bits;
    std::uint32_t pos_y_bits;
    std::uint32_t pos_z_bits;
    std::uint32_t facing_bits;
    std::uint8_t reserved[0x10];
};
static_assert(sizeof(NetgameFlag) == 0x20u);
static_assert(offsetof(NetgameFlag, pos_x_bits) == 0x0u);
static_assert(offsetof(NetgameFlag, pos_y_bits) == 0x4u);
static_assert(offsetof(NetgameFlag, pos_z_bits) == 0x8u);
static_assert(offsetof(NetgameFlag, facing_bits) == 0xcu);

namespace netgame_flag_pose_query {

enum class Access : unsigned {
    scenario_ptr_read,
    flags_ptr_read,
    pos_x_read,
    pos_x_write,
    pos_y_read,
    pos_y_write,
    pos_z_read,
    pos_z_write,
    facing_read,
    facing_write,
};

enum class Outcome : unsigned {
    neither,
    position_only,
    facing_only,
    position_and_facing,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    frame.push_esi();
    const std::uint32_t scenario = memory.load32(scenario_ptr_read, scenario_ptr_global);
    frame.push_edi();
    const std::uint32_t flags = memory.load32(flags_ptr_read, scenario + offsetof(ScenarioHeader, netgame_flags_ptr));
    const std::uint32_t flag_ptr = frame.compute_flag_ptr(flags, netgame_flag_stride_shift);

    const bool write_pos = frame.test_pos_ptr();
    if (write_pos) {
        const std::uint32_t dst = frame.ecx_val();
        frame.set_esi(flag_ptr);
        const std::uint32_t x = memory.load32(pos_x_read, flag_ptr + offsetof(NetgameFlag, pos_x_bits));
        memory.store32(pos_x_write, dst + 0u, x);
        const std::uint32_t y = memory.load32(pos_y_read, flag_ptr + offsetof(NetgameFlag, pos_y_bits));
        memory.store32(pos_y_write, dst + 4u, y);
        const std::uint32_t z = memory.load32(pos_z_read, flag_ptr + offsetof(NetgameFlag, pos_z_bits));
        memory.store32(pos_z_write, dst + 8u, z);
    }

    const bool write_facing = frame.test_facing_ptr_and_pop();
    if (write_facing) {
        const std::uint32_t facing = memory.load32(facing_read, flag_ptr + offsetof(NetgameFlag, facing_bits));
        memory.store32(facing_write, frame.edx_val(), facing);
    }
    frame.finish();
    if (write_pos && write_facing) return Outcome::position_and_facing;
    if (write_pos) return Outcome::position_only;
    if (write_facing) return Outcome::facing_only;
    return Outcome::neither;
}

} // namespace netgame_flag_pose_query
} // namespace halo2::native_netgame_flag_pose_query
