#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_reload {

template<class State>
void magazine_mode_is_two(State& state) {
    Frame frame{state};
    auto& [weapon, selector, rows, unused, stack, base, index, end] = frame.gp;
    auto& flags = frame.flags;
    selector = frame.read(0x107aa0u,object_pool);
    rows = frame.read(0x107aa6u,selector + object_rows);
    selector = std::uint32_t(std::int32_t(short_word(frame.read(0x107aa9u,stack + 4u,2))));
    frame.at(0x107aaeu); weapon = flags.logic(weapon & 0xffffu,4);
    frame.at(0x107ab3u); weapon *= object_stride / 4u;
    rows = frame.read(0x107ab6u,rows + weapon * 4u + row_body);
    frame.at(0x107abau); selector = flags.shift(selector,4,4);
    frame.at(0x107abdu); weapon = flags.logic(0u,4);
    flags.minus(frame.read(0x107abfu,rows + magazines + selector,2),2u,2);
    frame.at(0x107ac8u); state.set(eax,flags.zf,1);
    frame.finish(0x107acbu,4);
}

template<class State, class Effect, class RequestState, class Transition>
void chamber(State& state, Effect&& effect, RequestState&& request_state, Transition&& transition) {
    Frame frame{state};
    auto& [result, source, row, body, stack, raw_index, index, weapon] = frame.gp;
    auto& flags = frame.flags;
    source = frame.read(0x107d90u, object_pool);
    row = frame.read(0x107d96u, source + object_rows);
    frame.push(0x107d99u, body);
    frame.push(0x107d9au, raw_index);
    raw_index = frame.read(0x107d9bu, stack + 0xcu);
    frame.at(0x107d9fu);
    result = weapon;
    frame.at(0x107da1u);
    result = flags.logic(result & 0xffffu, 4);
    frame.at(0x107da6u);
    result *= object_stride / 4u;
    body = frame.read(0x107da9u, row + result * 4u + row_body);
    frame.push(0x107dadu, index);
    frame.at(0x107daeu);
    index = std::uint32_t(std::int32_t(short_word(raw_index)));
    frame.at(0x107db1u);
    result = index;
    frame.at(0x107db3u);
    result = flags.shift(result, 4u, 4);
    const auto current = short_word(frame.read(0x107db6u, body + magazines + result, 2));
    result = std::uint32_t(std::int32_t(current));
    frame.at(0x107dbeu);
    result = flags.minus(result, 0u, 4);
    frame.at(0x107dc1u);
    if (current != 0) {
        frame.at(0x107dc3u);
        result = flags.minus(result, 4u, 4);
        frame.at(0x107dc6u);
        if (current != 4) {
            frame.at(0x107dc8u);
            result = flags.increment(result, 4, true);
            frame.at(0x107dc9u);
        }
    }
    if (current == 0 || current == 5) {
        frame.at(0x107dcbu);
        result = weapon;
        frame.child(0x107dcdu, 0x107dd2u, idle);
        frame.at(0x107dd2u);
        const bool is_idle = flags.logic(result & 0xffu, 1) != 0;
        frame.at(0x107dd4u);
        if (is_idle) {
            source = frame.read(0x107dd6u, body);
            row = frame.read(0x107dd8u, tag_pool);
            frame.at(0x107ddeu);
            source = flags.logic(source & 0xffffu, 4);
            frame.at(0x107de4u);
            source = flags.shift(source, 4u, 4);
            result = frame.read(0x107de7u, row + source + row_body);
            row = frame.read(0x107debu, result + magazine_definitions);
            frame.at(0x107df1u);
            source = index;
            frame.at(0x107df3u);
            source = flags.product(index, magazine_definition_bytes);
            constexpr unsigned chamber_effect = 0x48u;
            result = frame.read(0x107df6u, row + source + chamber_effect);
            frame.push(0x107dfau, 0u);
            frame.push(0x107dfcu, 0u);
            frame.push(0x107dfeu, 0xffffffffu);
            frame.at(0x107e00u);
            source = weapon;
            frame.child(0x107e02u, 0x107e07u, effect);
            frame.push(0x107e07u, 0u);
            frame.at(0x107e09u);
            index = flags.plus(index, 3u, 4);
            frame.push(0x107e0cu, index);
            frame.push(0x107e0du, weapon);
            frame.child(0x107e0eu, 0x107e13u, request_state);
            frame.push(0x107e13u, raw_index);
            frame.push(0x107e14u, weapon);
            frame.at(0x107e15u);
            result = 6u;
            frame.child(0x107e1au, 0x107e1fu, transition);
        }
    }
    frame.pop(0x107e1fu, esi);
    frame.pop(0x107e20u, ebp);
    frame.pop(0x107e21u, ebx);
    frame.finish(0x107e22u, 4u);
}

