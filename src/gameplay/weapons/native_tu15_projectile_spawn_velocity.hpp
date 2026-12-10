#pragma once

#include "gameplay/weapons/native_tu15_projectile_abi.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_projectile_spawn_velocity {
namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;
using native_world_leaves_detail::ordered_add_ss;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
    decltype(WorldState::xmm) &xmm = state.xmm;

    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    std::uint32_t slot(unsigned offset) const { return gp[4] + offset; }
    __m128 scalar(std::uint32_t pc, std::uint32_t address) { return _mm_set_ss(f(read(pc, address))); }
    __m128 local(std::uint32_t pc, unsigned offset) { return scalar(pc, slot(offset)); }
    void publish(std::uint32_t pc, unsigned offset, unsigned lane) {
        at(pc);
        w(state.memory, state.observe, pc, slot(offset), 4, u(_mm_cvtss_f32(xmm[lane])));
    }

    // Add the component of the inherited velocity perpendicular to the
    // launch direction. Keep the original lane and store sequence.
    void add_perpendicular_velocity() {
        xmm[6] = local(0x10a198u, 0x12cu);
        xmm[2] = local(0x10a1a1u, 0xf4u);
        at(0x10a1aau); xmm[1] = xmm[2];
        at(0x10a1adu); xmm[1] = ordered_mul_ss(xmm[1], xmm[4]);
        at(0x10a1b1u); xmm[0] = xmm[6];
        xmm[0] = ordered_mul_ss(xmm[0], local(0x10a1b4u, 0xecu));
        at(0x10a1bdu); xmm[0] = ordered_add_ss(xmm[0], xmm[1]);
        xmm[1] = local(0x10a1c1u, 0xf0u);
        at(0x10a1cau); xmm[5] = xmm[1];
        at(0x10a1cdu); xmm[5] = ordered_mul_ss(xmm[5], xmm[3]);
        at(0x10a1d1u); xmm[0] = ordered_add_ss(xmm[0], xmm[5]);
        at(0x10a1d5u); xmm[5] = xmm[0];
        at(0x10a1d8u); xmm[5] = ordered_mul_ss(xmm[5], xmm[6]);
        at(0x10a1dcu); xmm[6] = xmm[3];
        at(0x10a1dfu); xmm[6] = ordered_mul_ss(xmm[6], xmm[0]);
        at(0x10a1e3u); xmm[7] = xmm[4];
        at(0x10a1e6u); xmm[7] = ordered_mul_ss(xmm[7], xmm[0]);
        xmm[0] = local(0x10a1eau, 0xecu);
        at(0x10a1f3u); xmm[2] = ordered_difference_ss(xmm[2], xmm[7]);
        xmm[2] = ordered_add_ss(xmm[2], local(0x10a1f7u, 0x14cu));
        at(0x10a200u); xmm[7] = _mm_setzero_ps();
        at(0x10a203u); xmm[0] = ordered_difference_ss(xmm[0], xmm[5]);
        xmm[0] = ordered_add_ss(xmm[0], local(0x10a207u, 0x144u));
        at(0x10a210u); xmm[1] = ordered_difference_ss(xmm[1], xmm[6]);
        xmm[1] = ordered_add_ss(xmm[1], local(0x10a214u, 0x148u));
        publish(0x10a21du, 0x14cu, 2);
        at(0x10a226u); xmm[5] = xmm[2];
        publish(0x10a229u, 0x148u, 1);
        at(0x10a232u); xmm[2] = xmm[1];
        publish(0x10a235u, 0x144u, 0);
        at(0x10a23eu); xmm[1] = xmm[0];
    }

    void add_requested_speed_delta() {
        xmm[0] = local(0x10a241u, 0x64u);
        at(0x10a247u); flags.scalar_compare(xmm[0], xmm[7], false);
        at(0x10a24au);
        if (flags.cf || flags.zf) return;
        gp[2] = read(0x10a24cu, gp[5] + 0x90u);
        gp[0] = read(0x10a252u, 0x4f0414u);
        at(0x10a257u); gp[2] = flags.logic(gp[2] & 0xffffu, 4);
        at(0x10a25du); gp[2] = native_projectile_abi::shift_index<4>(state, gp[2]);
        gp[0] = read(0x10a260u, gp[0] + gp[2] + 8u);
        xmm[6] = scalar(0x10a264u, gp[0] + 0x17cu);
        at(0x10a26cu); flags.scalar_compare(xmm[6], xmm[0], false);
        at(0x10a26fu);
        if (flags.cf || flags.zf) return;
        at(0x10a271u); xmm[0] = ordered_difference_ss(xmm[0], xmm[6]);
        at(0x10a275u); xmm[6] = xmm[0];
        xmm[6] = ordered_mul_ss(xmm[6], local(0x10a278u, 0x12cu));
        at(0x10a281u); xmm[3] = ordered_mul_ss(xmm[3], xmm[0]);
        at(0x10a285u); xmm[4] = ordered_mul_ss(xmm[4], xmm[0]);
        at(0x10a289u); xmm[6] = ordered_add_ss(xmm[6], xmm[1]);
        at(0x10a28du); xmm[3] = ordered_add_ss(xmm[3], xmm[2]);
        at(0x10a291u); xmm[4] = ordered_add_ss(xmm[4], xmm[5]);
        publish(0x10a295u, 0x144u, 6);
        publish(0x10a29eu, 0x148u, 3);
        publish(0x10a2a7u, 0x14cu, 4);
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    void run() {
        xmm[0] = local(0x10a13bu, 0x8cu);
        xmm[3] = local(0x10a144u, 0x130u);
        xmm[4] = local(0x10a14du, 0x134u);
        state.set(0, read(0x10a156u, slot(0x27u), 1), 1, 0);
        at(0x10a15au); flags.logic(state.reg(0, 1, 0), 1);
        xmm[1] = local(0x10a15cu, 0x12cu);
        at(0x10a165u); xmm[2] = xmm[3];
        at(0x10a168u); xmm[5] = xmm[4];
        at(0x10a16bu); xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        at(0x10a16fu); xmm[2] = ordered_mul_ss(xmm[2], xmm[0]);
        at(0x10a173u); xmm[5] = ordered_mul_ss(xmm[5], xmm[0]);
        publish(0x10a177u, 0x144u, 1);
        publish(0x10a180u, 0x148u, 2);
        publish(0x10a189u, 0x14cu, 5);
        at(0x10a192u);
        if (!flags.zf) add_perpendicular_velocity();
        add_requested_speed_delta();
    }
};
} // namespace detail

inline void prepare(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).run(); }

} // namespace halo2::native_projectile_spawn_velocity
