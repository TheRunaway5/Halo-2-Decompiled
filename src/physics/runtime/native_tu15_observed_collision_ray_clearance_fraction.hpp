#pragma once

#include "gameplay/weapons/native_tu15_projectile_abi.hpp"
#include "physics/runtime/native_tu15_collision_ray.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

namespace halo2::native_tu15_observed_collision_ray_clearance_fraction {
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;
using physics_step_detail::f;
using physics_step_detail::r;
using physics_step_detail::u;
using physics_step_detail::w;

inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_OBSERVED_COLLISION_RAY_CLEARANCE");
        return value && *value;
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference &&
        !native_collision_ray_detail::reference_mode() && !native_collision_ray_detail::bypass();
}

template<class State>
bool quiet_position(State &state, std::uint32_t site) {
    const auto *cursor = state.immutable_cursor.cursor;
    if (cursor && !(cursor->first_trace && *cursor->first_trace) &&
        !(cursor->second_trace && *cursor->second_trace)) {
        *cursor->position = site;
        return true;
    }
    return !state.instruction_cursor && !state.services.instruction;
}

template<class State>
void at(State &state, std::uint32_t site) {
    if (!quiet_position(state, site)) state.instruction_literal(site);
}

template<bool Retained, class State, class Observe>
bool reciprocal(State &state, const Observe &observe) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    if (state.image != SourcePhysicsContactImage::TitleUpdate15 || state.fp.count >= 8 ||
        !native_raw_x87_detail::supported(state)) return false;

    native_raw_x87_detail::Scope fp{state};
    const auto site = [&](std::uint32_t pc) {
        if constexpr (!Retained) {
            if (quiet_position(state, pc)) return;
        }
        fp.io([&] { observe(pc); });
    };
    const auto read = [&](std::uint32_t address) {
        std::uint32_t bits;
        fp.io([&] { bits = r(state.memory, address, 4); });
        return bits;
    };
    site(0x16cdefu);
    const auto denominator = read(state.gp[esp] + 0x1cu);
    asm volatile("flds %0" :: "m"(denominator) : "st");
    site(0x16cdf3u);
    asm volatile("fabs" ::: "st");
    site(0x16cdf5u);
    const auto numerator = read(0x46a38cu);
    asm volatile("fdivrs %0" :: "m"(numerator) : "st");
    site(0x16cdfbu);
    native_projectile_abi::spill_single(fp, state, 0x16cdfbu, state.gp[esp] + 0x1cu, true);
    return true;
#else
    return false;
#endif
}

template<unsigned Register, class State>
void pop(State &state, std::uint32_t site) {
    at(state, site);
    state.gp[Register] = state.pop();
}

template<class State>
void finish(State &state) {
    auto &stack = state.gp[esp];
    at(state, 0x16ce86u);
    state.set(eax, r(state.memory, stack + 0x13u, 1), 1);
    if (!state.template try_pop_registers<edi, esi, ebp, ebx>(0x16ce8du)) {
        pop<edi>(state, 0x16ce8au);
        pop<esi>(state, 0x16ce8bu);
        pop<ebp>(state, 0x16ce8cu);
        pop<ebx>(state, 0x16ce8du);
    }
    at(state, 0x16ce8eu);
    stack = state.flags.plus(stack, 0x444u, 4);
    at(state, 0x16ce94u);
    state.pop();
    stack += 24u;
}

template<class State>
bool try_finish(State &state) {
    if (!enabled(state.image)) return false;
    finish(state);
    return true;
}

enum class Result { retained, retained_reciprocal, complete };

