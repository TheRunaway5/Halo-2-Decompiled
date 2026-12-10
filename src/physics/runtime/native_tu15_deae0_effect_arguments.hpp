#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <cstdlib>

namespace halo2::native_deae0_effect_arguments {
using physics_world_runtime_detail::WorldState;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;

constexpr std::uint32_t continuation = 0xdee73u;
struct Resume { std::uint32_t site; };

class EffectArguments {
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

    std::uint32_t read(std::uint32_t site, std::uint32_t address, unsigned width = 4) {
        at(site);
        const auto value = physics_step_detail::r(state.memory, address, width);
        provider_returned = true;
        return value;
    }

    void write(std::uint32_t site, std::uint32_t offset, std::uint32_t value, unsigned width) {
        at(site);
        physics_step_detail::w(state.memory, state.observe, site, gp[esp] + offset, width, value);
        provider_returned = true;
    }

    void push(std::uint32_t site, std::uint32_t value) {
        at(site);
        native_two_bone_solve::push_word(state, site, value);
        provider_returned = true;
    }

public:
    explicit EffectArguments(WorldState &s) : state(s) {}

    bool quiet() const {
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            WorldState::has_literal_service_sites(*cursor) && (!state.observe || cursor->observation_only_stores) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t run() {
        auto &flags = state.flags;
        gp[eax] = read(0xdedadu, gp[ebp] + 0x7cu);
        at(0xdedb0u);
        flags.minus(gp[eax], 0x900000eu, 4);
        at(0xdedb5u);
        if (!flags.zf) {
            at(0xdedb7u);
            flags.minus(gp[eax], 0xa00000fu, 4);
            write(0xdedbcu, 0x28u, 0, 1);
            at(0xdedc1u);
        }
        if (flags.zf)
            write(0xdedc3u, 0x28u, 1, 1);

        gp[eax] = read(0xdedc8u, 0x52be68u);
        gp[ecx] = read(0xdedcdu, gp[eax]);
        state.set(edx, read(0xdedcfu, gp[ebx] + 0x348u, 1), 1);
        state.set(eax, read(0xdedd5u, gp[ebx] + 0xc0u, 2), 2);
        write(0xdeddcu, 0xacu, gp[ecx], 4);
        at(0xdede3u);
        state.set(edx, flags.right(state.reg(edx, 1), 1u, 1, false), 1);
        at(0xdede5u);
        state.set(edx, flags.logic(state.reg(edx, 1) & 1u, 1), 1);
        at(0xdede8u);
        state.set(ecx, state.reg(eax, 1, 8), 1);
        at(0xdedeau);
        state.set(ecx, flags.logic(state.reg(ecx, 1) & 1u, 1), 1);
        write(0xdededu, 0xa4u, state.reg(edx, 1), 1);
        gp[edx] = read(0xdedf4u, gp[esp] + 0x70u);
        write(0xdedf8u, 0xa0u, state.reg(ecx, 1), 1);
        state.set(ecx, read(0xdedffu, gp[edx], 1), 1);
        gp[edx] = read(0xdee01u, gp[esp] + 0x9cu);
        push(0xdee08u, gp[edx]);
        at(0xdee09u);
        state.set(eax, flags.right(state.reg(eax, 1), 6u, 1, false), 1);
        at(0xdee0cu);
        state.set(eax, flags.logic(state.reg(eax, 1) & 1u, 1), 1);
        at(0xdee0eu);
        state.set(ecx, flags.right(state.reg(ecx, 1), 2u, 1, false), 1);
        at(0xdee11u);
        state.set(ecx, flags.logic(state.reg(ecx, 1) & 1u, 1), 1);
        write(0xdee14u, 0x28u, state.reg(eax, 1), 1);
        write(0xdee18u, 0x74u, state.reg(ecx, 1), 1);

        at(0xdee1cu);
        gp[eax] = gp[esp] + 0x40u;
        push(0xdee20u, gp[eax]);
        at(0xdee21u);
        gp[ecx] = gp[esp] + 0x88u;
        push(0xdee28u, gp[ecx]);
        at(0xdee29u);
        gp[edx] = gp[ebx] + 0x150u;
        push(0xdee2fu, gp[edx]);
        at(0xdee30u);
        gp[eax] = gp[ebx] + 0x7cu;
        push(0xdee33u, gp[eax]);
        at(0xdee34u);
        gp[ecx] = gp[ebx] + 0x70u;
        push(0xdee37u, gp[ecx]);
        gp[ecx] = read(0xdee38u, gp[esp] + 0xb0u);
        at(0xdee3fu);
        gp[edx] = gp[esp] + 0x8cu;
        push(0xdee46u, gp[edx]);
        gp[edx] = read(0xdee47u, gp[esp] + 0xc8u);
        at(0xdee4eu);
        gp[eax] = gp[ebx] + 0x1b0u;
        push(0xdee54u, gp[eax]);
        push(0xdee55u, gp[ecx]);
        gp[ecx] = read(0xdee56u, gp[esp] + 0xc8u);
        push(0xdee5du, gp[edx]);
        state.set(edx, read(0xdee5eu, gp[ebx] + 0x39du, 1), 1);
        at(0xdee64u);
        flags.logic(state.reg(edx, 1), 1);
        at(0xdee66u);
        state.set(eax, !flags.zf, 1);
        at(0xdee69u);
        gp[esi] = gp[ebx] + 0x3dcu;
        push(0xdee6fu, gp[eax]);
        push(0xdee70u, gp[ecx]);
        at(0xdee71u);
        gp[eax] = gp[edi];
        return continuation;
    }
};

inline std::uint32_t run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_EFFECT_ARGUMENTS");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return 0;
    EffectArguments arguments(state);
    if (!arguments.quiet())
        return 0;
    try {
        return arguments.run();
    } catch (Resume next) {
        return next.site;
    }
}
} // namespace halo2::native_deae0_effect_arguments
