#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_reload {

template<class State, class Invoke>
void spend_reserve(State& state, Invoke&& invoke) {
    Frame frame{state};
    auto& [result, argument, row, destination, stack, owner, selector, spent] = frame.gp;
    auto& flags = frame.flags;
    constexpr unsigned frame_bytes = 8u, own_body = 0x10u, carrier_body = 0x14u;
    constexpr unsigned weapon_arg = 0x1cu, amount_arg = 0x20u, reserve_offset = 6u;
    constexpr unsigned equipped_unit = 0x154u, inventory = 0x218u;
    constexpr std::uint32_t none = 0xffffffffu;
    const auto call = [&](std::uint32_t target, std::uint32_t at, std::uint32_t resume) {
        frame.child(at, resume, [&](State& active) { invoke(active, target, at); });
    };
    const auto finish = [&](std::uint32_t first_pop, bool accepted) {
        frame.pop(first_pop, edi);
        frame.pop(first_pop + 1u, esi);
        frame.pop(first_pop + 2u, ebp);
        frame.at(first_pop + 3u);
        state.set(eax, accepted ? 1u : destination & 0xffu, 1);
        frame.pop(first_pop + 5u, ebx);
        frame.at(first_pop + 6u);
        stack = flags.plus(stack, frame_bytes, 4);
        frame.finish(first_pop + 9u, 8u);
    };

    frame.at(0x105c50u);
    stack = flags.minus(stack, frame_bytes, 4);
    argument = frame.read(0x105c53u, stack + 0xcu);
    row = frame.read(0x105c57u, object_pool);
    row = frame.read(0x105c5du, row + object_rows);
    frame.push(0x105c60u, destination);
    frame.push(0x105c61u, owner);
    frame.push(0x105c62u, selector);
    frame.at(0x105c63u);
    selector = result;
    frame.at(0x105c65u);
    result = argument;
    frame.at(0x105c67u);
    result = flags.logic(result & 0xffffu, 4);
    frame.at(0x105c6cu);
    result *= object_stride / 4u;
    result = frame.read(0x105c6fu, row + result * 4u + row_body);
    row = frame.read(0x105c73u, tag_pool);
    frame.store(0x105c79u, stack + own_body - 4u, 4, result);
    result = frame.read(0x105c7du, result);
    frame.at(0x105c7fu);
    result = flags.logic(result & 0xffffu, 4);
    frame.push(0x105c84u, spent);
    frame.at(0x105c85u);
    result = flags.shift(result, 4u, 4);
    owner = frame.read(0x105c88u, row + result + row_body);
    frame.push(0x105c8cu, 0u);
    frame.push(0x105c8eu, argument);
    frame.at(0x105c8fu);
    result = selector;
    call(0x1059c0u, 0x105c91u, 0x105c96u);
    frame.at(0x105c96u);
    spent = result;
    result = frame.read(0x105c98u, stack + weapon_arg);
    frame.at(0x105c9cu);
    state.set(ebx, flags.logic(0u, 1), 1);
    call(0x10b0f0u, 0x105c9eu, 0x105ca3u);
    const auto amount = frame.read(0x105ca3u, stack + amount_arg);
    flags.minus(spent, amount, 4);
    frame.at(0x105ca7u);
    if (si(spent) < si(amount)) { finish(0x105e8du, false); return; }

    frame.at(0x105cadu);
    spent = flags.logic(0u, 4);
    frame.at(0x105cafu);
    flags.logic(selector, 4);
    frame.at(0x105cb1u);
    if (si(selector) >= 0) {
        const auto count = frame.read(0x105cb3u, owner + magazines_count);
        flags.minus(selector, count, 4);
        frame.at(0x105cb9u);
        if (si(selector) < si(count)) {
            argument = frame.read(0x105cbbu, stack + own_body);
            spent = frame.read(0x105cbfu, stack + amount_arg);
            frame.at(0x105cc3u);
            result = selector;
            frame.at(0x105cc5u);
            result = flags.shift(result, 4u, 4);
            frame.at(0x105cc8u);
            row = result + argument + magazines;
            const auto reserve = short_word(frame.read(0x105ccfu, row + reserve_offset, 2));
            state.set(eax, std::uint16_t(reserve), 2);
            frame.at(0x105cd3u);
            argument = std::uint32_t(std::int32_t(reserve));
            frame.at(0x105cd6u);
            flags.minus(spent, argument, 4);
            frame.at(0x105cd8u);
            argument = std::uint32_t(std::min(si(spent), si(argument)));
            frame.at(0x105cdbu);
            spent = argument;
            frame.at(0x105cddu);
            result = flags.minus(result, argument, 4);
            frame.at(0x105cdfu);
            flags.logic(argument, 4);
            frame.store(0x105ce1u, row + reserve_offset, 2, std::uint16_t(result));
            frame.at(0x105ce5u);
            if (si(argument) > 0) {
                result = frame.read(0x105ce7u, stack + weapon_arg);
                call(0xb9390u, 0x105cebu, 0x105cf0u);
            }
        }
    }

    row = frame.read(0x105cf0u, stack + own_body);
    result = frame.read(0x105cf4u, row + equipped_unit);
    frame.at(0x105cfau);
    flags.minus(result, none, 4);
    frame.at(0x105cfdu);
    if (result == none) { finish(0x105e81u, true); return; }
    const auto inventory_amount = frame.read(0x105d03u, stack + amount_arg);
    flags.minus(spent, inventory_amount, 4);
    frame.at(0x105d07u);
    if (si(spent) >= si(inventory_amount)) { finish(0x105e81u, true); return; }
    owner = frame.read(0x105d0du, object_pool);
    argument = frame.read(0x105d13u, owner + object_rows);
    frame.at(0x105d16u);
    result = flags.logic(result & 0xffffu, 4);
    frame.at(0x105d1bu);
    result *= object_stride / 4u;
    result = frame.read(0x105d1eu, argument + result * 4u + row_body);
    frame.store(0x105d22u, stack + carrier_body, 4, result);

    const auto is_other_weapon = [&](std::uint32_t none_cmp, std::uint32_t none_branch,
        std::uint32_t self_read, std::uint32_t self_branch) {
        frame.at(none_cmp);
        flags.minus(result, none, 4);
        frame.at(none_branch);
        if (result == none) return false;
        const auto own_weapon = frame.read(self_read, stack + weapon_arg);
        flags.minus(result, own_weapon, 4);
        frame.at(self_branch);
        return result != own_weapon;
    };
    // Four retained inventory slots are visited in order, including duplicate
    // hand/item references. Only matching weapon definitions contribute.
    struct DebitSites { std::uint32_t subtract_spent, compare, select, test, branch, debit, store, add; };
    const auto take = [&](DebitSites sites, std::uint32_t donor_magazine) {
        frame.at(sites.subtract_spent);
        result = flags.minus(result, spent, 4);
        frame.at(sites.compare);
        flags.minus(result, row, 4);
        frame.at(sites.select);
        result = std::uint32_t(std::min(si(result), si(row)));
        frame.at(sites.test);
        flags.logic(result, 4);
        frame.at(sites.branch);
        if (si(result) <= 0) return;
        frame.at(sites.debit);
        argument = flags.minus(argument, result, 4);
        frame.store(sites.store, donor_magazine + reserve_offset, 2, std::uint16_t(argument));
        if (sites.add) {
            frame.at(sites.add);
            spent = flags.plus(spent, result, 4);
        }
    };
    result = frame.read(0x105d26u, result + inventory);
    if (is_other_weapon(0x105d2cu,0x105d2fu,0x105d31u,0x105d35u)) {
        destination = frame.read(0x105d37u, row);
        frame.at(0x105d39u);
        result = flags.logic(result & 0xffffu, 4);
        frame.at(0x105d3eu);
        result *= object_stride / 4u;
        argument = frame.read(0x105d41u, argument + result * 4u + row_body);
        result = frame.read(0x105d45u, argument);
        frame.at(0x105d47u);
        flags.minus(result, destination, 4);
        frame.at(0x105d49u);
        if (result == destination) {
            result = frame.read(0x105d4bu, stack + amount_arg);
            frame.at(0x105d4fu);
            row = selector;
            frame.at(0x105d51u);
            row = flags.shift(row, 4u, 4);
            frame.at(0x105d54u);
            destination = argument + row + magazines;
            state.set(ecx, frame.read(0x105d5bu, destination + reserve_offset, 2), 2);
            frame.at(0x105d5fu);
            row = std::uint32_t(std::int32_t(short_word(argument)));
            take({0x105d62u,0x105d64u,0x105d66u,0x105d69u,0x105d6bu,0x105d6du,0x105d6fu,0x105d73u}, destination);
        }
    }

    result = frame.read(0x105d75u, stack + carrier_body);
    result = frame.read(0x105d79u, result + inventory + 4u);
    if (is_other_weapon(0x105d7fu,0x105d82u,0x105d84u,0x105d88u)) {
        row = frame.read(0x105d8au, owner + object_rows);
        frame.at(0x105d8du);
        result = flags.logic(result & 0xffffu, 4);
        frame.at(0x105d92u);
        argument = result * (object_stride / 4u);
        result = frame.read(0x105d95u, row + argument * 4u + row_body);
        row = frame.read(0x105d99u, stack + own_body);
        argument = frame.read(0x105d9du, result);
        const auto own_definition = frame.read(0x105d9fu, row);
        flags.minus(argument, own_definition, 4);
        frame.at(0x105da1u);
        if (argument == own_definition) {
            frame.at(0x105da3u);
            argument = selector;
            frame.at(0x105da5u);
            argument = flags.shift(argument, 4u, 4);
            frame.at(0x105da8u);
            destination = argument + result + magazines;
            state.set(ecx, frame.read(0x105dafu, destination + reserve_offset, 2), 2);
            result = frame.read(0x105db3u, stack + amount_arg);
            frame.at(0x105db7u);
            row = std::uint32_t(std::int32_t(short_word(argument)));
            take({0x105dbau,0x105dbcu,0x105dbeu,0x105dc1u,0x105dc3u,0x105dc5u,0x105dc7u,0x105dcbu}, destination);
        }
    }

    row = frame.read(0x105dcdu, stack + carrier_body);
    result = frame.read(0x105dd1u, row + inventory + 8u);
    if (is_other_weapon(0x105dd7u,0x105ddau,0x105ddcu,0x105de0u)) {
        argument = frame.read(0x105de2u, owner + object_rows);
        frame.at(0x105de5u);
        result = flags.logic(result & 0xffffu, 4);
        frame.at(0x105deau);
        result *= object_stride / 4u;
        result = frame.read(0x105dedu, argument + result * 4u + row_body);
        argument = frame.read(0x105df1u, stack + own_body);
        row = frame.read(0x105df5u, result);
        const auto own_definition = frame.read(0x105df7u, argument);
        flags.minus(row, own_definition, 4);
        frame.at(0x105df9u);
        if (row == own_definition) {
            frame.at(0x105dfbu);
            row = selector;
            frame.at(0x105dfdu);
            row = flags.shift(row, 4u, 4);
            state.set(ecx, frame.read(0x105e00u, row + result + magazines + reserve_offset, 2), 2);
            frame.at(0x105e08u);
            destination = row + result + magazines;
            result = frame.read(0x105e0fu, stack + amount_arg);
            frame.at(0x105e13u);
            row = std::uint32_t(std::int32_t(short_word(argument)));
            take({0x105e16u,0x105e18u,0x105e1au,0x105e1du,0x105e1fu,0x105e21u,0x105e23u,0x105e27u}, destination);
        }
    }

    result = frame.read(0x105e29u, stack + carrier_body);
    result = frame.read(0x105e2du, result + inventory + 12u);
    if (is_other_weapon(0x105e33u,0x105e36u,0x105e38u,0x105e3cu)) {
        row = frame.read(0x105e3eu, owner + object_rows);
        frame.at(0x105e41u);
        result = flags.logic(result & 0xffffu, 4);
        frame.at(0x105e46u);
        argument = result * (object_stride / 4u);
        result = frame.read(0x105e49u, row + argument * 4u + row_body);
        row = frame.read(0x105e4du, stack + own_body);
        argument = frame.read(0x105e51u, result);
        const auto own_definition = frame.read(0x105e53u, row);
        flags.minus(argument, own_definition, 4);
        frame.at(0x105e55u);
        if (argument == own_definition) {
            frame.at(0x105e57u);
            selector = flags.shift(selector, 4u, 4);
            state.set(ecx, frame.read(0x105e5au, selector + result + magazines + reserve_offset, 2), 2);
            frame.at(0x105e62u);
            selector += result + magazines;
            result = frame.read(0x105e69u, stack + amount_arg);
            frame.at(0x105e6du);
            row = std::uint32_t(std::int32_t(short_word(argument)));
            take({0x105e70u,0x105e72u,0x105e74u,0x105e77u,0x105e79u,0x105e7bu,0x105e7du,0}, selector);
        }
    }
    finish(0x105e81u, true);
}

}