template<class State, class LocatePoint, class FindLeaf>
Result run(State &state, const LocatePoint &locate_point, const FindLeaf &find_leaf) {
    if (!enabled(state.image)) return Result::retained;
    auto &gp = state.gp;
    auto &x = state.xmm;
    auto &flags = state.flags;
    auto &stack = gp[esp];
    const auto instruction = [&](std::uint32_t site) { at(state, site); };
    const auto load = [&](std::uint32_t address) { return r(state.memory, address, 4); };
    const auto scalar = [&](std::uint32_t address) { return _mm_set_ss(f(load(address))); };
    const auto publish = [&](std::uint32_t site, std::uint32_t address, __m128 value) {
        w(state.memory, state.observe, site, address, 4, u(_mm_cvtss_f32(value)));
    };

    instruction(0x16cdb4u); gp[edi] = load(stack + 0x460u);
    instruction(0x16cdbbu); x[0] = scalar(gp[ebp] + 0x30u);
    instruction(0x16cdc0u); x[0] = ordered_mul_ss(x[0], scalar(gp[edi] + 8u));
    instruction(0x16cdc5u); x[1] = scalar(gp[ebp] + 0x2cu);
    instruction(0x16cdcau); x[1] = ordered_mul_ss(x[1], scalar(gp[edi] + 4u));
    instruction(0x16cdcfu); x[0] = ordered_add_ss(x[0], x[1]);
    instruction(0x16cdd3u); x[1] = scalar(gp[edi]);
    instruction(0x16cdd7u); x[1] = ordered_mul_ss(x[1], scalar(gp[ebp] + 0x28u));
    instruction(0x16cddcu); x[0] = ordered_add_ss(x[0], x[1]);
    instruction(0x16cde0u); flags.scalar_compare(x[0], x[3], true);
    instruction(0x16cde3u); state.set(eax, flags.bits() | 2u, 1, 8);
    instruction(0x16cde4u); flags.logic(state.reg(eax, 1, 8) & 0x44u, 1);
    instruction(0x16cde7u); publish(0x16cde7u, stack + 0x1cu, x[0]);
    instruction(0x16cdedu);
    if (flags.pf) {
        if (!reciprocal<false>(state, [&](std::uint32_t site) { state.instruction_literal(site); }))
            return Result::retained_reciprocal;
        instruction(0x16cdffu); x[4] = scalar(stack + 0x1cu);
        instruction(0x16ce05u);
    } else {
        instruction(0x16ce07u); x[4] = scalar(0x46a388u);
        instruction(0x16ce0fu);
    }

    for (;;) {
        instruction(0x16ce10u); x[0] = scalar(gp[ebp] + 4u);
        instruction(0x16ce15u); x[0] = _mm_sub_ss(x[0], x[4]);
        instruction(0x16ce19u); flags.scalar_compare(x[0], x[3], false);
        instruction(0x16ce1cu);
        if (flags.cf || flags.zf) {
            instruction(0x16ce1eu); x[0] = x[3];
        }
        instruction(0x16ce21u); gp[eax] = load(stack + 0x45cu);
        instruction(0x16ce28u); publish(0x16ce28u, gp[ebp] + 4u, x[0]);
        instruction(0x16ce2du); x[1] = scalar(gp[edi]);
        instruction(0x16ce31u); x[1] = ordered_mul_ss(x[1], x[0]);
        instruction(0x16ce35u); x[1] = ordered_add_ss(x[1], scalar(gp[eax]));
        instruction(0x16ce39u); publish(0x16ce39u, gp[ebx], x[1]);
        instruction(0x16ce3du); x[1] = x[0];
        instruction(0x16ce40u); x[1] = ordered_mul_ss(x[1], scalar(gp[edi] + 4u));
        instruction(0x16ce45u); x[1] = ordered_add_ss(x[1], scalar(gp[eax] + 4u));
        instruction(0x16ce4au); publish(0x16ce4au, gp[ebx] + 4u, x[1]);
        instruction(0x16ce4fu); x[0] = ordered_mul_ss(x[0], scalar(gp[edi] + 8u));
        instruction(0x16ce54u); x[0] = ordered_add_ss(x[0], scalar(gp[eax] + 8u));
        instruction(0x16ce59u); gp[edx] = gp[ebx];
        instruction(0x16ce5bu); publish(0x16ce5bu, gp[ebx] + 8u, x[0]);
        instruction(0x16ce60u);
        native_two_bone_solve::push_word(state, 0x16ce60u, 0x16ce65u);
        locate_point();
        instruction(0x16ce65u); flags.scalar_compare(x[3], scalar(gp[ebp] + 4u), false);
        instruction(0x16ce69u);
        if (!flags.cf) break;

        instruction(0x16ce6bu); flags.minus(load(gp[esi]), 0xffffffffu, 4);
        instruction(0x16ce6eu);
        if (flags.zf) continue;
        instruction(0x16ce70u); gp[ecx] = load(stack + 0x14u);
        instruction(0x16ce74u); flags.logic(gp[ecx], 4);
        instruction(0x16ce76u);
        if (flags.zf) break;

        instruction(0x16ce78u); gp[edx] = gp[ebx];
        instruction(0x16ce7au); gp[eax] = flags.logic(0u, 4);
        instruction(0x16ce7cu);
        native_two_bone_solve::push_word(state, 0x16ce7cu, 0x16ce81u);
        find_leaf();
        instruction(0x16ce81u); flags.minus(gp[eax], 0xffffffffu, 4);
        instruction(0x16ce84u);
        if (!flags.zf) break;
    }
    finish(state);
    return Result::complete;
}
} // namespace halo2::native_tu15_observed_collision_ray_clearance_fraction
