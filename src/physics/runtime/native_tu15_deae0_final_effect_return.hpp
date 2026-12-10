#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_deae0_final_effect_return {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

template<std::uint32_t Pc>
inline void instruction(WorldState &state) {
    const auto *cursor = state.immutable_cursor.cursor;
    if (cursor && !(cursor->first_trace && *cursor->first_trace) &&
        !(cursor->second_trace && *cursor->second_trace)) {
        *cursor->position = Pc;
        return;
    }
    if (state.instruction_cursor || state.services.instruction)
        state.instruction_literal(Pc);
}

template<unsigned Register,std::uint32_t Pc>
inline void pop_register(WorldState &state) {
    instruction<Pc>(state);
    state.gp[Register] = state.pop();
}

template<class State,class Child>
inline bool run(State &state,Child child) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_FINAL_EFFECT_RETURN");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return false;

    instruction<0xdef2fu>(state);
    native_two_bone_solve::push_word(state,0xdef2fu,0xdef34u);
    child(state);

    if (!state.template try_pop_registers<edi,esi,ebp,ebx>(0xdef37u)) {
        pop_register<edi,0xdef34u>(state);
        pop_register<esi,0xdef35u>(state);
        pop_register<ebp,0xdef36u>(state);
        pop_register<ebx,0xdef37u>(state);
    }
    instruction<0xdef38u>(state);
    state.gp[esp] = state.flags.plus(state.gp[esp],0xfcu,4);
    instruction<0xdef3eu>(state);
    state.pop();
    state.gp[esp] += 8u;
    return true;
}
} // namespace halo2::native_deae0_final_effect_return
