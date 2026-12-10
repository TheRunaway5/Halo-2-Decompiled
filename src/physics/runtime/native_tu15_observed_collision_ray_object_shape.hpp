#pragma once

#include "physics/runtime/native_tu15_collision_ray.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include <cstdlib>

namespace halo2::native_tu15_observed_collision_ray_object_shape {

inline bool enabled() {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_OBSERVED_COLLISION_RAY_OBJECT_SHAPE");
        return value && *value;
    }();
    return !reference && !native_collision_ray_detail::reference_mode() && !native_collision_ray_detail::bypass();
}

template<class State, class Shape>
void test_shape(State &state, Shape shape) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = state.gp;
    const auto native_site = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    const auto read = [&](std::uint32_t offset) { return physics_step_detail::r(state.memory, esp + offset); };

    native_site(0x16cbb7u);
    ecx = read(0x45cu);
    native_site(0x16cbbeu);
    native_two_bone_solve::push_word(state, 0x16cbbeu, ebp);
    native_site(0x16cbbfu);
    edx = eax;
    native_site(0x16cbc1u);
    eax = read(0x468u);
    native_site(0x16cbc8u);
    native_two_bone_solve::push_word(state, 0x16cbc8u, edx);
    native_site(0x16cbc9u);
    edx = read(0x2cu);
    native_site(0x16cbcdu);
    native_two_bone_solve::push_word(state, 0x16cbcdu, eax);
    native_site(0x16cbceu);
    eax = read(0x464u);
    native_site(0x16cbd5u);
    native_two_bone_solve::push_word(state, 0x16cbd5u, ebx);
    native_site(0x16cbd6u);
    native_two_bone_solve::push_word(state, 0x16cbd6u, ecx);
    native_site(0x16cbd7u);
    native_two_bone_solve::push_word(state, 0x16cbd7u, edx);
    native_site(0x16cbd8u);
    native_two_bone_solve::push_word(state, 0x16cbd8u, eax);
    native_site(0x16cbd9u);
    native_two_bone_solve::push_word(state, 0x16cbd9u, 1u);
    native_site(0x16cbdbu);
    native_two_bone_solve::push_word(state, 0x16cbdbu, esi);
    native_site(0x16cbdcu);
    native_two_bone_solve::push_word(state, 0x16cbdcu, 0x16cbe1u);
    shape(state);
}

enum class ResultEntry { returned, miss, saved_hit };

template<ResultEntry Entry, class State>
bool stop_search(State &state) {
    const auto &esp = state.gp[4];
    const auto native_site = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    const auto first_hit_requested = [&] {
        native_site(0x16cbfau);
        const auto query = physics_step_detail::r(state.memory, esp + 0x458u);
        state.flags.logic(query & 0x10000000u, 4u);
        native_site(0x16cc05u);
        return !state.flags.zf;
    };

    if constexpr (Entry == ResultEntry::returned) {
        native_site(0x16cbe1u);
        state.flags.logic(state.reg(0, 1u), 1u);
        native_site(0x16cbe3u);
        if (!state.flags.zf) {
            native_site(0x16cbe5u);
            state.xmm[3] = _mm_setzero_ps();
            native_site(0x16cbe8u);
            physics_step_detail::w(state.memory, state.observe, 0x16cbe8u, esp + 0x13u, 1u, 1u);
            native_site(0x16cbedu);
            return first_hit_requested();
        }
    }
    if constexpr (Entry != ResultEntry::saved_hit) {
        native_site(0x16cbefu);
        state.xmm[3] = _mm_setzero_ps();
    }
    native_site(0x16cbf2u);
    state.set(0, physics_step_detail::r(state.memory, esp + 0x13u, 1u), 1u);
    native_site(0x16cbf6u);
    state.flags.logic(state.reg(0, 1u), 1u);
    native_site(0x16cbf8u);
    return !state.flags.zf && first_hit_requested();
}

template<class State, class Next>
bool advance(State &state, Next next) {
    auto &gp = state.gp;
    const auto native_site = [&](std::uint32_t pc) { state.instruction_literal(pc); };
    native_site(0x16cc07u);
    gp[1] = gp[4] + 0x18u;
    native_site(0x16cc0bu);
    native_two_bone_solve::push_word(state, 0x16cc0bu, gp[1]);
    native_site(0x16cc0cu);
    gp[3] = gp[4] + 0x20u;
    native_site(0x16cc10u);
    native_two_bone_solve::push_word(state, 0x16cc10u, 0x16cc15u);
    next(state);
    native_site(0x16cc15u);
    gp[6] = gp[0];
    native_site(0x16cc17u);
    state.flags.minus(gp[6], 0xffffffffu, 4u);
    native_site(0x16cc1au);
    return !state.flags.zf;
}
} // namespace halo2::native_tu15_observed_collision_ray_object_shape
