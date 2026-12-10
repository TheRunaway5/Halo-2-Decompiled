#pragma once

#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_instant_projectile_launch_tu15 {

inline constexpr std::uint32_t object_pool_address = 0x4ecbd0u;
inline constexpr std::uint32_t tag_table_address = 0x4f0414u;
inline constexpr std::uint32_t projectile_flags_offset = 0xbcu;
inline constexpr std::uint32_t instantaneous_motion_bit = 5u;
inline constexpr std::uint32_t launch_velocity_offset = 0x88u;
inline constexpr std::uint32_t velocity_size = 3u * sizeof(std::uint32_t);

// FF100 receives a projectile datum in ECX. Preserve the entry's volatile
// registers and flags while resolving the projectile and its definition.
template<class State>
bool prepare_projectile_motion(State &state) {
    using physics_contact_runtime_detail::r;
    auto &body = state.gp[0];
    const auto &projectile_datum = state.gp[1];
    auto &lookup = state.gp[2];
    auto &esp = state.gp[4];
    auto &tag_table = state.gp[6];
    auto &flags = state.flags;
    auto &memory = state.memory;

    state.instruction_literal(0xff100u);
    lookup = r(memory, object_pool_address);
    state.instruction_literal(0xff106u);
    lookup = r(memory, lookup + 0x44u);
    state.instruction_literal(0xff109u);
    body = projectile_datum;
    state.instruction_literal(0xff10bu);
    body = flags.logic(body & 0xffffu, 4);
    state.instruction_literal(0xff110u);
    body *= 3u;
    state.instruction_literal(0xff113u);
    body = r(memory, lookup + body * 4u + 8u);
    state.instruction_literal(0xff117u);
    lookup = r(memory, body);
    state.instruction_literal(0xff119u);
    lookup = flags.logic(lookup & 0xffffu, 4);
    state.instruction_literal(0xff11fu);
    esp = flags.minus(esp, velocity_size, 4);
    state.instruction_literal(0xff122u);
    lookup = flags.shift(lookup, 4u, 4);
    state.instruction_literal(0xff125u);
    state.push(0xff125u, tag_table);
    state.instruction_literal(0xff126u);
    tag_table = r(memory, tag_table_address);
    state.instruction_literal(0xff12cu);
    lookup = r(memory, tag_table + lookup + 8u);
    state.instruction_literal(0xff130u);
    lookup = r(memory, lookup + projectile_flags_offset);
    state.instruction_literal(0xff136u);
    lookup = flags.right(lookup, instantaneous_motion_bit, 4, false);
    state.instruction_literal(0xff139u);
    flags.logic(lookup & 1u, 1);
    state.instruction_literal(0xff13cu);
    tag_table = state.pop();
    state.instruction_literal(0xff13du);
    return !flags.zf;
}

// FDEB0 consumes the projectile datum and the local velocity pointer. The
// hitscan owner identifies this motion by the FF15C call and FF161 return.
template<class State>
void move_with_launch_velocity(State &state) {
    using physics_contact_runtime_detail::r;
    using physics_contact_runtime_detail::w;
    auto &velocity = state.gp[0];
    const auto &projectile_datum = state.gp[1];
    auto &component = state.gp[2];
    const auto &esp = state.gp[4];
    auto &memory = state.memory;

    state.instruction_literal(0xff13fu);
    velocity = state.flags.plus(velocity, launch_velocity_offset, 4);
    state.instruction_literal(0xff144u);
    component = r(memory, velocity);
    state.instruction_literal(0xff146u);
    w(memory, state.observe, 0xff146u, esp, 4, component);
    state.instruction_literal(0xff149u);
    component = r(memory, velocity + 4u);
    state.instruction_literal(0xff14cu);
    velocity = r(memory, velocity + 8u);
    state.instruction_literal(0xff14fu);
    w(memory, state.observe, 0xff14fu, esp + 4u, 4, component);
    state.instruction_literal(0xff153u);
    component = esp;
    state.instruction_literal(0xff156u);
    state.push(0xff156u, component);
    state.instruction_literal(0xff157u);
    state.push(0xff157u, projectile_datum);
    state.instruction_literal(0xff158u);
    w(memory, state.observe, 0xff158u, esp + 0x10u, 4, velocity);
    state.instruction_literal(0xff15cu);
    state.push(0xff15cu, 0xff161u);
    state.required(0xff15cu, 0xfdeb0u, false);
}

template<class State>
void run(State &state) {
    if (prepare_projectile_motion(state))
        move_with_launch_velocity(state);
    state.instruction_literal(0xff161u);
    state.gp[4] = state.flags.plus(state.gp[4], velocity_size, 4);
    state.instruction_literal(0xff164u);
    state.pop();
}

} // namespace halo2::native_instant_projectile_launch_tu15
