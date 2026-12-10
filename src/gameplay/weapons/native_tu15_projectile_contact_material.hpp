#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_portal_predicate_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_contact_material {

namespace detail {
using physics_world_runtime_detail::WorldState;
using namespace physics_step_detail;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;

class Contact {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::xmm) &xmm = state.xmm;
    static constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4, ebp = 5, esi = 6, edi = 7;

    std::uint32_t slot(unsigned offset) const { return gp[esp] + offset; }
    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t load(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    void save(std::uint32_t pc, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        at(pc);
        w(state.memory, state.observe, pc, address, width, value);
    }
    void push(std::uint32_t pc, unsigned reg) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, gp[reg]);
    }
    __m128 scalar(std::uint32_t pc, std::uint32_t address) { return _mm_set_ss(f(load(pc, address))); }

public:
    explicit Contact(WorldState &state) : state(state) {}

    void select_damage_path_scale() {
        xmm[0] = scalar(0xffe71u, slot(0xd8u));
        at(0xffe7au); xmm[1] = _mm_setzero_ps();
    }

    void save_damage_path_scale() {
        save(0xffe7du, slot(0x34u), u(_mm_cvtss_f32(xmm[0])));
    }

    // Both contact paths publish the hit material and copy the contact normal
    // into the projectile before looking up that material's response.
    void publish_and_prepare_lookup() {
        state.set(eax, load(0xffe83u, slot(0x44u), 2), 2, 0);
        save(0xffe88u, gp[ebx] + 0x132u, state.reg(eax, 2, 0), 2);
        at(0xffe8fu); gp[edi] = gp[ebp] + 0x28u;
        at(0xffe92u); gp[edx] = gp[edi];
        gp[eax] = load(0xffe94u, gp[edx]);
        at(0xffe96u); gp[ecx] = gp[ebx] + 0x134u;
        save(0xffe9cu, gp[ecx], gp[eax]);
        gp[eax] = load(0xffe9eu, gp[edx] + 4u);
        save(0xffea1u, gp[ecx] + 4u, gp[eax]);
        gp[edx] = load(0xffea4u, gp[edx] + 8u);
        gp[eax] = load(0xffea7u, slot(0x44u));
        save(0xffeabu, gp[ecx] + 8u, gp[edx]);
        gp[ecx] = load(0xffeaeu, slot(0x24u));
        push(0xffeb2u, eax);
        push(0xffeb3u, ecx);
    }

    // Preserve the original Z, Y, X dot-product order and the response row
    // read that decides whether the original angle jitter is needed.
    bool prepare_incidence() {
        xmm[2] = scalar(0xffeb9u, gp[edi] + 8u);
        xmm[2] = ordered_mul_ss(xmm[2], scalar(0xffebeu, gp[esi] + 8u));
        xmm[0] = scalar(0xffec3u, gp[edi] + 4u);
        xmm[0] = ordered_mul_ss(xmm[0], scalar(0xffec8u, gp[esi] + 4u));
        at(0xffecdu); xmm[2] = ordered_add_ss(xmm[2], xmm[0]);
        xmm[0] = scalar(0xffed1u, gp[esi]);
        xmm[0] = ordered_mul_ss(xmm[0], scalar(0xffed5u, gp[edi]));
        at(0xffed9u); xmm[2] = ordered_add_ss(xmm[2], xmm[0]);
        at(0xffeddu); xmm[0] = xmm[1];
        at(0xffee0u); xmm[0] = _mm_sub_ss(xmm[0], xmm[2]);
        save(0xffee4u, slot(0x58u), u(_mm_cvtss_f32(xmm[0])));
        xmm[0] = scalar(0xffeeau, gp[eax] + 0x3cu);
        at(0xffeefu); state.flags.scalar_compare(xmm[0], xmm[1], false);
        save(0xffef2u, slot(0x14u), gp[eax]);
        at(0xffef6u);
        return state.flags.cf || state.flags.zf;
    }

    void prepare_contact_angle() {
        at(0xfff39u); gp[ecx] = gp[edi];
        at(0xfff3bu); gp[edx] = slot(0x38u);
    }

    bool needs_speed_jitter() {
        xmm[0] = _mm_sub_ss(xmm[0], scalar(0xfff44u, 0x41c4ccu));
        gp[eax] = load(0xfff4cu, slot(0x14u));
        save(0xfff50u, slot(0x20u), u(_mm_cvtss_f32(xmm[0])));
        xmm[0] = scalar(0xfff56u, gp[eax] + 0x38u);
        state.flags.scalar_compare(xmm[0], scalar(0xfff5bu, 0x46a0e8u), false);
        at(0xfff62u);
        return !state.flags.cf && !state.flags.zf;
    }
};
} // namespace detail

inline void select_damage_path_scale(physics_world_runtime_detail::WorldState &state) {
    detail::Contact(state).select_damage_path_scale();
}
inline void save_damage_path_scale(physics_world_runtime_detail::WorldState &state) {
    detail::Contact(state).save_damage_path_scale();
}
inline void publish_and_prepare_lookup(physics_world_runtime_detail::WorldState &state) {
    detail::Contact(state).publish_and_prepare_lookup();
}
inline bool prepare_incidence(physics_world_runtime_detail::WorldState &state) {
    return detail::Contact(state).prepare_incidence();
}
inline void prepare_contact_angle(physics_world_runtime_detail::WorldState &state) {
    detail::Contact(state).prepare_contact_angle();
}
inline bool needs_speed_jitter(physics_world_runtime_detail::WorldState &state) {
    return detail::Contact(state).needs_speed_jitter();
}

} // namespace halo2::native_projectile_contact_material
