#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_e82a0_ray_setup {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;

template<class Normalize>
std::uint32_t gate(WorldState &state, Normalize normalize) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_RAY_GATE");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;

    state.instruction_literal(0xe83eau);
    native_two_bone_solve::push_word(state, 0xe83eau, 0xe83efu);
    normalize();
    state.instruction_literal(0xe83efu);
    state.xmm[5] = _mm_setzero_ps();
    state.instruction_literal(0xe83f2u);
    state.flags.scalar_compare(state.xmm[0], state.xmm[5], false);
    state.instruction_literal(0xe83f5u);
    return state.flags.cf || state.flags.zf ? 0xe85f6u : 0xe83fbu;
}

struct Resume { std::uint32_t site; };

class RayArguments {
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

    std::uint32_t local(std::uint32_t offset) const { return gp[esp] + offset; }

    __m128 read_scalar(std::uint32_t site, std::uint32_t address) {
        at(site);
        const auto bits = physics_step_detail::r(state.memory, address, 4);
        provider_returned = true;
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(bits)));
    }

    void write_scalar(std::uint32_t site, std::uint32_t address, __m128 value) {
        at(site);
        const auto bits = std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value)));
        physics_step_detail::w(state.memory, state.observe, site, address, 4, bits);
        provider_returned = true;
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state, site, value);
        provider_returned = true;
    }

public:
    explicit RayArguments(WorldState &s) : state(s) {}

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
        xmm[0] = read_scalar(0xe83fbu, 0x4502c8u);
        xmm[1] = read_scalar(0xe8403u, local(0x1cu));
        at(0xe8409u);
        gp[ecx] = local(0x7cu);
        push(0xe840du, gp[ecx]);
        push(0xe840eu, 0xffffffffu);
        at(0xe8410u);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        write_scalar(0xe8414u, local(0x4cu), xmm[1]);

        // The coordinates and argument addresses are interleaved with pushes.
        xmm[1] = read_scalar(0xe841au, local(0x28u));
        push(0xe8420u, 0xffffffffu);
        at(0xe8422u);
        gp[edx] = local(0x50u);
        at(0xe8426u);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        push(0xe842au, gp[edx]);
        at(0xe842bu);
        gp[eax] = local(0x38u);
        write_scalar(0xe842fu, local(0x58u), xmm[1]);

        xmm[1] = read_scalar(0xe8435u, local(0x34u));
        push(0xe843bu, gp[eax]);
        at(0xe843cu);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        push(0xe8440u, 0x4808c2du);
        write_scalar(0xe8445u, local(0x64u), xmm[1]);
        return 0xe844bu;
    }
};

inline std::uint32_t arguments(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_COMBAT_ACTION_E82A0_RAY_ARGUMENTS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    RayArguments ray(state);
    if (!ray.quiet())
        return 0;
    try {
        return ray.run();
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_e82a0_ray_setup
