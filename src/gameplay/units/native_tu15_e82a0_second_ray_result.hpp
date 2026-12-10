#pragma once

#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_e82a0_second_ray_result {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;

inline bool enabled(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_SECOND_RAY_RESULT");
        return value && *value;
    }();
    return !reference && state.image == SourcePhysicsContactImage::TitleUpdate15 && !state.active_mmx;
}

struct Resume { std::uint32_t site; };

class ResultPosition {
    WorldState &state;
    decltype(WorldState::xmm) &xmm = state.xmm;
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

    std::uint32_t stack(std::uint32_t offset) const { return state.gp[esp] + offset; }

    std::uint32_t read(std::uint32_t site, std::uint32_t address) {
        at(site);
        const auto bits = physics_step_detail::r(state.memory, address, 4);
        provider_returned = true;
        return bits;
    }

    void write(std::uint32_t site, std::uint32_t address, std::uint32_t bits) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, site, address, 4, bits);
        provider_returned = true;
    }

    void load(std::uint32_t site, unsigned reg, std::uint32_t address) {
        xmm[reg] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(site, address))));
    }

    void subtract(std::uint32_t site, unsigned left, unsigned right) {
        at(site);
        xmm[left] = ordered_difference_ss(xmm[left], xmm[right]);
    }

    void multiply(std::uint32_t site, unsigned left, unsigned right) {
        at(site);
        xmm[left] = ordered_mul_ss(xmm[left], xmm[right]);
    }

    void add(std::uint32_t site, unsigned left, unsigned right) {
        at(site);
        xmm[left] = ordered_add_ss(xmm[left], xmm[right]);
    }

    bool advances_past_hit() {
        load(0xe84efu, 1, stack(0x34u));
        load(0xe84f5u, 2, stack(0x84u));
        load(0xe84feu, 6, stack(0x38u));
        load(0xe8504u, 7, stack(0x3cu));
        load(0xe850au, 4, stack(0x10u));
        load(0xe8510u, 3, stack(0x88u));
        load(0xe8519u, 0, stack(0x8cu));
        load(0xe8522u, 5, stack(0x14u));
        subtract(0xe8528u, 2, 1);
        subtract(0xe852cu, 4, 1);
        load(0xe8530u, 1, stack(0x18u));
        subtract(0xe8536u, 1, 7);
        subtract(0xe853au, 0, 7);
        load(0xe853eu, 7, stack(0x20u));
        subtract(0xe8544u, 3, 6);
        subtract(0xe8548u, 5, 6);
        load(0xe854cu, 6, stack(0x24u));

        // Compare the two signed projections from the first ray's point.
        multiply(0xe8552u, 0, 6);
        multiply(0xe8556u, 3, 7);
        add(0xe855au, 0, 3);
        load(0xe855eu, 3, stack(0x1cu));
        multiply(0xe8564u, 1, 6);
        multiply(0xe8568u, 2, 3);
        multiply(0xe856cu, 5, 7);
        add(0xe8570u, 1, 5);
        at(0xe8574u);
        xmm[5] = _mm_setzero_ps();
        add(0xe8577u, 0, 2);
        load(0xe857bu, 2, 0x46a12cu);
        multiply(0xe8583u, 4, 3);
        add(0xe8587u, 1, 4);
        add(0xe858bu, 1, 2);
        at(0xe858fu);
        state.flags.scalar_compare(xmm[1], xmm[0], false);
        at(0xe8592u);
        return !state.flags.cf && !state.flags.zf;
    }

    void position_component(std::uint32_t read_site, std::uint32_t scale_site, std::uint32_t subtract_site,
                            std::uint32_t write_site, std::uint32_t offset, unsigned direction) {
        load(read_site, 0, stack(0x84u + offset));
        multiply(scale_site, direction, 2);
        subtract(subtract_site, 0, direction);
        const auto bits = std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(xmm[0])));
        write(write_site, stack(0x28u + offset), bits);
    }

public:
    explicit ResultPosition(WorldState &s) : state(s) {}

    bool quiet() const {
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t hit() {
        if (!advances_past_hit())
            return 0xe85deu;
        position_component(0xe8594u, 0xe859du, 0xe85a1u, 0xe85a5u, 0, 3);
        position_component(0xe85abu, 0xe85b4u, 0xe85b8u, 0xe85bcu, 4, 7);
        position_component(0xe85c2u, 0xe85cbu, 0xe85cfu, 0xe85d3u, 8, 6);
        at(0xe85d9u);
        return 0xe85f6u;
    }

    std::uint32_t fallback() {
        auto &gp = state.gp;
        gp[ecx] = read(0xe85deu, stack(0x10u));
        gp[edx] = read(0xe85e2u, stack(0x14u));
        gp[eax] = read(0xe85e6u, stack(0x18u));
        write(0xe85eau, stack(0x28u), gp[ecx]);
        write(0xe85eeu, stack(0x2cu), gp[edx]);
        write(0xe85f2u, stack(0x30u), gp[eax]);
        return 0xe85f6u;
    }
};

inline std::uint32_t position(WorldState &state, bool hit) {
    if (!enabled(state) || (hit && (_mm_getcsr() & 0x1f80u) != 0x1f80u))
        return 0;
    ResultPosition result(state);
    if (!result.quiet())
        return 0;
    try {
        return hit ? result.hit() : result.fallback();
    } catch (Resume next) {
        return next.site;
    }
}

inline bool clear_miss(WorldState &state) {
    if (!enabled(state))
        return false;
    state.instruction_literal(0xe85dbu);
    state.xmm[5] = _mm_setzero_ps();
    return true;
}
} // namespace halo2::native_e82a0_second_ray_result
