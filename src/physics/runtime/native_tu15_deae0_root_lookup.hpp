#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_root_lookup {
using physics_world_runtime_detail::WorldState;
struct Resume { std::uint32_t site; };

class RootLookup {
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

public:
    explicit RootLookup(WorldState &s) : state(s) {}

    bool quiet() const {
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    template <class Invoke>
    std::uint32_t run(Invoke invoke) {
        at(0xdeff4u);
        gp[1] = gp[7];
        at(0xdeff6u);
        native_two_bone_solve::push_word(state, 0xdeff6u, 0xdeffbu);
        invoke();
        provider_returned = true;

        at(0xdeffbu);
        gp[5] = gp[0];
        at(0xdeffdu);
        gp[0] = state.flags.logic(gp[0] & 0xffffu, 4);
        at(0xdf002u);
        gp[2] = gp[0] * 3u;
        gp[0] = read(0xdf005u, 0x4ecbd0u);
        gp[1] = read(0xdf00au, gp[0] + 0x44u);
        gp[0] = read(0xdf00du, gp[1] + gp[2] * 4u + 8u);
        state.flags.minus(read(0xdf011u, gp[0] + 0xb4u), 0xffffffffu, 4);
        at(0xdf018u);
        physics_step_detail::w(state.memory, state.observe, 0xdf018u, gp[4] + 0x24u, 4, gp[0]);
        provider_returned = true;
        at(0xdf01cu);
        return state.flags.zf ? 0xdf4b1u : 0xdf022u;
    }
};

template <class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_ROOT_LOOKUP");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    RootLookup lookup(state);
    if (!lookup.quiet())
        return 0;
    try {
        return lookup.run(invoke);
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_root_lookup
