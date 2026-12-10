#pragma once

#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_default_effect_frame {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
constexpr std::uint32_t continuation = 0xdf542u;

struct Resume { std::uint32_t site; };

class DefaultFrame {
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
        const auto value = physics_step_detail::r(state.memory, address, width);
        provider_returned = true;
        return value;
    }

    __m128 scalar(std::uint32_t site, std::uint32_t address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(site, address))));
    }

    void store(std::uint32_t site, std::uint32_t address, std::uint32_t value, unsigned width = 4) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, site, address, width, value);
        provider_returned = true;
    }

    static std::uint32_t scalar_bits(__m128 value) {
        return std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value)));
    }

public:
    explicit DefaultFrame(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx || (_mm_getcsr() & 0x1f80u) != 0x1f80u)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t run(bool select_default_vector) {
        auto &xmm = state.xmm;
        auto &flags = state.flags;
        if (select_default_vector) {
            state.set(0, read(0xdf49fu, gp[4] + 0x13u, 1), 1);
            at(0xdf4a3u);
            flags.logic(state.reg(0, 1), 1);
            at(0xdf4a5u);
            if (!flags.zf)
                return continuation;
            gp[6] = read(0xdf4abu, 0x474d04u);
        }

        state.set(0, read(0xdf4b1u, gp[3] + 0x3f9u, 1), 1);
        at(0xdf4b7u);
        flags.logic(state.reg(0, 1), 1);
        at(0xdf4b9u);
        if (!flags.zf)
            return continuation;

        xmm[0] = scalar(0xdf4bfu, 0x456918u);
        xmm[1] = scalar(0xdf4c7u, gp[4] + 0x80u);
        at(0xdf4d0u);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        xmm[1] = ordered_add_ss(xmm[1], scalar(0xdf4d4u, gp[4] + 0x74u));
        store(0xdf4dau, gp[4] + 0x8cu, scalar_bits(xmm[1]));

        xmm[1] = scalar(0xdf4e3u, gp[4] + 0x84u);
        at(0xdf4ecu);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        xmm[1] = ordered_add_ss(xmm[1], scalar(0xdf4f0u, gp[4] + 0x78u));
        store(0xdf4f6u, gp[4] + 0x90u, scalar_bits(xmm[1]));

        xmm[1] = scalar(0xdf4ffu, gp[4] + 0x88u);
        store(0xdf508u, gp[3] + 0x434u, scalar_bits(xmm[0]));
        gp[1] = read(0xdf510u, gp[6]);
        gp[2] = read(0xdf512u, gp[6] + 4u);
        gp[0] = read(0xdf515u, gp[6] + 8u);
        at(0xdf518u);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        xmm[1] = ordered_add_ss(xmm[1], scalar(0xdf51cu, gp[4] + 0x7cu));
        store(0xdf522u, gp[4] + 0x14u, scalar_bits(xmm[0]));
        store(0xdf528u, gp[4] + 0x3cu, gp[1]);
        store(0xdf52cu, gp[4] + 0x40u, gp[2]);
        store(0xdf530u, gp[4] + 0x44u, gp[0]);
        store(0xdf534u, gp[4] + 0x94u, scalar_bits(xmm[1]));
        store(0xdf53du, gp[4] + 0x13u, 1u, 1);
        return continuation;
    }
};

inline std::uint32_t run(WorldState &state, bool select_default_vector) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_DEFAULT_EFFECT_FRAME");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    DefaultFrame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run(select_default_vector);
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_default_effect_frame
