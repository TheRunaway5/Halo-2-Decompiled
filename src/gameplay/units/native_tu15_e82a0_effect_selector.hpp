#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_e82a0_effect_selector {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

inline bool enabled(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_EFFECT_SELECTOR");
        return value && *value;
    }();
    return !reference && state.image == SourcePhysicsContactImage::TitleUpdate15 && !state.active_mmx;
}

struct Resume { std::uint32_t site; };

template<bool VariableCount>
std::uint32_t shift_left(WorldState &state, std::uint32_t value, unsigned count) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    const auto context = state.flags.bits();
    auto flags = ((context & 0xd5u) << 8u) | ((context >> 11u) & 1u);
    // Keep the flags that the original immediate and CL forms expose before
    // the selector byte read and TEST, including AF on this hardware.
    if constexpr (VariableCount) {
        asm volatile("addb $127,%%al;sahf;shll %%cl,%%edx;seto %%cl;lahf;movzbl %%ah,%%eax"
                     : "+a"(flags), "+c"(count), "+d"(value) :: "cc");
    } else {
        asm volatile("addb $127,%%al;sahf;shll $2,%%esi;seto %%cl;lahf;movzbl %%ah,%%eax"
                     : "+a"(flags), "=c"(count), "+S"(value) :: "cc");
    }
    state.flags.load((flags & 0xd5u) | ((count & 1u) << 11u));
    return value;
#else
    return state.flags.shift(value, VariableCount ? count : 2u, 4);
#endif
}

class EffectFrame {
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

    std::uint32_t stack(std::uint32_t offset) const { return gp[esp] + offset; }

    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        const auto value = physics_step_detail::r(state.memory, address, width);
        provider_returned = true;
        return value;
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state, site, value);
        provider_returned = true;
    }

    __m128 scalar(std::uint32_t site, std::uint32_t offset) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(site, stack(offset)))));
    }

public:
    explicit EffectFrame(WorldState &s) : state(s) {}

    bool quiet() const {
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t before_child() {
        auto &flags = state.flags;
        gp[ebp] = read(0xe85f6u, stack(0xdcu));
        gp[edi] = read(0xe85fdu, 0x4ecbd0u);
        gp[ecx] = read(0xe8603u, gp[edi] + 0x44u);
        at(0xe8606u);
        gp[eax] = gp[ebp];
        at(0xe8608u);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        at(0xe860du);
        gp[esi] = gp[eax] * 3u;
        at(0xe8610u);
        gp[esi] = shift_left<false>(state, gp[esi], 2);
        state.set(ecx, read(0xe8613u, gp[esi] + gp[ecx] + 3u, 1), 1, 0);
        at(0xe8617u);
        gp[edx] = 1;
        at(0xe861cu);
        gp[edx] = shift_left<true>(state, gp[edx], state.reg(ecx, 1, 0));
        at(0xe861eu);
        flags.logic(gp[edx] & 1u, 1);
        at(0xe8621u);
        if (flags.zf)
            return 0xe8652u;

        // The two output addresses are calculated at their original stack depths.
        at(0xe8623u);
        gp[eax] = stack(0x40u);
        push(0xe8627u, gp[eax]);
        at(0xe8628u);
        gp[ecx] = stack(0x54u);
        push(0xe862cu, gp[ecx]);
        at(0xe862du);
        gp[ecx] = stack(0x3cu);
        at(0xe8631u);
        gp[eax] = gp[ebp];
        return 0xe8633u;
    }

    std::uint32_t after_child() {
        state.xmm[2] = scalar(0xe8638u, 0x40u);
        state.xmm[3] = scalar(0xe863eu, 0x50u);
        gp[eax] = read(0xe8644u, stack(0x38u));
        gp[ecx] = read(0xe8648u, stack(0x34u));
        gp[edx] = read(0xe864cu, stack(0x3cu));
        at(0xe8650u);
        return 0xe86b3u;
    }
};

inline std::uint32_t frame(WorldState &state, bool before) {
    if (!enabled(state))
        return 0;
    EffectFrame selector(state);
    if (!selector.quiet())
        return 0;
    try {
        return before ? selector.before_child() : selector.after_child();
    } catch (Resume next) {
        return next.site;
    }
}

template<class Query>
bool call(WorldState &state, Query query) {
    if (!enabled(state))
        return false;
    state.instruction_literal(0xe8633u);
    native_two_bone_solve::push_word(state, 0xe8633u, 0xe8638u);
    query();
    return true;
}
} // namespace halo2::native_e82a0_effect_selector