template<class State, class Activity, class Transition>
void finish_reload(State& state, Activity&& activity, Transition&& transition) {
    Frame frame{state};
    auto& [result, source, body, weapon, stack, unused, index, unused2] = frame.gp;
    auto& flags = frame.flags;
    source = frame.read(0x107d30u, object_pool);
    body = frame.read(0x107d36u, source + object_rows);
    frame.push(0x107d39u, weapon);
    frame.at(0x107d3au);
    weapon = result;
    frame.at(0x107d3cu);
    result = flags.logic(result & 0xffffu, 4);
    frame.at(0x107d41u);
    source = std::uint32_t(std::int32_t(short_word(index)));
    frame.at(0x107d44u);
    result *= object_stride / 4u;
    body = frame.read(0x107d47u, body + result * 4u + row_body);
    frame.at(0x107d4bu);
    source = flags.shift(source, 4u, 4);
    frame.at(0x107d4eu);
    result = body + magazines + source;
    const auto fire = frame.read(0x107d55u, stack + 8u, 1);
    state.set(ecx, fire, 1);
    frame.at(0x107d59u);
    flags.logic(fire, 1);
    frame.at(0x107d5bu);
    bool announces = true;
    if (fire == 0) {
        const auto mode = frame.read(0x107d5du, result, 2);
        state.set(eax, mode, 2);
        frame.at(0x107d60u);
        flags.minus(mode, 3u, 2);
        frame.at(0x107d64u);
        if (mode == 3) {
            frame.push(0x107d66u, 12u);
            frame.at(0x107d68u);
        } else {
            frame.at(0x107d6au);
            flags.minus(mode, 4u, 2);
            frame.at(0x107d6eu);
            announces = mode != 4;
            if (announces) frame.push(0x107d70u, 0u);
        }
    } else frame.push(0x107d70u, 0u);
    if (announces) frame.child(0x107d72u, 0x107d77u, activity);
    frame.push(0x107d77u, index);
    frame.push(0x107d78u, weapon);
    frame.at(0x107d79u);
    result = 5u;
    frame.child(0x107d7eu, 0x107d83u, transition);
    frame.pop(0x107d83u, ebx);
    frame.finish(0x107d84u, 4u);
}

