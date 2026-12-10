#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_deae0_linked_effect_return {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t entry = 0xdef41u;
constexpr std::uint32_t effect_call = 0xdef5fu;
constexpr std::uint32_t effect_return = 0xdef64u;
constexpr std::uint32_t effect_child = 0x1ee610u;
constexpr std::uint32_t returned = 1u;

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

    std::uint32_t read(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        const auto bits = physics_step_detail::r(state.memory,address,4);
        provider_returned = true;
        return bits;
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state,pc,value);
        provider_returned = true;
    }

    std::uint32_t pop() {
        const auto value = state.pop();
        provider_returned = true;
        return value;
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

    std::uint32_t finish() {
        at(effect_return);
        if (!state.try_pop_registers<edi,esi,ebp,ebx>(0xdef67u)) {
            gp[edi] = pop();
            at(0xdef65u); gp[esi] = pop();
            at(0xdef66u); gp[ebp] = pop();
            at(0xdef67u); gp[ebx] = pop();
        }
        at(0xdef68u); gp[esp] = state.flags.plus(gp[esp],0xfcu,4);
        at(0xdef6eu); state.pop(); gp[esp] += 8u;
        return returned;
    }

    template<class Invoke>
    std::uint32_t run(Invoke &invoke) {
        gp[ecx] = read(entry,gp[ebx]+0x2c4u);
        gp[edx] = read(0xdef47u,gp[esp]+0x110u);
        gp[edi] = read(0xdef4eu,gp[esp]+0x114u);
        const auto scalar = read(0xdef55u,gp[ebx]+0x3a0u);
        state.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(scalar)));
        push(0xdef5du,gp[ecx]);
        push(0xdef5eu,gp[edx]);
        push(effect_call,effect_return);
        invoke(effect_child,effect_call,false);
        return finish();
    }
};

template<class Invoke>
std::uint32_t run(WorldState &state, Invoke invoke) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_LINKED_EFFECT_RETURN");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    Frame frame(state);
    if (!frame.quiet())
        return 0;
    try {
        return frame.run(invoke);
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_deae0_linked_effect_return
