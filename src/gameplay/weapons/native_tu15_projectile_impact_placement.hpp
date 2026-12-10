#pragma once

#include "gameplay/weapons/native_tu15_projectile_collision_vector.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

#include <cstdlib>

namespace halo2::native_projectile_impact_placement {

using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esp;

struct Resume { std::uint32_t pc; };

class Frame {
    WorldState &state;
    decltype(WorldState::gp) &gp = state.gp;
    const WorldState::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet())
            throw Resume{pc};
        provider_returned = false;
        if (position)
            *position = pc;
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
        provider_returned = true;
    }

public:
    explicit Frame(WorldState &s) : state(s) {}

    bool quiet() const {
        return native_projectile_collision_vector::Frame::quiet(state, cursor, position);
    }

    std::uint32_t prepare_placement() {
        at(0xfe4b9u);
        gp[ecx] = physics_step_detail::r(state.memory, gp[esp] + 0x12cu, 4);
        provider_returned = true;
        push(0xfe4c0u, 0u);
        push(0xfe4c2u, 0u);
        push(0xfe4c4u, gp[ecx]);
        at(0xfe4c5u);
        gp[edx] = gp[esp] + 0x70u;
        at(0xfe4c9u);
        gp[ecx] = gp[esp] + 0x90u;
        at(0xfe4d0u);
        gp[eax] = state.flags.logic(0u, 4);
        push(0xfe4d2u, 0xfe4d7u);
        return 0xb95d0u;
    }

    std::uint32_t continue_motion() {
        at(0xfe4d7u);
        state.xmm[3] = _mm_setzero_ps();
        at(0xfe4dau);
        return 0xfe4e5u;
    }

    std::uint32_t continue_gate() {
        at(0xfe4dcu);
        state.xmm[3] = _mm_setzero_ps();
        at(0xfe4dfu);
        return 0xfe4ebu;
    }
};

inline std::uint32_t run(WorldState &state, std::uint32_t (Frame::*phase)()) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_IMPACT_PLACEMENT");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return (frame.*phase)();
    } catch (Resume next) {
        return next.pc;
    }
}

} // namespace halo2::native_projectile_impact_placement
