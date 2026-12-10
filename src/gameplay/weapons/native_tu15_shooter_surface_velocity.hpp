#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_shooter_surface_velocity {
using namespace native_tu15_weapon_reload;

inline constexpr std::uint32_t none = 0xffffffffu;
inline constexpr unsigned parent_handle = 0x14u, surface_flags = 0xc0u;
inline constexpr unsigned local_bytes = 0x14u;

template<class State>
void finish(State &state) {
    Frame frame{state};
    frame.pop(0x10f078u, ebp);
    frame.pop(0x10f079u, ebx);
    frame.at(0x10f07au);
    frame.gp[esp] = frame.flags.plus(frame.gp[esp], local_bytes, 4);
    frame.finish(0x10f07du, 12u);
}

// Resolve the root object and check whether it can supply surface velocity.
// A successful admission passes the original frame to the surface-table path.
template<class State>
bool admit(State &state) {
    Frame frame{state};
    auto &flags = frame.flags;
    auto &object = frame.gp[eax], &root = frame.gp[ecx], &rows = frame.gp[edx];
    auto &stack = frame.gp[esp];

    object = frame.read(0x10eeb0u, stack + 4u);
    frame.at(0x10eeb4u);
    stack = flags.minus(stack, local_bytes, 4);
    frame.push(0x10eeb7u, frame.gp[ebx]);
    frame.at(0x10eeb8u);
    root = flags.logic(none, 4);
    frame.at(0x10eebbu);
    flags.minus(object, none, 4);
    frame.push(0x10eebeu, frame.gp[ebp]);
    frame.gp[ebp] = frame.read(0x10eebfu, stack + 0x24u);
    frame.at(0x10eec3u);
    if (!flags.zf) {
        root = frame.read(0x10eec5u, object_pool);
        rows = frame.read(0x10eecbu, root + object_rows);
        frame.at(0x10eeceu);
        do {
            frame.at(0x10eed0u);
            root = object;
            frame.at(0x10eed2u);
            object = flags.logic(object & 0xffffu, 4);
            frame.at(0x10eed7u);
            object *= object_stride / 4u;
            object = frame.read(0x10eedau, rows + object * 4u + row_body);
            object = frame.read(0x10eedeu, object + parent_handle);
            frame.at(0x10eee1u);
            flags.minus(object, none, 4);
            frame.at(0x10eee4u);
        } while (object != none);
    }

    rows = frame.read(0x10eee6u, object_pool);
    object = frame.read(0x10eeecu, rows + object_rows);
    frame.at(0x10eeefu);
    root = flags.logic(root & 0xffffu, 4);
    frame.at(0x10eef5u);
    root *= object_stride / 4u;
    rows = frame.read(0x10eef8u, object + root * 4u + row_body);
    state.set(ecx, frame.read(0x10eefcu, rows + surface_flags, 2), 2);
    frame.at(0x10ef03u);
    state.set(ebx, state.reg(ecx, 1), 1);
    frame.at(0x10ef05u);
    state.set(eax, flags.logic(0u, 1), 1);
    frame.at(0x10ef07u);
    state.set(ebx, flags.right(state.reg(ebx, 1), 1u, 1, false), 1);
    frame.at(0x10ef09u);
    flags.logic(state.reg(ebx, 1) & 1u, 1);
    frame.store(0x10ef0cu, stack + 0x24u, 1, state.reg(eax, 1));
    frame.at(0x10ef10u);
    if (!flags.zf) return true;
    frame.at(0x10ef12u);
    state.set(ecx, flags.right(state.reg(ecx, 1), 2u, 1, false), 1);
    frame.at(0x10ef15u);
    flags.logic(state.reg(ecx, 1) & 1u, 1);
    frame.at(0x10ef18u);
    if (!flags.zf) return true;
    finish(state);
    return false;
}

} // namespace halo2::native_tu15_shooter_surface_velocity
