#pragma once

#include "gameplay/weapons/native_tu15_projectile_abi.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_impact_context {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::flags) &flags = state.flags;
    decltype(WorldState::xmm) &xmm = state.xmm;
    static constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4, ebp = 5, esi = 6, edi = 7;

    std::uint32_t local(unsigned offset) const { return gp[esp] + offset; }
    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    void assign(std::uint32_t pc, unsigned reg, std::uint32_t address) {
        at(pc);
        gp[reg] = r(state.memory, address, 4);
    }
    void push(std::uint32_t pc, unsigned reg) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, gp[reg]);
    }
    void save(std::uint32_t pc, unsigned offset, unsigned width, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, local(offset), width, value);
    }

    template<unsigned Shift>
    void shift_index(std::uint32_t pc, unsigned reg) {
        at(pc);
        gp[reg] = native_projectile_abi::shift_index<Shift>(state, gp[reg]);
    }

public:
    explicit Frame(WorldState &state) : state(state) {}

    // Resolve the projectile and definition into their original enclosing
    // frame, then begin staging the impact material and incident velocity.
    void enter() {
        at(0xffa60u); gp[esp] = flags.minus(gp[esp], 0x218u, 4);
        assign(0xffa66u, ecx, 0x4ecbd0u);
        assign(0xffa6cu, ecx, gp[ecx] + 0x44u);
        push(0xffa6fu, ebx);
        push(0xffa70u, ebp);
        assign(0xffa71u, ebp, local(0x228u));
        push(0xffa78u, esi);
        at(0xffa79u); gp[esi] = gp[eax];
        assign(0xffa7bu, eax, local(0x228u));
        at(0xffa82u); gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0xffa87u); gp[eax] *= 3u;
        shift_index<2>(0xffa8au, eax);
        assign(0xffa8du, ebx, gp[ecx] + gp[eax] + 8u);
        assign(0xffa91u, edx, gp[ebx]);
        at(0xffa93u); gp[edx] = flags.logic(gp[edx] & 0xffffu, 4);
        save(0xffa99u, 0x28u, 4, gp[eax]);
        assign(0xffa9du, eax, 0x4f0414u);
        shift_index<4>(0xffaa2u, edx);
        push(0xffaa5u, edi);
        assign(0xffaa6u, edi, gp[eax] + gp[edx] + 8u);
        at(0xffaaau); state.set(edx, r(state.memory, gp[ebp] + 0x24u, 2), 2, 0);
        save(0xffaaeu, 0x44u, 2, state.reg(edx, 2, 0));
        at(0xffab3u); gp[eax] = gp[esi];
        assign(0xffab5u, edx, gp[eax]);
        save(0xffab7u, 0x38u, 4, gp[edx]);
    }

    // Clear optional effect handles and use the source's default direction
    // only when the incident speed compares equal to zero.
    void initialize_effect_context() {
        at(0xffb58u); xmm[0] = _mm_set_ss(f(r(state.memory, local(0x10u), 4)));
        at(0xffb5eu); gp[eax] = flags.logic(0xffffffffu, 4);
        at(0xffb61u); flags.scalar_compare(xmm[0], xmm[1], true);
        save(0xffb64u, 0xf4u, 4, gp[eax]);
        save(0xffb6bu, 0xf8u, 4, gp[eax]);
        save(0xffb72u, 0xfcu, 4, gp[eax]);
        save(0xffb79u, 0xe8u, 4, gp[eax]);
        save(0xffb80u, 0xecu, 4, gp[eax]);
        save(0xffb87u, 0xf0u, 4, gp[eax]);
        at(0xffb8eu); state.set(eax, flags.bits() | 2u, 1, 8);
        at(0xffb8fu); flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
        at(0xffb92u);
        if (flags.pf) return;
        assign(0xffb94u, edx, 0x474d10u);
        assign(0xffb9au, eax, gp[edx]);
        save(0xffb9cu, 0x38u, 4, gp[eax]);
        assign(0xffba0u, eax, gp[edx] + 4u);
        assign(0xffba3u, edx, gp[edx] + 8u);
        save(0xffba6u, 0x3cu, 4, gp[eax]);
        save(0xffbaau, 0x40u, 4, gp[edx]);
    }

    bool read_damage_scale() {
        assign(0xffbaeu, edx, gp[edi] + 0xbcu);
        at(0xffbb4u); xmm[0] = _mm_set_ss(f(r(state.memory, gp[ebx] + 0x188u, 4)));
        at(0xffbbcu); gp[eax] = gp[edx];
        at(0xffbbeu); gp[eax] = flags.right(gp[eax], 4u, 4, false);
        at(0xffbc1u); flags.logic(gp[eax] & 1u, 1);
        at(0xffbc3u);
        return flags.zf;
    }

    void save_damage_scale() {
        save(0xffc23u, 0x28u, 4, u(_mm_cvtss_f32(xmm[0])));
    }
};
} // namespace detail

inline void enter(physics_world_runtime_detail::WorldState &state) {
    detail::Frame(state).enter();
}

inline void initialize_effect_context(physics_world_runtime_detail::WorldState &state) {
    detail::Frame(state).initialize_effect_context();
}

inline bool read_damage_scale(physics_world_runtime_detail::WorldState &state) { return detail::Frame(state).read_damage_scale(); }
inline void save_damage_scale(physics_world_runtime_detail::WorldState &state) { detail::Frame(state).save_damage_scale(); }

} // namespace halo2::native_projectile_impact_context
