#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_deae0_effect_scalar_adjustment {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;

constexpr std::uint32_t continuation = 0xdf49fu;
struct Resume { std::uint32_t site; };

class Frame {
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

    std::uint32_t read(std::uint32_t site, std::uint32_t address) {
        at(site);
        const auto value = physics_step_detail::r(state.memory, address, 4);
        provider_returned = true;
        return value;
    }

    __m128 scalar(std::uint32_t site, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(site,address))));
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state, site, value);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx || (_mm_getcsr() & 0x1f80u) != 0x1f80u)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    template<class Child>
    std::uint32_t run(Child &child) {
        auto &xmm = state.xmm;
        auto &flags = state.flags;
        gp[eax] = read(0xdf42du, gp[ebx] + 0x390u);
        at(0xdf433u);
        gp[ecx] = gp[esp] + 0x60u;
        push(0xdf437u, gp[ecx]);
        at(0xdf438u);
        gp[edx] = gp[esp] + 0x28u;
        push(0xdf43cu, gp[edx]);
        at(0xdf43du);
        gp[ecx] = gp[esp] + 0x34u;
        push(0xdf441u, 0xdf446u);
        child();

        xmm[0] = scalar(0xdf446u, gp[esp] + 0x60u);
        xmm[0] = ordered_mul_ss(xmm[0], scalar(0xdf44cu, 0x46a11cu));
        xmm[1] = scalar(0xdf454u, gp[esp] + 0x24u);
        at(0xdf45au);
        flags.scalar_compare(xmm[0], xmm[1], false);
        at(0xdf45du);
        if (flags.cf || flags.zf) {
            at(0xdf45fu);
            xmm[0] = xmm[1];
        }
        xmm[0] = ordered_mul_ss(xmm[0], scalar(0xdf462u, 0x46a0ccu));
        gp[eax] = read(0xdf46au, gp[esp] + 0x114u);
        xmm[1] = scalar(0xdf471u, gp[esp] + 0x20u);
        xmm[1] = _mm_sub_ss(xmm[1], scalar(0xdf477u, gp[eax] + 0xf0u));
        xmm[0] = ordered_add_ss(xmm[0], scalar(0xdf47fu, gp[esp] + 0x34u));
        at(0xdf485u);
        xmm[0] = _mm_sub_ss(xmm[0], xmm[1]);
        xmm[1] = scalar(0xdf489u, gp[esp] + 0x94u);
        at(0xdf492u);
        xmm[1] = _mm_sub_ss(xmm[1], xmm[0]);
        at(0xdf496u);
        const auto result = std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(xmm[1])));
        physics_step_detail::w(state.memory, state.observe, 0xdf496u, gp[esp] + 0x94u, 4, result);
        return continuation;
    }
};

template<class Child>
std::uint32_t run(WorldState &state, Child child) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EFFECT_SCALAR_ADJUSTMENT");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run(child);
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_effect_scalar_adjustment
