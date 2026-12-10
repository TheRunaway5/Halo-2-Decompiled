#pragma once

#include "physics/runtime/physics_step_internal.hpp"

namespace halo2::native_tu15_biped_impulse_component {

// ECX holds the Havok component pool. EAX holds the attachment root's
// component datum, and ESI becomes the selected component row for Phantom.
template<class State>
bool resolve(State &state) {
    using physics_step_detail::r;
    enum Register { eax, ecx, ebx = 3, ebp = 5, esi = 6 };
    constexpr std::uint32_t pool_row_array = 0x44u;
    constexpr std::uint32_t component_stride = 0xa0u;
    const auto mark = [&](std::uint32_t update) {
        const auto pc = state.image == SourcePhysicsContactImage::TitleUpdate15 ? update : update - 0x5270u;
        if (state.services.instruction) state.services.instruction(pc);
    };
    auto &registers = state.gp;
    mark(0x1cd894u);
    const auto index = registers[eax] = state.flags.logic(registers[eax] & 0xffffu, 4);
    mark(0x1cd899u);
    registers[esi] = index * (component_stride >> 5u);
    mark(0x1cd89cu);
    registers[eax] = r(state.memory, registers[ecx] + pool_row_array, 4);
    mark(0x1cd89fu);
    registers[esi] = state.flags.shift(registers[esi], 5u, 4);
    mark(0x1cd8a2u);
    registers[esi] = state.flags.plus(registers[esi], registers[eax], 4);
    mark(0x1cd8a4u);
    state.flags.minus(registers[ebx], registers[ebp], 4);
    mark(0x1cd8a6u);
    return state.flags.zf;
}

} // namespace halo2::native_tu15_biped_impulse_component
