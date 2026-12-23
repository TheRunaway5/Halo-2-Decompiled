#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"
#include "physics/runtime/native_tu15_frame_wake_chain.hpp"

namespace halo2::native_tu15_weapon_reload {

inline void activity_symbol(WorldState& state) {
    Frame frame{state};
    auto& result = frame.gp[eax];
    auto& action = frame.gp[ecx];
    auto& flags = frame.flags;
    frame.at(0x169493u);
    action = std::uint32_t(std::int32_t(short_word(action)));
    frame.at(0x169496u);
    result = flags.logic(0xffffffffu, 4);
    frame.at(0x169499u);
    flags.minus(action, 0x28u, 4);
    frame.at(0x16949cu);
    if (action > 0x28u) { frame.finish(0x16957au, 0u); return; }

    constexpr std::uint32_t table = 0x16957bu, first_symbol = 0x1694a9u, absent = 0x16957au;
    constexpr std::array<std::uint32_t, 35> symbols{
        0x400000cu, 0x6000006u, 0x6000007u, 0x900006au, 0x900006bu,
        0x8000063u, 0x9000062u, 0xc000064u, 0xb000065u, 0xb000067u,
        0xb00006du, 0x8000071u, 0xc0005aeu, 0x150005afu, 0x140005b0u,
        0xb0005b1u, 0x500000au, 0x8000025u, 0x5000024u, 0x1000006eu,
        0xd000021u, 0x1000006cu, 0xc000073u, 0x11000074u, 0xc000075u,
        0x11000076u, 0xc000077u, 0xe000607u, 0xe000608u, 0xe000609u,
        0xe00060au, 0xa0005bbu, 0xb0005b2u, 0x130005bcu, 0x140005b3u,
    };
    const auto route = frame.read(0x1694a2u, table + action * 4u);
    if (route == absent) { frame.finish(route, 0u); return; }
    const auto index = (route - first_symbol) / 6u;
    if (index >= symbols.size() || route != first_symbol + index * 6u)
        throw std::runtime_error("Unavailable original weapon activity symbol");
    frame.at(route);
    result = symbols[index];
    frame.finish(route + 5u, 0u);
}

template<class State, class Notify, class Parent, class Alternate, class Animate, class Equipment>
void request_state(State& state, Notify&& notify, Parent&& parent,
    Alternate&& alternate, Animate&& animate, Equipment&& equipment) {
    Frame frame{state};
    auto& [result, weapon, scratch, accepted, stack, weapon_index, animation, owner] = frame.gp;
    auto& flags = frame.flags;
    constexpr unsigned weapon_mode = 0x178u, animation_offset = 0x12au;
    constexpr unsigned item_flags = 0x12cu, equipped_unit = 0x154u;
    constexpr std::uint32_t none = 0xffffffffu;
    const auto finish = [&] {
        frame.pop(0x10aadcu, edi);
        frame.pop(0x10aaddu, esi);
        frame.pop(0x10aadeu, ebp);
        frame.at(0x10aadfu);
        state.set(eax, accepted & 0xffu, 1);
        frame.pop(0x10aae1u, ebx);
        frame.pop(0x10aae2u, ecx);
        frame.finish(0x10aae3u, 12u);
    };
    frame.push(0x10a980u, weapon);
    weapon = frame.read(0x10a981u, stack + 8u);
    frame.push(0x10a985u, accepted);
    frame.push(0x10a986u, weapon_index);
    frame.push(0x10a987u, animation);
    frame.at(0x10a988u);
    result = weapon;
    frame.at(0x10a98au);
    result = flags.logic(weapon & 0xffffu, 4);
    frame.at(0x10a98fu);
    weapon_index = result * (object_stride / 4u);
    frame.push(0x10a992u, owner);
    owner = frame.read(0x10a993u, object_pool);
    result = frame.read(0x10a999u, owner + object_rows);
    frame.at(0x10a99cu);
    weapon_index = flags.shift(weapon_index, 2u, 4);
    animation = frame.read(0x10a99fu, result + weapon_index + row_body);
    frame.at(0x10a9a3u);
    result = weapon;
    frame.store(0x10a9a5u, stack + 0x10u, 4, animation);
    frame.at(0x10a9a9u);
    state.set(ebx, flags.logic(0u, 1), 1);
    if (!native_frame_wake_chain::transfer_live(state, 0x10a9abu, 0x10a9b0u, result))
        frame.child(0x10a9abu, 0x10a9b0u, notify);

    const auto force = frame.read(0x10a9b0u, stack + 0x20u, 1);
    state.set(eax, force, 1);
    frame.at(0x10a9b4u);
    flags.logic(force, 1);
    frame.at(0x10a9b6u);
    if (force == 0) {
        result = frame.read(0x10a9b8u, animation + weapon_mode);
        frame.at(0x10a9beu);
        flags.logic(result, 4);
        frame.at(0x10a9c0u);
        if (result != 0) {
            frame.at(0x10a9c2u);
            if (si(result) < 0) { finish(); return; }
            frame.at(0x10a9c8u);
            flags.minus(result, 2u, 4);
            frame.at(0x10a9cbu);
            if (si(result) > 2) { finish(); return; }
            const auto requested = frame.read(0x10a9d1u, stack + 0x1cu);
            flags.minus(requested, result, 4);
            const bool advances_mode = si(requested) >= si(result);
            frame.at(0x10a9d5u);
            state.set(eax, advances_mode, 1);
            frame.at(0x10a9d8u);
            flags.logic(advances_mode, 1);
            frame.at(0x10a9dau);
            if (!advances_mode) { finish(); return; }
        }
    }

    weapon = frame.read(0x10a9e0u, owner + object_rows);
    result = frame.read(0x10a9e3u, weapon + weapon_index + row_body);
    const auto active_animation = frame.read(0x10a9e7u, result + animation_offset, 2);
    flags.minus(active_animation, 0xffffu, 2);
    frame.at(0x10a9efu);
    if (active_animation != 0xffffu) {
        const auto offset = short_word(frame.read(0x10a9f5u, animation + animation_offset, 2));
        result = std::uint32_t(std::int32_t(offset));
        scratch = frame.read(0x10a9fcu, stack + 0x1cu);
        frame.at(0x10aa00u);
        result = flags.plus(result, animation, 4);
        frame.store(0x10aa02u, stack + 0x20u, 4, result);
        constexpr std::uint32_t animation_table = 0x10ab20u, first_animation = 0x10aa0du;
        constexpr std::array<std::uint32_t, 9> animations{
            0x400000cu, 0x6000006u, 0x6000007u, 0x9000004u, 0x9000005u,
            0x8000002u, 0x9000009u, 0x5000024u, 0x8000025u,
        };
        const auto route = frame.read(0x10aa06u, animation_table + scratch * 4u);
        const auto animation_index = (route - first_animation) / 7u;
        if (animation_index >= animations.size() || route != first_animation + animation_index * 7u)
            throw std::runtime_error("Unavailable original weapon state animation");
        frame.at(route);
        animation = animations[animation_index];
        if (animation_index + 1 < animations.size()) frame.at(route + 5u);
        frame.at(0x10aa4au);
        flags.minus(animation, animations.front(), 4);
        frame.at(0x10aa50u);
        accepted = 0x82u;
        frame.at(0x10aa55u);
        if (animation == animations.front()) {
            frame.at(0x10aa57u);
            accepted = 0x96u;
        }
        constexpr std::uint32_t ordinary_variant = 0x7000001u, alternate_variant = 0x400054bu;
        result = frame.read(0x10aa5cu, stack + 0x18u);
        frame.at(0x10aa60u);
        owner = ordinary_variant;
        frame.child(0x10aa65u, 0x10aa6au, parent);
        frame.at(0x10aa6au);
        flags.minus(result, none, 4);
        frame.at(0x10aa6du);
        if (result != none) {
            frame.child(0x10aa6fu, 0x10aa74u, alternate);
            frame.at(0x10aa74u);
            const bool use_alternate = flags.logic(result & 0xffu, 1) != 0;
            frame.at(0x10aa76u);
            if (use_alternate) {
                frame.at(0x10aa78u);
                owner = alternate_variant;
            }
        }

        struct AnimationCall { std::uint32_t record, limit, action, base, variant, type, symbol, call, resume, decide; };
        const auto change_animation = [&](AnimationCall sites, std::uint32_t variant) {
            weapon = frame.read(sites.record, stack + 0x20u);
            frame.push(sites.limit, 0x3fu);
            frame.push(sites.action, accepted);
            frame.push(sites.base, ordinary_variant);
            frame.push(sites.variant, variant);
            frame.push(sites.type, 0x7000101u);
            frame.at(sites.symbol);
            result = animation;
            frame.child(sites.call, sites.resume, animate);
            frame.at(sites.resume);
            const bool changed = flags.logic(result & 0xffu, 1) != 0;
            frame.at(sites.decide);
            return changed;
        };
        constexpr AnimationCall desired{0x10aa7du,0x10aa81u,0x10aa83u,0x10aa84u,0x10aa89u,
            0x10aa8au,0x10aa8fu,0x10aa91u,0x10aa96u,0x10aa98u};
        constexpr AnimationCall standard{0x10aaeeu,0x10aaf2u,0x10aaf4u,0x10aaf5u,0x10aafau,
            0x10aaffu,0x10ab04u,0x10ab06u,0x10ab0bu,0x10ab0du};
        if (change_animation(desired, owner)) {
            result = frame.read(0x10aa9au, stack + 0x1cu);
            weapon = frame.read(0x10aa9eu, stack + 0x10u);
            frame.store(0x10aaa2u, weapon + weapon_mode, 4, result);
        } else {
            frame.at(0x10aae6u);
            flags.minus(owner, alternate_variant, 4);
            frame.at(0x10aaecu);
            if (owner == alternate_variant && change_animation(standard, ordinary_variant)) {
                scratch = frame.read(0x10ab0fu, stack + 0x1cu);
                result = frame.read(0x10ab13u, stack + 0x10u);
                frame.store(0x10ab17u, result + weapon_mode, 4, scratch);
                frame.at(0x10ab1du);
            }
        }
    }

    weapon = frame.read(0x10aaa8u, object_pool);
    scratch = frame.read(0x10aaaeu, weapon + object_rows);
    weapon_index = frame.read(0x10aab1u, scratch + weapon_index + row_body);
    const auto equipped = frame.read(0x10aab5u, weapon_index + item_flags, 1);
    state.set(eax, equipped, 1);
    frame.at(0x10aabbu);
    state.set(ebx, 1u, 1);
    frame.at(0x10aabdu);
    flags.logic(equipped & 1u, 1);
    frame.at(0x10aabfu);
    if (equipped & 1u) {
        weapon_index = frame.read(0x10aac1u, weapon_index + equipped_unit);
        frame.at(0x10aac7u);
        flags.minus(weapon_index, none, 4);
        frame.at(0x10aacau);
        if (weapon_index != none) {
            result = frame.read(0x10aaccu, stack + 0x1cu);
            weapon = frame.read(0x10aad0u, stack + 0x18u);
            frame.push(0x10aad4u, result);
            frame.push(0x10aad5u, weapon);
            frame.push(0x10aad6u, weapon_index);
            frame.child(0x10aad7u, 0x10aadcu, equipment);
        }
    }
    finish();
}
}
