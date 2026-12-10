#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_flagged_effect_return {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t entry = 0xdef71u;
constexpr std::uint32_t call_site = 0xdef88u;
constexpr std::uint32_t child_entry = 0x1eea50u;
constexpr std::uint32_t child_return = 0xdef8du;
constexpr std::uint32_t returned = 1u;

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

    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width) {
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

    void pop_to(std::uint32_t site, unsigned reg) {
        at(site);
        gp[reg] = state.pop();
        provider_returned = true;
    }

    std::uint32_t finish() {
        at(child_return);
        if (!state.try_pop_registers<edi,esi,ebp,ebx>(0xdef90u)) {
            gp[edi] = state.pop();
            provider_returned = true;
            pop_to(0xdef8eu, esi);
            pop_to(0xdef8fu, ebp);
            pop_to(0xdef90u, ebx);
        }
        at(0xdef91u);
        gp[esp] = state.flags.plus(gp[esp], 0xfcu, 4);
        at(0xdef97u);
        state.pop();
        gp[esp] += 8u;
        return returned;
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

    template<class Dispatch>
    std::uint32_t run(Dispatch &dispatch) {
        state.set(edx, read(entry, gp[ebx] + 0x34bu, 1), 1);
        gp[ecx] = read(0xdef77u, gp[esp] + 0x114u, 4);
        at(0xdef7eu);
        state.flags.logic(state.reg(edx, 1), 1);
        at(0xdef80u);
        state.set(eax, !state.flags.zf, 1);
        push(0xdef83u, gp[eax]);
        push(0xdef84u, 1u);
        at(0xdef86u);
        gp[eax] = gp[esi];
        push(call_site, child_return);
        dispatch(child_entry, call_site, false);
        return finish();
    }
};

template<class Dispatch>
std::uint32_t run(WorldState &state, Dispatch dispatch) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_FLAGGED_EFFECT_RETURN");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run(dispatch);
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_flagged_effect_return
