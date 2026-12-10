#pragma once
// Native TU1.5 particle swarm nearest-neighbor lookup (2C33A0).
// Computes the query particle's velocity magnitude (normalizing if nonzero) and
// scans the swarm's linked particle list in datum table 0x52D714 to find the
// closest distinct particle by squared 3D position distance.
#include <cstddef>
#include <cstdint>

namespace halo2::native_particle_swarm_find_nearest_neighbor {

inline constexpr std::uint32_t kParticleTablePtrAddr = 0x52d714u;
inline constexpr std::uint32_t kStackFrameSize = 0x14u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kHandleIndexMask = 0xffffu;
inline constexpr std::uint32_t kParticleStrideShift = 0x6u; // 64 bytes

struct ParticleDatumTable {
    std::byte pad0[0x44];
    std::uint32_t data_ptr;
};
static_assert(offsetof(ParticleDatumTable, data_ptr) == 0x44u);

struct SwarmParticle {
    std::uint32_t salt_and_flags;
    std::uint32_t next_handle;
    std::byte pad0[0x14];
    float pos_x;
    float pos_y;
    float pos_z;
    float vel_x;
    float vel_y;
    float vel_z;
};
static_assert(offsetof(SwarmParticle, next_handle) == 0x4u);
static_assert(offsetof(SwarmParticle, pos_x) == 0x1cu);
static_assert(offsetof(SwarmParticle, pos_y) == 0x20u);
static_assert(offsetof(SwarmParticle, pos_z) == 0x24u);
static_assert(offsetof(SwarmParticle, vel_x) == 0x28u);
static_assert(offsetof(SwarmParticle, vel_y) == 0x2cu);
static_assert(offsetof(SwarmParticle, vel_z) == 0x30u);

struct particle_swarm_find_nearest_neighbor {
    enum class Access : unsigned {
        vel_x_read,
        local_vel_x_write,
        vel_y_read,
        vel_z_read,
        local_vel_y_write,
        local_vel_y_read,
        local_vel_z_write,
        local_vel_z_read,
        local_vel_x_read,
        local_speed_sq_write,
        local_speed_sq_read,
        local_rsqrt_write,
        particle_table_ptr_read,
        particle_data_ptr_read,
        next_handle_read,
        self_pos_y_read,
        other_pos_y_read,
        self_pos_x_read,
        other_pos_x_read,
        self_pos_z_read,
        other_pos_z_read,
    };

    enum class Outcome : unsigned {
        empty_list_zero_vel,
        empty_list_nonzero_vel,
        only_self_in_list,
        found_nearest_neighbor,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        const std::uint32_t self = abi.edx_val();
        const std::uint32_t vel_ptr = abi.prologue_and_vel_ptr(kStackFrameSize, offsetof(SwarmParticle, vel_x));
        const std::uint32_t vx = memory.load32(Access::vel_x_read, vel_ptr + 0x0u);
        memory.store32(Access::local_vel_x_write, abi.esp_val() + 0x10u, vx);
        const std::uint32_t vy = memory.load32(Access::vel_y_read, vel_ptr + 0x4u);
        const std::uint32_t vz = memory.load32(Access::vel_z_read, vel_ptr + 0x8u);
        memory.store32(Access::local_vel_y_write, abi.esp_val() + 0x14u, vy);
        const std::uint32_t ly = memory.load32(Access::local_vel_y_read, abi.esp_val() + 0x14u);
        memory.store32(Access::local_vel_z_write, abi.esp_val() + 0x18u, vz);
        const std::uint32_t lz = memory.load32(Access::local_vel_z_read, abi.esp_val() + 0x18u);
        abi.square_yz_start(ly, lz);
        const std::uint32_t lx = memory.load32(Access::local_vel_x_read, abi.esp_val() + 0x10u);
        const bool nonzero_vel = abi.finish_vel_len_sq_and_test(lx);
        if (nonzero_vel) {
            memory.store32(Access::local_speed_sq_write, abi.esp_val() + 0x8u, abi.xmm0_bits());
            const std::uint32_t lsq = memory.load32(Access::local_speed_sq_read, abi.esp_val() + 0x8u);
            const std::uint32_t inv = abi.compute_rsqrt_into_xmm0(lsq);
            memory.store32(Access::local_rsqrt_write, abi.esp_val() + 0xcu, inv);
        }

        std::uint32_t cur_handle = abi.ecx_val();
        if (abi.is_invalid_handle(cur_handle, kInvalidHandle)) {
            abi.finish(kStackFrameSize);
            return nonzero_vel ? Outcome::empty_list_nonzero_vel : Outcome::empty_list_zero_vel;
        }
        const std::uint32_t ptbl = memory.load32(Access::particle_table_ptr_read, kParticleTablePtrAddr);
        const std::uint32_t pdata = memory.load32(Access::particle_data_ptr_read, ptbl + offsetof(ParticleDatumTable, data_ptr));

        bool found_other = false;
        for (;;) {
            const std::uint32_t off = abi.compute_node_offset(cur_handle, kHandleIndexMask, kParticleStrideShift);
            cur_handle = memory.load32(Access::next_handle_read, off + pdata + offsetof(SwarmParticle, next_handle));
            const std::uint32_t node = abi.add_node_ptr(off, pdata);
            if (!abi.is_same_ptr(node, self)) {
                const std::uint32_t sy = memory.load32(Access::self_pos_y_read, self + offsetof(SwarmParticle, pos_y));
                const std::uint32_t ny = memory.load32(Access::other_pos_y_read, node + offsetof(SwarmParticle, pos_y));
                abi.sub_y_to_xmm2(sy, ny);
                const std::uint32_t sx = memory.load32(Access::self_pos_x_read, self + offsetof(SwarmParticle, pos_x));
                const std::uint32_t nx = memory.load32(Access::other_pos_x_read, node + offsetof(SwarmParticle, pos_x));
                abi.sub_x_to_xmm1(sx, nx);
                const std::uint32_t sz = memory.load32(Access::self_pos_z_read, self + offsetof(SwarmParticle, pos_z));
                const std::uint32_t nz = memory.load32(Access::other_pos_z_read, node + offsetof(SwarmParticle, pos_z));
                abi.sub_z_and_update_best(sz, nz, node);
                found_other = true;
            }
            if (abi.is_invalid_handle(cur_handle, kInvalidHandle)) break;
        }
        abi.finish(kStackFrameSize);
        return found_other ? Outcome::found_nearest_neighbor : Outcome::only_self_in_list;
    }
};

} // namespace halo2::native_particle_swarm_find_nearest_neighbor
