#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_weapon_trigger_release_tu15 {

// The weapon datum arrives in EAX and the signed barrel index in CX. The
// two embedded barrel records preserve the hold bit while barrel mode is 1.
template<class State>
void release(State &state) {
    using physics_step_detail::r;
    using physics_step_detail::w;
    constexpr std::uint32_t object_pool = 0x4ecbd0u;
    constexpr std::uint32_t barrel_array = 0x1a4u;
    constexpr std::uint32_t barrel_bytes = 0x34u;
    constexpr std::uint32_t barrel_hold_flag = 0x40u;
    auto &datum_or_barrel = state.gp[0];
    auto &index_or_offset = state.gp[1];
    auto &headers_or_weapon = state.gp[2];
    auto &memory = state.memory;
    auto &flags = state.flags;

    const auto apply = [&] {
        const auto index = std::bit_cast<std::int16_t>(std::uint16_t(index_or_offset));
        state.instruction_literal(0x108040u);
        flags.logic(std::uint16_t(index), 2);
        state.instruction_literal(0x108043u);
        if (index < 0) return;
        state.instruction_literal(0x108045u);
        flags.minus(std::uint16_t(index), 2u, 2);
        state.instruction_literal(0x108049u);
        if (index >= 2) return;

        state.instruction_literal(0x10804bu);
        headers_or_weapon = r(memory, object_pool);
        state.instruction_literal(0x108051u);
        headers_or_weapon = r(memory, headers_or_weapon + 0x44u);
        state.instruction_literal(0x108054u);
        index_or_offset = std::uint32_t(index);
        state.instruction_literal(0x108057u);
        index_or_offset = flags.product(index_or_offset, barrel_bytes);
        state.instruction_literal(0x10805au);
        datum_or_barrel = flags.logic(datum_or_barrel & 0xffffu, 4);
        state.instruction_literal(0x10805fu);
        datum_or_barrel *= 3u;
        state.instruction_literal(0x108062u);
        headers_or_weapon = r(memory, headers_or_weapon + datum_or_barrel * 4u + 8u);
        state.instruction_literal(0x108066u);
        datum_or_barrel = headers_or_weapon + index_or_offset + barrel_array;
        state.instruction_literal(0x10806du);
        const auto mode = r(memory, datum_or_barrel + 1u, 1);
        flags.minus(mode, 1u, 1);
        state.instruction_literal(0x108071u);
        if (mode == 1u) return;
        state.instruction_literal(0x108073u);
        const auto address = datum_or_barrel + 4u;
        const auto barrel_flags = flags.logic(r(memory, address, 1) & ~barrel_hold_flag, 1);
        w(memory, state.observe, 0x108073u, address, 1, barrel_flags);
    };
    apply();
    state.instruction_literal(0x108077u);
    state.pop();
}

} // namespace halo2::native_weapon_trigger_release_tu15
