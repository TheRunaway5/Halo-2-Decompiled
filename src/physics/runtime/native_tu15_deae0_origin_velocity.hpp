#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_origin_velocity {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t continuation = 0xdf03du;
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

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state, site, value);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        if (state.active_mmx)
            return false;
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    template<class Origin, class Velocity>
    std::uint32_t run(Origin &origin, Velocity &velocity) {
        at(0xdf022u);
        gp[esi] = gp[esp] + 0x8cu;
        at(0xdf029u);
        gp[eax] = gp[edi];
        push(0xdf02bu, 0xdf030u);
        origin();
        push(0xdf030u, 0u);
        at(0xdf032u);
        gp[ecx] = gp[esp] + 0x40u;
        at(0xdf036u);
        gp[eax] = gp[ebp];
        push(0xdf038u, continuation);
        velocity();
        return continuation;
    }
};

template<class Origin, class Velocity>
std::uint32_t run(WorldState &state, Origin origin, Velocity velocity) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_ORIGIN_VELOCITY");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run(origin, velocity);
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_origin_velocity
