#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_barrel_recovery_tu15 {
using namespace native_tu15_weapon_reload;
using physics_step_detail::mul;
using physics_step_detail::sub;

inline constexpr std::uint32_t game_time = 0x51df54u;
inline constexpr std::uint32_t recovery_unit = 0x46a0d0u;
inline constexpr unsigned recovery_seconds = 0x20u;
inline constexpr unsigned recovery_fraction = 0x24u;
inline constexpr unsigned accumulated_remainder = 0x28u;
inline constexpr unsigned mode = 1u, countdown = 2u;

template<class State, class Route, class Spill>
struct RecoveryFrame : Frame<State> {
    Route route;
    Spill spill_double;

    void call(std::uint32_t site, std::uint32_t continuation, std::uint32_t target) {
        this->push(site, continuation);
        route(this->state, target, site);
    }
    void floor(std::uint32_t site, std::uint32_t continuation) { call(site, continuation, 0x32b199u); }
    void truncate(std::uint32_t site, std::uint32_t continuation) { call(site, continuation, 0x32cc0cu); }
    void load_seconds(std::uint32_t site, std::uint32_t address) {
        this->state.fp.push(ext(f(this->read(site, address))));
    }
    void spill_wide(std::uint32_t site) {
        auto &state = this->state;
        this->at(site);
        w(state.memory, state.observe, site, this->gp[esp], 8, spill_double(state.fp.st(0), state.fp.status));
        state.fp.pop();
    }
    void reserve_wide(std::uint32_t site) {
        this->at(site);
        this->gp[esp] = this->flags.minus(this->gp[esp], 8u, 4);
    }
    void release_wide(std::uint32_t site) {
        this->at(site);
        this->gp[esp] = this->flags.plus(this->gp[esp], 8u, 4);
    }
};

