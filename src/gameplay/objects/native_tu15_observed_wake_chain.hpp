#pragma once

#include "gameplay/objects/native_tu15_wake_chain_systems.hpp"
#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_observed_wake_chain {
using namespace native_tu15_weapon_reload;
namespace logic = native_wake_chain;

template<class State, class CallFrame = Frame<State>>
void wake(State &state) {
    CallFrame frame{state};
    auto &flags = frame.flags;
    auto &object = frame.gp[eax], &rows = frame.gp[ecx], &index = frame.gp[edx];
    auto &headers = frame.gp[esi];
    constexpr auto flag_offset = offsetof(logic::ObjectHeader, flags);

    frame.push(0xb9390u, frame.gp[ebx]);
    frame.at(0xb9391u);
    index = object;
    frame.push(0xb9393u, headers);
    headers = frame.read(0xb9394u, logic::globals::object_headers);
    rows = frame.read(0xb939au, headers + object_rows);
    frame.at(0xb939du);
    index = flags.logic(logic::handle_index(index), 4);
    frame.at(0xb93a3u);
    index *= object_stride / 4u;
    flags.logic(frame.read(0xb93a6u, rows + index * 4u + flag_offset, 1) & logic::header_flags::awake, 1);
    frame.at(0xb93abu);
    if (flags.zf) {
        frame.at(0xb93adu);
        flags.minus(object, logic::none, 4);
        frame.at(0xb93b0u);
        while (object != logic::none) {
            frame.at(0xb93b2u);
            object = flags.logic(logic::handle_index(object), 4);
            frame.at(0xb93b7u);
            object *= object_stride / 4u;
            frame.at(0xb93bau);
            object = flags.shift(object, 2u, 4);
            state.set(ebx, frame.read(0xb93bdu, rows + object + flag_offset, 1), 1);
            frame.at(0xb93c1u);
            rows += object + flag_offset;
            frame.at(0xb93c5u);
            const auto awake = flags.logic(state.reg(ebx, 1) | logic::header_flags::awake, 1);
            state.set(ebx, awake, 1);
            frame.store(0xb93c8u, rows, 1, awake);
            rows = frame.read(0xb93cau, headers + object_rows);
            object = frame.read(0xb93cdu, rows + object + row_body);
            object = frame.read(0xb93d1u, object + logic::object_parent);
            frame.at(0xb93d4u);
            flags.minus(object, logic::none, 4);
            frame.at(0xb93d7u);
        }
    }
    frame.pop(0xb93d9u, esi);
    frame.pop(0xb93dau, ebx);
    frame.finish(0xb93dbu, 0u);
}

} // namespace halo2::native_tu15_observed_wake_chain