template<class State, class Invoke>
void tick_magazine(State& state, Invoke&& invoke) {
    Frame frame{state};
    auto& [result, weapon, row, scratch, stack, magazine, definition, selector] = frame.gp;
    auto& flags = frame.flags;
    constexpr unsigned frame_bytes = 12u, did_work = 0x13u, saved_body = 0x14u;
    constexpr unsigned saved_reserve = 0x18u, weapon_arg = 0x20u, magazine_arg = 0x24u;
    constexpr unsigned mode_ticks = 2u, recharge_carry = 0xau, transfer_time = 0xcu;
    constexpr unsigned input_flags = 0x16eu, definition_recharge = 4u;
    const auto call = [&](std::uint32_t target, std::uint32_t at, std::uint32_t resume) {
        frame.child(at, resume, [&](State& active) { invoke(active, target, at); });
    };
    const auto finish = [&](std::uint32_t read_pc, std::uint32_t first_pop) {
        state.set(eax, frame.read(read_pc, stack + did_work, 1), 1);
        frame.pop(first_pop, edi);
        frame.pop(first_pop + 1u, esi);
        frame.pop(first_pop + 2u, ebp);
        frame.pop(first_pop + 3u, ebx);
        frame.at(first_pop + 4u);
        stack = flags.plus(stack, frame_bytes, 4);
        frame.finish(first_pop + 7u, 8u);
    };
    frame.at(0x102d50u);
    stack = flags.minus(stack, frame_bytes, 4);
    weapon = frame.read(0x102d53u, stack + 0x10u);
    row = frame.read(0x102d57u, object_pool);
    row = frame.read(0x102d5du, row + object_rows);
    frame.push(0x102d60u, scratch);
    frame.push(0x102d61u, magazine);
    frame.push(0x102d62u, definition);
    frame.at(0x102d63u);
    result = weapon;
    frame.at(0x102d65u);
    result = flags.logic(result & 0xffffu, 4);
    frame.at(0x102d6au);
    result *= object_stride / 4u;
    result = frame.read(0x102d6du, row + result * 4u + row_body);
    frame.push(0x102d71u, selector);
    selector = frame.read(0x102d72u, stack + magazine_arg);
    frame.at(0x102d76u);
    row = selector;
    frame.at(0x102d78u);
    row = flags.shift(row, 4u, 4);
    frame.at(0x102d7bu);
    magazine = result + magazines + row;
    row = frame.read(0x102d82u, tag_pool);
    frame.store(0x102d88u, stack + saved_body, 4, result);
    result = frame.read(0x102d8cu, result);
    frame.at(0x102d8eu);
    definition = selector;
    frame.at(0x102d90u);
    definition = flags.product(definition, magazine_definition_bytes);
    frame.at(0x102d93u);
    result = flags.logic(result & 0xffffu, 4);
    frame.at(0x102d98u);
    result = flags.shift(result, 4u, 4);
    result = frame.read(0x102d9bu, row + result + row_body);
    definition = flags.plus(definition, frame.read(0x102d9fu, result + magazine_definitions), 4);

    const auto tries_recharge = short_word(frame.read(0x102da5u, definition + definition_recharge, 2));
    flags.minus(std::uint16_t(tries_recharge), 0u, 2);
    frame.store(0x102daau, stack + did_work, 1, 0u);
    frame.at(0x102dafu);
    if (tries_recharge > 0) {
        const auto loaded = short_word(frame.read(0x102db1u, magazine + loaded_offset, 2));
        state.set(ebx, std::uint16_t(loaded), 2);
        const auto capacity = short_word(frame.read(0x102db5u, definition + capacity_offset, 2));
        flags.minus(std::uint16_t(loaded), std::uint16_t(capacity), 2);
        frame.at(0x102db9u);
        if (loaded < capacity) {
            constexpr std::uint32_t game_time = 0x51df54u;
            result = std::uint32_t(std::int32_t(short_word(frame.read(0x102dbbu, definition + definition_recharge, 2))));
            weapon = frame.read(0x102dbfu, game_time);
            selector = std::uint32_t(std::int32_t(short_word(frame.read(0x102dc5u, weapon + 2u, 2))));
            frame.at(0x102dc9u);
            row = si(result) < 0 ? 0xffffffffu : 0u;
            frame.at(0x102dcau);
            state.quotient(selector, true);
            const auto carry = frame.read(0x102dccu, magazine + recharge_carry, 2);
            w(state.memory, state.observe, 0x102dccu, magazine + recharge_carry, 2,
                flags.plus(carry, std::uint16_t(row), 2));
            frame.at(0x102dd0u);
            scratch = flags.plus(scratch, result, 4);
            state.set(eax, frame.read(0x102dd2u, magazine + recharge_carry, 2), 2);
            frame.store(0x102dd6u, magazine + loaded_offset, 2, std::uint16_t(scratch));
            const auto ticks = frame.read(0x102ddau, weapon + 2u, 2);
            flags.minus(std::uint16_t(result), ticks, 2);
            frame.at(0x102ddeu);
            if (short_word(result) >= short_word(ticks)) {
                const auto count = frame.read(0x102de0u, magazine + loaded_offset, 2);
                w(state.memory, state.observe, 0x102de0u, magazine + loaded_offset, 2, flags.increment(count, 2, false));
                state.set(eax, flags.minus(std::uint16_t(result), frame.read(0x102de4u, weapon + 2u, 2), 2), 2);
                frame.store(0x102de8u, magazine + recharge_carry, 2, std::uint16_t(result));
            }
            state.set(eax, frame.read(0x102decu, definition + capacity_offset, 2), 2);
            const auto refreshed = frame.read(0x102df0u, magazine + loaded_offset, 2);
            flags.minus(refreshed, std::uint16_t(result), 2);
            frame.at(0x102df4u);
            if (short_word(refreshed) > short_word(result))
                frame.store(0x102df6u, magazine + loaded_offset, 2, std::uint16_t(result));
            result = frame.read(0x102dfau, stack + weapon_arg);
            call(0xb1f00u, 0x102dfeu, 0x102e03u);
            selector = frame.read(0x102e03u, stack + magazine_arg);
            weapon = frame.read(0x102e07u, stack + weapon_arg);
            frame.store(0x102e0bu, stack + did_work, 1u, 1u);
        }
    }

    struct Clock { unsigned offset; std::uint32_t clear, read, test, branch, subtract, store, work; };
    constexpr Clock clocks[] = {
        {mode_ticks,    0x102e10u, 0x102e12u, 0x102e16u, 0x102e19u, 0x102e1bu, 0x102e1cu, 0x102e20u},
        {transfer_time, 0x102e25u, 0x102e27u, 0x102e2bu, 0x102e2eu, 0x102e30u, 0x102e31u, 0x102e35u},
    };
    for (auto clock : clocks) {
        frame.at(clock.clear);
        result = flags.logic(0u, 4);
        result = frame.read(clock.read, magazine + clock.offset, 2);
        frame.at(clock.test);
        flags.logic(result, 2);
        frame.at(clock.branch);
        if (short_word(result) > 0) {
            frame.at(clock.subtract);
            result = flags.increment(result, 4, true);
            frame.store(clock.store, magazine + clock.offset, 2, std::uint16_t(result));
            frame.store(clock.work, stack + did_work, 1u, 1u);
        }
    }
    const auto mode = short_word(frame.read(0x102e3au, magazine, 2));
    state.set(eax, std::uint16_t(mode), 2);
    frame.at(0x102e3eu);
    flags.logic(std::uint16_t(mode), 2);
    frame.at(0x102e41u);
    if (mode != 0) frame.store(0x102e43u, stack + did_work, 1u, 1u);
    frame.at(0x102e48u);
    result = std::uint32_t(std::int32_t(mode));
    frame.at(0x102e4bu);
    result = flags.increment(result, 4, true);
    frame.at(0x102e4cu);
    flags.minus(result, 5u, 4);
    frame.at(0x102e4fu);
    if (result > 5u) { finish(0x102f87u, 0x102f8bu); return; }
    const auto route = frame.read(0x102e55u, 0x102f98u + result * 4u);

    if (route == 0x102f61u) {
        frame.push(0x102f61u, selector);
        frame.at(0x102f62u);
        selector = weapon;
        call(0x107d90u, 0x102f64u, 0x102f69u);
        finish(0x102f69u, 0x102f6du);
        return;
    }
    if (route == 0x102f77u) {
        const auto ticks = frame.read(0x102f77u, magazine + mode_ticks, 2);
        flags.minus(ticks, 0u, 2);
        frame.at(0x102f7cu);
        if (ticks == 0) {
            frame.push(0x102f7eu, selector);
            frame.push(0x102f7fu, weapon);
            frame.at(0x102f80u);
            result = flags.logic(0u, 4);
            call(0x10ab50u, 0x102f82u, 0x102f87u);
        }
        finish(0x102f87u, 0x102f8bu);
        return;
    }
    if (route == 0x102f87u) { finish(0x102f87u, 0x102f8bu); return; }
    if (route != 0x102e5cu) throw std::runtime_error("Unavailable original magazine tick mode");

    const auto ticks = frame.read(0x102e5cu, magazine + mode_ticks, 2);
    state.set(eax, ticks, 2);
    const auto transfer = frame.read(0x102e60u, magazine + transfer_time, 2);
    flags.minus(transfer, ticks, 2);
    frame.at(0x102e64u);
    if (short_word(transfer) > short_word(ticks)) frame.store(0x102e66u, magazine + transfer_time, 2, ticks);
    const auto pending_transfer = frame.read(0x102e6au, magazine + transfer_time, 2);
    flags.minus(pending_transfer, 0u, 2);
    frame.at(0x102e6fu);
    if (pending_transfer == 0) {
        frame.push(0x102e71u, weapon);
        call(0x107c60u, 0x102e72u, 0x102e77u);
        selector = frame.read(0x102e77u, stack + magazine_arg);
        weapon = frame.read(0x102e7bu, stack + weapon_arg);
    }
    const auto pending_completion = frame.read(0x102e7fu, magazine + mode_ticks, 2);
    flags.minus(pending_completion, 0u, 2);
    frame.at(0x102e84u);
    if (pending_completion != 0) { finish(0x102f87u, 0x102f8bu); return; }

    frame.push(0x102e8au, 0u);
    frame.push(0x102e8cu, weapon);
    frame.at(0x102e8du);
    result = selector;
    call(0x1059c0u, 0x102e8fu, 0x102e94u);
    const auto completed_mode = frame.read(0x102e94u, magazine, 2);
    flags.minus(completed_mode, 1u, 2);
    frame.store(0x102e99u, stack + saved_reserve, 4, result);
    frame.push(0x102e9du, selector);
    frame.at(0x102e9eu);
    if (completed_mode == 1u) {
        scratch = frame.read(0x102ea0u, stack + magazine_arg);
        frame.push(0x102ea4u, scratch);
        frame.at(0x102ea5u);
        result = flags.logic(0u, 4);
        call(0x10ab50u, 0x102ea7u, 0x102eacu);
        frame.at(0x102eacu);
    } else {
        weapon = frame.read(0x102eaeu, stack + magazine_arg);
        frame.push(0x102eb2u, weapon);
        frame.at(0x102eb3u);
        result = 4u;
        call(0x10ab50u, 0x102eb8u, 0x102ebdu);
        scratch = frame.read(0x102ebdu, stack + weapon_arg);
    }

    row = frame.read(0x102ec1u, stack + saved_body);
    state.set(eax, frame.read(0x102ec5u, row + input_flags, 1), 1);
    frame.at(0x102ecbu);
    state.set(eax, flags.right(result & 0xffu, 1u, 1, false), 1);
    frame.at(0x102ecdu);
    const bool primary_requested = flags.logic(result & 1u, 1) != 0;
    frame.at(0x102ecfu);
    bool primary = false;
    if (primary_requested) {
        frame.push(0x102ed1u, 1u);
        frame.push(0x102ed3u, 0u);
        frame.push(0x102ed5u, scratch);
        call(0x107610u, 0x102ed6u, 0x102edbu);
        frame.at(0x102edbu);
        primary = flags.logic(result & 0xffu, 1) != 0;
        frame.store(0x102eddu, stack + magazine_arg, 1, 1u);
        frame.at(0x102ee2u);
    }
    if (!primary) frame.store(0x102ee4u, stack + magazine_arg, 1, 0u);
    weapon = frame.read(0x102ee9u, stack + saved_body);
    state.set(edx, frame.read(0x102eedu, weapon + input_flags, 1), 1);
    frame.at(0x102ef3u);
    state.set(edx, flags.right(row & 0xffu, 2u, 1, false), 1);
    frame.at(0x102ef6u);
    const bool secondary_requested = flags.logic(row & 1u, 1) != 0;
    frame.at(0x102ef9u);
    bool secondary = false;
    if (secondary_requested) {
        frame.push(0x102efbu, 1u);
        frame.push(0x102efdu, 1u);
        frame.push(0x102effu, scratch);
        call(0x107610u, 0x102f00u, 0x102f05u);
        frame.at(0x102f05u);
        secondary = flags.logic(result & 0xffu, 1) != 0;
        frame.at(0x102f07u);
        if (secondary) {
            frame.at(0x102f09u);
            state.set(ebx, 1u, 1);
            frame.at(0x102f0bu);
        }
    }
    if (!secondary) {
        frame.at(0x102f0du);
        state.set(ebx, flags.logic(0u, 1), 1);
    }

    const auto restart = [&] {
        result = frame.read(0x102f0fu, stack + saved_reserve);
        frame.at(0x102f13u);
        flags.logic(result, 4);
        frame.at(0x102f15u);
        if (si(result) <= 0) return false;
        const auto loaded = frame.read(0x102f17u, magazine + loaded_offset, 2);
        state.set(eax, loaded, 2);
        const auto capacity = frame.read(0x102f1bu, definition + capacity_offset, 2);
        flags.minus(loaded, capacity, 2);
        frame.at(0x102f1fu);
        if (short_word(loaded) >= short_word(capacity)) return false;
        const auto discard = flags.logic(frame.read(0x102f21u, definition, 1) & 1u, 1);
        frame.at(0x102f24u);
        if (discard) return false;
        const auto primary_admitted = frame.read(0x102f26u, stack + magazine_arg, 1);
        state.set(eax, primary_admitted, 1);
        frame.at(0x102f2au);
        flags.logic(primary_admitted, 1);
        frame.at(0x102f2cu);
        if (primary_admitted) return false;
        frame.at(0x102f2eu);
        flags.logic(scratch & 0xffu, 1);
        frame.at(0x102f30u);
        if (scratch & 0xffu) return false;
        weapon = frame.read(0x102f32u, stack + weapon_arg);
        frame.push(0x102f36u, selector);
        frame.push(0x102f37u, weapon);
        call(0x102c70u, 0x102f38u, 0x102f3du);
        frame.at(0x102f3du);
        const bool repeated = flags.logic(result & 0xffu, 1) != 0;
        frame.at(0x102f3fu);
        return repeated;
    };
    if (restart()) { finish(0x102f87u, 0x102f8bu); return; }

    state.set(ecx, frame.read(0x102f41u, stack + magazine_arg, 1), 1);
    result = frame.read(0x102f45u, stack + weapon_arg);
    frame.at(0x102f49u);
    state.set(ebx, flags.logic((scratch | weapon) & 0xffu, 1), 1);
    frame.at(0x102f4bu);
    definition = selector;
    frame.push(0x102f4du, scratch);
    call(0x107d30u, 0x102f4eu, 0x102f53u);
    finish(0x102f53u, 0x102f57u);
}

}
