#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_target_admission {
using namespace native_tu15_weapon_reload;

inline constexpr unsigned first_trigger = 0x2ccu, trigger_mode = 0x20cu;
inline constexpr unsigned behavior = 6u, charging_type = 0x18u;
inline constexpr unsigned charging = 2u, charge_behavior = 2u, target_charge_type = 1u;

// The shot caller supplies the stack override, while a plain query also
// requires the first trigger to be in its charging state.
template<class State>
void check(State &state) {
    Frame frame{state};
    auto &result = frame.gp[eax];
    auto &definition = frame.gp[ecx];
    auto &weapon = frame.gp[edx];
    auto &scratch = frame.gp[esi];
    const auto &stack = frame.gp[esp];
    auto &flags = frame.flags;

    definition = frame.read(0x10b4b0u, object_pool);
    weapon = frame.read(0x10b4b6u, definition + object_rows);
    definition = frame.read(0x10b4b9u, tag_pool);
    frame.at(0x10b4bfu);
    result = flags.logic(result & 0xffffu, 4);
    frame.at(0x10b4c4u);
    result *= object_stride / 4u;
    weapon = frame.read(0x10b4c7u, weapon + result * 4u + row_body);
    result = frame.read(0x10b4cbu, weapon);
    frame.at(0x10b4cdu);
    result = flags.logic(result & 0xffffu, 4);
    frame.at(0x10b4d2u);
    result = flags.shift(result, 4u, 4);
    definition = frame.read(0x10b4d5u, definition + result + row_body);
    frame.push(0x10b4d9u, scratch);
    scratch = frame.read(0x10b4dau, definition + triggers_count);
    frame.at(0x10b4e0u);
    state.set(eax, flags.logic(0u, 1), 1);
    frame.at(0x10b4e2u);
    flags.logic(scratch, 4);
    frame.pop(0x10b4e4u, esi);
    frame.at(0x10b4e5u);
    if (!flags.zf && flags.sf == flags.of) {
        flags.minus(frame.read(0x10b4e7u, stack + 4u, 1), result & 0xffu, 1);
        definition = frame.read(0x10b4ebu, definition + first_trigger);
        frame.at(0x10b4f1u);
        if (flags.zf) {
            flags.minus(frame.read(0x10b4f3u, weapon + trigger_mode, 1), charging, 1);
            frame.at(0x10b4fau);
            if (!flags.zf) {
                frame.finish(0x10b50cu, 4u);
                return;
            }
        }
        flags.minus(frame.read(0x10b4fcu, definition + behavior, 2), charge_behavior, 2);
        frame.at(0x10b501u);
        if (flags.zf) {
            flags.minus(frame.read(0x10b503u, definition + charging_type, 2), target_charge_type, 2);
            frame.at(0x10b508u);
            if (flags.zf) {
                frame.at(0x10b50au);
                state.set(eax, 1u, 1);
            }
        }
    }
    frame.finish(0x10b50cu, 4u);
}

} // namespace halo2::native_tu15_weapon_target_admission
