#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_effect_dispatch_arguments {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t continuation = 0xdef2fu;
struct Resume { std::uint32_t site; };

inline std::uint32_t shift_flag_byte(WorldState &state) {
    auto value = state.reg(ecx, 1);
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // The next stack write can fault while the original SHR still owns OF.
    const auto flags = state.flags.bits();
    unsigned flags_and_overflow = ((flags & 0xd5u) << 8u) | ((flags >> 11u) & 1u);
    unsigned overflow{};
    asm volatile("addb $127,%%al; sahf; shrb $7,%b2; seto %%cl; lahf; movzbl %%ah,%%eax"
                 : "+&a"(flags_and_overflow), "=&c"(overflow), "+q"(value) : : "cc");
    state.flags.load((flags_and_overflow & 0xd5u) | ((overflow & 1u) << 11u));
    return value;
#else
    return state.flags.right(value, 7u, 1, false);
#endif
}

class EffectDispatchArguments {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t site) {
        if (provider_returned && !quiet())
            throw Resume{site};
        provider_returned = false;
        if (position)
            *position = site;
    }

    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        const auto bits = physics_step_detail::r(state.memory, address, width);
        provider_returned = true;
        return bits;
    }

    __m128 scalar(std::uint32_t site, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(site, address))));
    }

    void push(std::uint32_t site, std::uint32_t word) {
        at(site);
        native_two_bone_solve::push_word(state, site, word);
        provider_returned = true;
    }

public:
    explicit EffectDispatchArguments(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx || (_mm_getcsr() & 0x1f80u) != 0x1f80u)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t run() {
        auto &xmm = state.xmm;
        auto &flags = state.flags;
        gp[ecx] = read(0xdeed5u, 0x51df54u);
        xmm[0] = scalar(0xdeedbu, gp[ecx] + 4u);
        gp[eax] = read(0xdeee0u, gp[ebx] + 0x2c4u);
        gp[edx] = read(0xdeee6u, gp[esp] + 0x14u);
        xmm[0] = _mm_div_ss(xmm[0], scalar(0xdeeeau, gp[edx] + 0x214u));
        at(0xdeef2u);
        gp[ecx] = flags.logic(0u, 4);
        state.set(ecx, read(0xdeef4u, gp[ebx] + 0x348u, 1), 1);
        at(0xdeefau);
        state.set(ecx, shift_flag_byte(state), 1);
        push(0xdeefdu, gp[eax]);
        gp[eax] = read(0xdeefeu, gp[ebx] + 0x39du, 1);
        gp[ebx] = read(0xdef05u, gp[ebp] + 0x70u);
        at(0xdef08u);
        xmm[1] = _mm_cvtsi32_ss(xmm[1], static_cast<int>(gp[eax]));
        gp[eax] = read(0xdef0cu, gp[esp] + 0x3cu);
        at(0xdef10u);
        gp[ecx] = flags.logic(gp[ecx] & 0xffffff01u, 4);
        at(0xdef16u);
        flags.minus(gp[ebx], 0x6000085u, 4);
        at(0xdef1cu);
        state.set(edx, flags.zf, 1);
        push(0xdef1fu, gp[ecx]);
        at(0xdef20u);
        xmm[0] = native_tu15_leaves::ordered_mul_ss(xmm[0], xmm[1]);
        push(0xdef24u, gp[edx]);
        push(0xdef25u, gp[eax]);
        gp[eax] = read(0xdef26u, gp[esp] + 0x124u);
        at(0xdef2du);
        gp[edx] = gp[esi];
        return continuation;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EFFECT_DISPATCH_ARGUMENTS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    EffectDispatchArguments arguments(state);
    if (!arguments.quiet())
        return 0;
    try {
        return arguments.run();
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_effect_dispatch_arguments