// Round the first recovery interval down, then carry any whole tick from
// the barrel's accumulated fractional remainder into its countdown.
template<class State, class Route, class DoubleSpill, class SingleSpill>
void begin(State &state, Route route, DoubleSpill double_spill, SingleSpill single_spill) {
    RecoveryFrame<State, Route, DoubleSpill> frame{{state}, route, double_spill};
    auto &[key, slot, body, saved_bx, stack, saved_bp, barrel, ticks] = frame.gp;
    auto &flags = frame.flags;
    auto &total = state.xmm[0];
    auto &first = state.xmm[1];
    auto narrow = [&](std::uint32_t site, std::uint32_t address) {
        frame.at(site);
        w(state.memory, state.observe, site, address, 4, single_spill(state.fp.st(0), state.fp.status));
        state.fp.pop();
    };
    const auto scalar = [&](std::uint32_t site, std::uint32_t address) {
        return _mm_set_ss(f(frame.read(site, address)));
    };

    frame.push(0x108f30u, slot);
    slot = frame.read(0x108f31u, object_pool);
    body = frame.read(0x108f37u, slot + object_rows);
    slot = std::uint32_t(std::int32_t(short_word(frame.read(0x108f3au, stack + 8u, 2))));
    frame.at(0x108f3fu);
    key = flags.logic(key & 0xffffu, 4);
    frame.at(0x108f44u);
    key *= object_stride / 4u;
    body = frame.read(0x108f47u, body + key * 4u + row_body);
    key = frame.read(0x108f4bu, body);
    first = scalar(0x108f4du, recovery_unit);
    frame.at(0x108f55u);
    key = flags.logic(key & 0xffffu, 4);
    frame.push(0x108f5au, barrel);
    barrel = frame.read(0x108f5bu, tag_pool);
    frame.at(0x108f61u);
    key = flags.shift(key, 4u, 4);
    barrel = frame.read(0x108f64u, barrel + key + row_body);
    frame.at(0x108f68u);
    key = slot;
    frame.at(0x108f6au);
    slot = flags.product(slot, barrel_bytes);
    frame.at(0x108f6du);
    key = flags.product(key, barrel_definition_bytes);
    frame.push(0x108f73u, ticks);
    ticks = frame.read(0x108f74u, barrel + barrels_definitions);
    first = _mm_sub_ss(first, scalar(0x108f7au, ticks + key + recovery_fraction));
    frame.at(0x108f80u);
    barrel = body + slot + barrels;
    slot = frame.read(0x108f87u, game_time);
    body = std::uint32_t(std::int32_t(short_word(frame.read(0x108f8du, slot + 2u, 2))));
    frame.at(0x108f91u);
    key = flags.plus(key, ticks, 4);
    frame.at(0x108f93u);
    total = _mm_cvtsi32_ss(total, si(body));
    total = _mm_mul_ss(total, scalar(0x108f97u, key + recovery_seconds));
    frame.at(0x108f9cu);
    first = _mm_mul_ss(first, total);

    frame.store(0x108fa0u, stack + 8u, 4, u(_mm_cvtss_f32(first)));
    frame.load_seconds(0x108fa6u, stack + 8u);
    frame.reserve_wide(0x108faau);
    frame.spill_wide(0x108fadu);
    frame.store(0x108fb0u, stack + 0x18u, 4, u(_mm_cvtss_f32(total)));
    frame.floor(0x108fb6u, 0x108fbbu);
    frame.truncate(0x108fbbu, 0x108fc0u);
    frame.load_seconds(0x108fc0u, stack + 0x18u);
    frame.spill_wide(0x108fc4u);
    frame.at(0x108fc7u);
    ticks = key;
    frame.floor(0x108fc9u, 0x108fceu);
    total = scalar(0x108fceu, barrel + accumulated_remainder);
    state.fp.st(0) = sub(ext(f(frame.read(0x108fd3u, stack + 0x18u))), state.fp.st(0));
    frame.release_wide(0x108fd7u);
    narrow(0x108fdau, stack + 0x10u);
    total = _mm_add_ss(total, scalar(0x108fdeu, stack + 0x10u));
    flags.scalar_compare(total, scalar(0x108fe4u, recovery_unit), false);
    frame.store(0x108febu, stack + 0x10u, 4, u(_mm_cvtss_f32(total)));
    frame.store(0x108ff1u, barrel + accumulated_remainder, 4, u(_mm_cvtss_f32(total)));
    frame.at(0x108ff6u);
    if (!flags.cf) {
        frame.load_seconds(0x108ff8u, stack + 0x10u);
        frame.reserve_wide(0x108ffcu);
        frame.spill_wide(0x108fffu);
        frame.floor(0x109002u, 0x109007u);
        frame.load_seconds(0x109007u, barrel + accumulated_remainder);
        frame.at(0x10900au);
        state.fp.st(0) = sub(state.fp.st(0), state.fp.st(1));
        frame.release_wide(0x10900cu);
        narrow(0x10900fu, barrel + accumulated_remainder);
        frame.truncate(0x109012u, 0x109017u);
        frame.at(0x109017u);
        ticks = flags.plus(ticks, key, 4);
    }

    frame.store(0x109019u, barrel + countdown, 2, std::uint16_t(ticks));
    frame.pop(0x10901du, edi);
    frame.store(0x10901eu, barrel + mode, 1, 2);
    frame.pop(0x109022u, esi);
    frame.pop(0x109023u, ecx);
    frame.finish(0x109024u, 4u);
}

