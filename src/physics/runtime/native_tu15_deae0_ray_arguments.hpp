#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cstdlib>

namespace halo2::native_deae0_ray_arguments {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;

constexpr std::uint32_t continuation = 0xdf285u;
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
        xmm[0] = read_scalar(0xdf232u, 0x4502c8u);
        xmm[1] = read_scalar(0xdf23au, local(0x64u));
        at(0xdf240u);
        gp[ecx] = local(0xb0u);
        push(0xdf247u, gp[ecx]);
        push(0xdf248u, 0xffffffffu);
        at(0xdf24au);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        write_scalar(0xdf24eu, local(0x34u), xmm[1]);

        // The original interleaves the stack arguments with the three
        // components of the ray displacement. Each offset uses current ESP.
        xmm[1] = read_scalar(0xdf254u, local(0x70u));
        push(0xdf25au, 0xffffffffu);
        at(0xdf25cu);
        gp[edx] = local(0x38u);
        at(0xdf260u);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        push(0xdf264u, gp[edx]);
        at(0xdf265u);
        gp[eax] = local(0x28u);
        write_scalar(0xdf269u, local(0x40u), xmm[1]);

        xmm[1] = read_scalar(0xdf26fu, local(0x7cu));
        push(0xdf275u, gp[eax]);
        at(0xdf276u);
        xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        push(0xdf27au, 0x4808c2du);
        write_scalar(0xdf27fu, local(0x4cu), xmm[1]);
        return continuation;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_RAY_ARGUMENTS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    RayArguments arguments(state);
    if (!arguments.quiet())
        return 0;
    try {
        return arguments.run();
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_ray_arguments
