#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_response_arguments {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

struct Resume { std::uint32_t site; };
constexpr std::uint32_t call_site = 0xdeec5u;

class ResponseArguments {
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
        const auto value = physics_step_detail::r(state.memory, address);
        provider_returned = true;
        return value;
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state, site, value);
        provider_returned = true;
    }

public:
    explicit ResponseArguments(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t run() {
        gp[edx] = read(0xdee78u, gp[esp] + 0xd0u);
        gp[ecx] = read(0xdee7fu, gp[ebx] + 0x148u);
        at(0xdee85u);
        gp[ecx] = state.flags.right(gp[ecx], 3u, 4, false);
        at(0xdee88u);
        gp[ecx] = state.flags.logic(gp[ecx] & 0xffffff01u, 4);
        at(0xdee8eu);
        state.xmm[0] = state.xmm[5];
        push(0xdee91u, gp[eax]);

        gp[eax] = read(0xdee92u, gp[esp] + 0xa4u);
        push(0xdee99u, gp[edx]);
        gp[edx] = read(0xdee9au, gp[esp] + 0x60u);
        push(0xdee9eu, gp[eax]);
        gp[eax] = read(0xdee9fu, gp[esp] + 0x60u);
        push(0xdeea3u, gp[ecx]);
        gp[ecx] = read(0xdeea4u, gp[esp] + 0x54u);
        push(0xdeea8u, gp[edx]);
        gp[edx] = read(0xdeea9u, gp[ebx] + 0xb4u);
        push(0xdeeafu, gp[eax]);
        push(0xdeeb0u, 9u);

        at(0xdeeb2u);
        gp[ecx] = state.flags.plus(gp[ecx], 0x264u, 4);
        push(0xdeeb8u, gp[ecx]);
        push(0xdeeb9u, gp[edi]);
        gp[edi] = read(0xdeebau, gp[esp] + 0x168u);
        at(0xdeec1u);
        gp[eax] = gp[ebp];
        at(0xdeec3u);
        gp[ecx] = gp[esi];
        return call_site;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_RESPONSE_ARGUMENTS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    ResponseArguments arguments(state);
    if (!arguments.quiet())
        return 0;
    try {
        return arguments.run();
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_response_arguments