// The remaining recovery ticks use two x87 products with their observed
// spills and CRT calls. The complete DWORD difference gates immediate reset.
template<class State, class Route, class DoubleSpill, class Reset, class MultiplyInteger = std::nullptr_t>
void finish(State &state, Route route, DoubleSpill double_spill, Reset reset,
            MultiplyInteger multiply_integer = nullptr) {
    RecoveryFrame<State, Route, DoubleSpill> frame{{state}, route, double_spill};
    auto &[key, weapon, lookup, barrel, stack, slot, definition, ticks] = frame.gp;
    auto &flags = frame.flags;
    const auto signed_half = [&](std::uint32_t site, std::uint32_t address) {
        return std::uint32_t(std::int32_t(short_word(frame.read(site, address, 2))));
    };
    key = frame.read(0x109030u, stack + 4u);
    weapon = frame.read(0x109034u, object_pool);
    lookup = frame.read(0x10903au, weapon + object_rows);
    frame.at(0x10903du);
    key = flags.logic(key & 0xffffu, 4);
    frame.at(0x109042u);
    key *= object_stride / 4u;
    weapon = frame.read(0x109045u, lookup + key * 4u + row_body);
    lookup = frame.read(0x109049u, weapon);
    frame.push(0x10904bu, barrel);
    frame.push(0x10904cu, slot);
    slot = frame.read(0x10904du, stack + 0x10u);
    frame.push(0x109051u, definition);
    definition = frame.read(0x109052u, tag_pool);
    frame.at(0x109058u);
    lookup = flags.logic(lookup & 0xffffu, 4);
    frame.at(0x10905eu);
    key = std::uint32_t(std::int32_t(short_word(slot)));
    frame.at(0x109061u);
    lookup = flags.shift(lookup, 4u, 4);
    lookup = frame.read(0x109064u, lookup + definition + row_body);
    frame.at(0x109068u);
    definition = key;
    frame.at(0x10906au);
    key = flags.product(key, barrel_bytes);
    frame.at(0x10906du);
    barrel = weapon + key + barrels;
    frame.at(0x109074u);
    definition = flags.product(definition, barrel_definition_bytes);
    key = frame.read(0x10907au, game_time);
    weapon = signed_half(0x10907fu, key + 2u);
    frame.store(0x109083u, stack + 0x14u, 4, weapon);
    frame.push(0x109087u, ticks);
    ticks = frame.read(0x109088u, lookup + barrels_definitions);
    state.fp.push(static_cast<long double>(si(frame.read(0x10908eu, stack + 0x18u))));
    frame.at(0x109092u);
    definition = flags.plus(definition, ticks, 4);
    frame.reserve_wide(0x109094u);
    state.fp.st(0) = mul(state.fp.st(0), ext(f(frame.read(0x109097u, definition + recovery_seconds))));
    frame.spill_wide(0x10909au);
    frame.floor(0x10909du, 0x1090a2u);
    frame.truncate(0x1090a2u, 0x1090a7u);

    frame.load_seconds(0x1090a7u, recovery_unit);
    lookup = frame.read(0x1090adu, game_time);
    state.fp.st(0) = sub(state.fp.st(0), ext(f(frame.read(0x1090b3u, definition + recovery_fraction))));
    frame.at(0x1090b6u);
    ticks = key;
    key = signed_half(0x1090b8u, lookup + 2u);
    frame.store(0x1090bcu, stack + 0x20u, 4, key);
    const auto rate = si(frame.read(0x1090c0u, stack + 0x20u));
    if constexpr (std::is_same_v<MultiplyInteger, std::nullptr_t>) {
        state.fp.st(0) = mul(state.fp.st(0), static_cast<long double>(rate));
    } else {
        std::uint16_t status;
        state.fp.st(0) = multiply_integer(state.fp.st(0), rate, status);
        state.fp.status = (state.fp.status & ~0x200u) | (status & 0x23fu);
    }
    state.fp.st(0) = mul(state.fp.st(0), ext(f(frame.read(0x1090c4u, definition + recovery_seconds))));
    frame.spill_wide(0x1090c7u);
    frame.floor(0x1090cau, 0x1090cfu);
    frame.release_wide(0x1090cfu);
    frame.truncate(0x1090d2u, 0x1090d7u);
    frame.at(0x1090d7u);
    ticks = flags.minus(ticks, key, 4);
    frame.store(0x1090d9u, barrel + mode, 1, 3);
    frame.store(0x1090ddu, barrel + countdown, 2, std::uint16_t(ticks));
    frame.at(0x1090e1u);
    if (flags.zf) {
        key = frame.read(0x1090e3u, stack + 0x14u);
        frame.push(0x1090e7u, slot);
        frame.child(0x1090e8u, 0x1090edu, reset);
    }
    frame.pop(0x1090edu, edi);
    frame.pop(0x1090eeu, esi);
    frame.pop(0x1090efu, ebp);
    frame.pop(0x1090f0u, ebx);
    frame.finish(0x1090f1u, 8u);
}

} // namespace halo2::native_barrel_recovery_tu15
