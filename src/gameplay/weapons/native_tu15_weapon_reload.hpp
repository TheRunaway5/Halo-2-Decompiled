#pragma once

#include "gameplay/weapons/weapon_magazine_semantics.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

#include <algorithm>

namespace halo2::native_tu15_weapon_reload {
using namespace native_world_leaves_detail;
using physics_step_detail::ext;
using physics_step_detail::f;
using physics_step_detail::r;
using physics_step_detail::si;
using physics_step_detail::u;
using physics_step_detail::w;
using physics_world_runtime_detail::WorldState;
using weapon_magazine_detail::short_word;

inline constexpr std::uint32_t object_pool = 0x4ecbd0u, tag_pool = 0x4f0414u;
inline constexpr unsigned object_rows = 0x44u, row_body = 8u, object_stride = 12u, tag_stride = 16u;
inline constexpr unsigned magazines = 0x224u, magazine_bytes = 16u, magazine_definitions = 0x2c4u;
inline constexpr unsigned magazine_definition_bytes = 0x5cu, loaded_offset = 8u, capacity_offset = 0xau;
inline constexpr unsigned weapon_type = 0x292u, magazines_count = 0x2c0u;
inline constexpr unsigned triggers_count = 0x2c8u, barrels_count = 0x2d0u, barrels_definitions = 0x2d4u;
inline constexpr unsigned barrels = 0x1a4u, barrel_bytes = 0x34u, barrel_definition_bytes = 0xecu;

template<class State>
struct Frame {
    State& state;
    decltype(WorldState::gp)& gp = state.gp;
    decltype(WorldState::flags)& flags = state.flags;

    void at(std::uint32_t pc) { state.instruction_literal(pc); }
    std::uint32_t read(std::uint32_t pc, std::uint32_t address, unsigned width = 4) {
        at(pc);
        return r(state.memory, address, width);
    }
    void store(std::uint32_t pc, std::uint32_t address, unsigned width, std::uint32_t value) {
        at(pc);
        w(state.memory, state.observe, pc, address, width, value);
    }
    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    }
    void pop(std::uint32_t pc, unsigned reg) {
        at(pc);
        gp[reg] = state.pop();
    }
    void finish(std::uint32_t pc, unsigned argument_bytes) {
        at(pc);
        state.pop();
        gp[esp] += argument_bytes;
    }
    template<class Invoke>
    void child(std::uint32_t pc, std::uint32_t return_pc, Invoke&& invoke) {
        push(pc, return_pc);
        invoke(state);
    }
};

// The availability, spending, and notification owners keep their own retained
// reserve/inventory effects. Publish the loaded rounds after spending, even
// when the spend owner adjusted inventory at the same source tick.
template<class State, class Available, class Spend, class Changed>
void transfer(State& state, Available&& available, Spend&& spend, Changed&& changed) {
    Frame frame{state};
    auto& [source, weapon, rows, body, stack, magazine, definition, selector] = frame.gp;
    auto& flags = frame.flags;
    frame.push(0x107c60u, weapon);
    weapon = frame.read(0x107c61u, stack + 8u);
    rows = frame.read(0x107c65u, object_pool);
    rows = frame.read(0x107c6bu, rows + object_rows);
    frame.push(0x107c6eu, body);
    frame.at(0x107c6fu);
    source = weapon;
    frame.at(0x107c71u);
    source = flags.logic(weapon & 0xffffu, 4);
    frame.at(0x107c76u);
    source *= object_stride / 4u;
    body = frame.read(0x107c79u, rows + source * 4u + row_body);
    rows = frame.read(0x107c7du, body);
    frame.at(0x107c7fu);
    selector = std::uint32_t(std::int32_t(short_word(selector)));
    frame.push(0x107c82u, magazine);
    frame.push(0x107c83u, definition);
    frame.at(0x107c84u);
    definition = selector;
    frame.at(0x107c86u);
    definition = flags.product(selector, magazine_definition_bytes);
    frame.at(0x107c89u);
    source = selector;
    frame.at(0x107c8bu);
    source = flags.shift(selector, 4u, 4);
    frame.at(0x107c8eu);
    magazine = body + magazines + source;
    source = frame.read(0x107c95u, tag_pool);
    frame.at(0x107c9au);
    rows = flags.logic(rows & 0xffffu, 4);
    frame.at(0x107ca0u);
    rows = flags.shift(rows, 4u, 4);
    rows = frame.read(0x107ca3u, source + rows + row_body);
    definition = flags.plus(definition, frame.read(0x107ca7u, rows + magazine_definitions), 4);

    const bool discard_partial = flags.logic(frame.read(0x107cadu, definition, 1) & 1u, 1) != 0;
    frame.store(0x107cb0u, stack + 0xcu, 4, magazine);
    frame.at(0x107cb4u);
    if (discard_partial) frame.store(0x107cb6u, magazine + loaded_offset, 2, 0u);
    frame.push(0x107cbcu, 0u);
    frame.push(0x107cbeu, weapon);
    frame.at(0x107cbfu);
    source = selector;
    frame.child(0x107cc1u, 0x107cc6u, available);

    constexpr unsigned reload_amount_offset = 0x14u, item_flags_offset = 0x12cu;
    const auto amount = short_word(frame.read(0x107cc6u, definition + reload_amount_offset, 2));
    weapon = std::uint32_t(std::int32_t(amount));
    const auto capacity = short_word(frame.read(0x107ccau, definition + capacity_offset, 2));
    definition = std::uint32_t(std::int32_t(capacity));
    frame.at(0x107cceu);
    flags.minus(weapon, source, 4);
    frame.at(0x107cd0u);
    weapon = std::uint32_t(std::min<std::int32_t>(amount, si(source)));
    frame.at(0x107cd3u);
    source = flags.logic(0u, 4);
    source = frame.read(0x107cd5u, magazine + loaded_offset, 2);
    frame.at(0x107cd9u);
    magazine = source + weapon;
    state.set(ecx, frame.read(0x107cdcu, body + item_flags_offset, 1), 1);
    frame.at(0x107ce2u);
    flags.minus(std::uint16_t(magazine), std::uint16_t(capacity), 2);
    frame.at(0x107ce5u);
    magazine = weapon_magazine_detail::cap_loaded(magazine, capacity);

    frame.at(0x107ce8u);
    state.set(ecx, flags.right(state.reg(ecx, 1, 0), 3u, 1, false), 1);
    frame.at(0x107cebu);
    const bool spends_reserve = flags.logic(state.reg(ecx, 1, 0) & 1u, 1) != 0;
    frame.at(0x107ceeu);
    if (spends_reserve) {
        weapon = frame.read(0x107cf0u, stack + 0x14u);
        frame.at(0x107cf4u);
        rows = std::uint32_t(std::int32_t(short_word(source)));
        frame.at(0x107cf7u);
        source = std::uint32_t(std::int32_t(short_word(magazine)));
        frame.at(0x107cfau);
        source = flags.minus(source, rows, 4);
        frame.push(0x107cfcu, source);
        frame.push(0x107cfdu, weapon);
        frame.at(0x107cfeu);
        source = selector;
        frame.child(0x107d00u, 0x107d05u, spend);
    }

    source = frame.read(0x107d05u, stack + 0xcu);
    frame.at(0x107d09u);
    weapon = flags.logic(0xffffffffu, 4);
    frame.store(0x107d0cu, source + loaded_offset, 2, std::uint16_t(magazine));
    frame.store(0x107d10u, source + 0xcu, 2, 0xffffu);
    frame.store(0x107d14u, source + 0xeu, 2, 0xffffu);
    source = frame.read(0x107d18u, stack + 0x14u);
    frame.child(0x107d1cu, 0x107d21u, changed);
    frame.pop(0x107d21u, esi);
    frame.pop(0x107d22u, ebp);
    frame.pop(0x107d23u, ebx);
    frame.pop(0x107d24u, ecx);
    frame.finish(0x107d25u, 4u);
}

inline void idle(WorldState& state) {
    Frame frame{state};
    auto& [result, pool, rows, body_scratch, stack, unused0, unused1, unused2] = frame.gp;
    auto& flags = frame.flags;
    pool = frame.read(0x106f50u, object_pool);
    rows = frame.read(0x106f56u, pool + object_rows);
    frame.at(0x106f59u);
    result = flags.logic(result & 0xffffu, 4);
    frame.at(0x106f5eu);
    result *= object_stride / 4u;
    result = frame.read(0x106f61u, rows + result * 4u + row_body);

    struct Gate { unsigned offset, width; std::uint32_t read, test, branch; };
    constexpr Gate gates[] = {
        {0x20cu, 1u, 0x106f65u, 0x106f6bu, 0x106f6du},
        {0x218u, 1u, 0x106f6fu, 0x106f75u, 0x106f77u},
        {0x178u, 4u, 0x106f79u, 0x106f7fu, 0x106f81u},
    };
    for (auto gate : gates) {
        const auto value = frame.read(gate.read, result + gate.offset, gate.width);
        state.set(ecx, value, gate.width);
        frame.at(gate.test);
        flags.logic(value, gate.width);
        frame.at(gate.branch);
        if (value != 0) {
            frame.at(0x106f89u);
            result = flags.logic(0u, 4);
            frame.finish(0x106f8bu, 0u);
            return;
        }
    }
    frame.at(0x106f83u);
    result = 1u;
    frame.finish(0x106f88u, 0u);
}

template<class State, class Available, class RequestState, class Transition, class Effect>
void admit(State& state, Available&& available, RequestState&& request_state,
    Transition&& transition, Effect&& effect) {
    Frame frame{state};
    auto& [result, source, row, magazine, stack, weapon, definition, selector] = frame.gp;
    auto& flags = frame.flags;
    source = frame.read(0x107b50u, object_pool);
    row = frame.read(0x107b56u, source + object_rows);
    frame.push(0x107b59u, magazine);
    frame.push(0x107b5au, weapon);
    weapon = frame.read(0x107b5bu, stack + 0xcu);
    frame.push(0x107b5fu, definition);
    frame.push(0x107b60u, selector);
    selector = std::uint32_t(std::int32_t(short_word(frame.read(0x107b61u, stack + 0x18u, 2))));
    frame.at(0x107b66u);
    result = weapon;
    frame.at(0x107b68u);
    result = flags.logic(weapon & 0xffffu, 4);
    frame.at(0x107b6du);
    result *= object_stride / 4u;
    result = frame.read(0x107b70u, row + result * 4u + row_body);
    row = frame.read(0x107b74u, result);
    frame.at(0x107b76u);
    definition = selector;
    frame.at(0x107b78u);
    definition = flags.product(selector, magazine_definition_bytes);
    frame.at(0x107b7bu);
    source = selector;
    frame.at(0x107b7du);
    source = flags.shift(selector, 4u, 4);
    frame.at(0x107b80u);
    magazine = result + magazines + source;
    result = frame.read(0x107b87u, tag_pool);
    frame.at(0x107b8cu);
    row = flags.logic(row & 0xffffu, 4);
    frame.at(0x107b92u);
    row = flags.shift(row, 4u, 4);
    result = frame.read(0x107b95u, result + row + row_body);
    definition = flags.plus(definition, frame.read(0x107b99u, result + magazine_definitions), 4);

    frame.at(0x107b9fu);
    source = 1;
    frame.at(0x107ba4u);
    state.set(edx, flags.logic(0u, 1), 1);
    const auto type = short_word(frame.read(0x107ba6u, result + weapon_type, 2));
    flags.minus(std::uint16_t(type), 1u, 2);
    frame.at(0x107badu);
    if (type == 1) {
        const auto mode = short_word(frame.read(0x107bafu, magazine, 2));
        state.set(eax, std::uint16_t(mode), 2);
        frame.at(0x107bb2u);
        flags.minus(std::uint16_t(mode), 3u, 2);
        frame.at(0x107bb6u);
        if (mode != 3) {
            frame.at(0x107bb8u);
            flags.minus(std::uint16_t(mode), 4u, 2);
            frame.at(0x107bbcu);
        }
        const auto next = weapon_magazine_detail::reload_mode(type, mode);
        frame.store(next == 3 ? 0x107bc8u : 0x107bbeu, stack + 0x14u, 4, std::uint32_t(next));
        frame.at(next == 3 ? 0x107bd0u : 0x107bc6u);
    } else frame.store(0x107bd2u, stack + 0x14u, 4, source);

    const auto current = short_word(frame.read(0x107bd6u, magazine, 2));
    result = std::uint32_t(std::int32_t(current));
    frame.at(0x107bd9u);
    result = flags.minus(result, 0u, 4);
    frame.at(0x107bdcu);
    bool allows_reload = current == 0;
    if (!allows_reload) {
        frame.at(0x107bdeu);
        result = flags.minus(result, 4u, 4);
        frame.at(0x107be1u);
        if (current == 4) {
            const auto next = frame.read(0x107befu, stack + 0x14u, 2);
            flags.minus(next, 3u, 2);
            frame.at(0x107bf5u);
            allows_reload = next == 3;
        } else {
            frame.at(0x107be3u);
            result = flags.increment(result, 4, true);
            frame.at(0x107be4u);
            allows_reload = current == 5;
        }
    }
    if (!allows_reload) {
        frame.pop(0x107be6u, edi);
        frame.pop(0x107be7u, esi);
        frame.pop(0x107be8u, ebp);
        frame.at(0x107be9u);
        state.set(eax, state.reg(edx, 1, 0), 1);
        frame.pop(0x107bebu, ebx);
        frame.finish(0x107becu, 8u);
        return;
    }

    frame.at(0x107bf7u);
    result = weapon;
    frame.child(0x107bf9u, 0x107bfeu, idle);
    frame.at(0x107bfeu);
    const bool is_idle = flags.logic(result & 0xffu, 1) != 0;
    frame.at(0x107c00u);
    bool can_fund_reload = false;
    if (is_idle) {
        frame.push(0x107c02u, 0u);
        frame.push(0x107c04u, weapon);
        frame.at(0x107c05u);
        result = selector;
        frame.child(0x107c07u, 0x107c0cu, available);
        frame.at(0x107c0cu);
        flags.logic(result, 4);
        frame.at(0x107c0eu);
        if (si(result) > 0) {
            const auto loaded = short_word(frame.read(0x107c10u, magazine + loaded_offset, 2));
            state.set(ecx, std::uint16_t(loaded), 2);
            const auto capacity = short_word(frame.read(0x107c14u, definition + capacity_offset, 2));
            flags.minus(std::uint16_t(loaded), std::uint16_t(capacity), 2);
            frame.at(0x107c18u);
            can_fund_reload = loaded < capacity;
        }
    }
    if (!can_fund_reload) {
        frame.pop(0x107c4eu, edi);
        frame.pop(0x107c4fu, esi);
        frame.pop(0x107c50u, ebp);
        frame.at(0x107c51u);
        state.set(eax, flags.logic(0u, 1), 1);
        frame.pop(0x107c53u, ebx);
        frame.finish(0x107c54u, 8u);
        return;
    }

    frame.push(0x107c1au, 0u);
    frame.at(0x107c1cu);
    selector = flags.plus(selector, 5u, 4);
    frame.push(0x107c1fu, selector);
    frame.push(0x107c20u, weapon);
    frame.child(0x107c21u, 0x107c26u, request_state);
    row = frame.read(0x107c26u, stack + 0x18u);
    result = frame.read(0x107c2au, stack + 0x14u);
    frame.push(0x107c2eu, row);
    frame.push(0x107c2fu, weapon);
    frame.child(0x107c30u, 0x107c35u, transition);

    constexpr unsigned reload_effect_offset = 0x38u;
    result = frame.read(0x107c35u, definition + reload_effect_offset);
    frame.push(0x107c38u, 0u);
    frame.push(0x107c3au, 0u);
    frame.push(0x107c3cu, 0xffffffffu);
    frame.at(0x107c3eu);
    source = weapon;
    frame.child(0x107c40u, 0x107c45u, effect);
    frame.pop(0x107c45u, edi);
    frame.pop(0x107c46u, esi);
    frame.pop(0x107c47u, ebp);
    frame.at(0x107c48u);
    state.set(eax, 1u, 1);
    frame.pop(0x107c4au, ebx);
    frame.finish(0x107c4bu, 8u);
}

inline void reset_barrel(WorldState& state) {
    Frame frame{state};
    auto& [index, authored, body, tags, stack, definitions, object_index, pool] = frame.gp;
    auto& flags = frame.flags;
    frame.push(0x108ea0u, tags);
    tags = frame.read(0x108ea1u, tag_pool);
    frame.push(0x108ea7u, definitions);
    frame.at(0x108ea8u);
    index = flags.logic(index & 0xffffu, 4);
    frame.push(0x108eadu, object_index);
    frame.at(0x108eaeu);
    object_index = index * (object_stride / 4u);
    frame.push(0x108eb1u, pool);
    pool = frame.read(0x108eb2u, object_pool);
    index = frame.read(0x108eb8u, pool + object_rows);
    frame.at(0x108ebbu);
    object_index = flags.shift(object_index, 2u, 4);
    body = frame.read(0x108ebeu, index + object_index + row_body);
    authored = frame.read(0x108ec2u, body);
    index = std::uint32_t(std::int32_t(short_word(frame.read(0x108ec4u, stack + 0x14u, 2))));
    frame.at(0x108ec9u);
    authored = flags.logic(authored & 0xffffu, 4);
    frame.at(0x108ecfu);
    authored = flags.shift(authored, 4u, 4);
    tags = frame.read(0x108ed2u, tags + authored + row_body);
    definitions = frame.read(0x108ed6u, tags + barrels_definitions);
    frame.at(0x108edcu);
    authored = index;
    frame.at(0x108edeu);
    index = flags.product(index, barrel_bytes);
    frame.at(0x108ee1u);
    authored = flags.product(authored, barrel_definition_bytes);
    frame.at(0x108ee7u);
    tags = flags.logic(0u, 4);
    frame.at(0x108ee9u);
    authored = flags.plus(authored, definitions, 4);

    const auto barrel = body + barrels + index;
    frame.store(0x108eebu, barrel, 1, 0u);
    frame.store(0x108ef2u, barrel + 6u, 2, 0u);
    frame.store(0x108efau, barrel + 1u, 1, 0u);
    body = frame.read(0x108f01u, authored);
    frame.at(0x108f03u);
    body = flags.right(body, 11u, 4, false);
    frame.at(0x108f06u);
    const bool retain_queued_trigger = flags.logic(body & 1u, 1) != 0;
    frame.at(0x108f09u);
    if (!retain_queued_trigger) {
        authored = frame.read(0x108f0bu, pool + object_rows);
        body = frame.read(0x108f0eu, authored + object_index + row_body);
        const auto refreshed_barrel = body + barrels + index;
        const auto trigger_flags = frame.read(0x108f12u, refreshed_barrel + 4u, 1);
        w(state.memory, state.observe, 0x108f12u, refreshed_barrel + 4u, 1, flags.logic(trigger_flags & 0xfeu, 1));
        frame.at(0x108f1au);
        index = refreshed_barrel;
    }
    frame.pop(0x108f21u, edi);
    frame.pop(0x108f22u, esi);
    frame.pop(0x108f23u, ebp);
    frame.pop(0x108f24u, ebx);
    frame.finish(0x108f25u, 4u);
}

template<class State, class Admit, class Changed>
void request(State& state, Admit&& admit_reload, Changed&& changed) {
    Frame frame{state};
    auto& [result, selected_magazine, row, pool, stack, weapon, object_index, definition] = frame.gp;
    auto& flags = frame.flags;
    frame.push(0x106560u, pool);
    frame.push(0x106561u, weapon);
    weapon = frame.read(0x106562u, stack + 0xcu);
    frame.at(0x106566u);
    result = weapon;
    frame.at(0x106568u);
    result = flags.logic(weapon & 0xffffu, 4);
    frame.push(0x10656du, object_index);
    frame.at(0x10656eu);
    object_index = result * (object_stride / 4u);
    result = frame.read(0x106571u, object_pool);
    row = frame.read(0x106576u, result + object_rows);
    frame.at(0x106579u);
    object_index = flags.shift(object_index, 2u, 4);
    result = frame.read(0x10657cu, row + object_index + row_body);
    row = frame.read(0x106580u, result);
    result = frame.read(0x106582u, tag_pool);
    frame.at(0x106587u);
    row = flags.logic(row & 0xffffu, 4);
    frame.at(0x10658du);
    row = flags.shift(row, 4u, 4);
    frame.at(0x106590u);
    state.set(ebx, flags.logic(0u, 1), 1);
    frame.at(0x106592u);
    flags.logic(selected_magazine, 4);
    frame.push(0x106594u, definition);
    definition = frame.read(0x106595u, result + row + row_body);

    frame.at(0x106599u);
    bool admitted = false;
    if (si(selected_magazine) >= 0) {
        const auto count = frame.read(0x10659fu, definition + magazines_count);
        flags.minus(selected_magazine, count, 4);
        frame.at(0x1065a5u);
        if (si(selected_magazine) < si(count)) {
            frame.push(0x1065abu, selected_magazine);
            frame.push(0x1065acu, weapon);
            frame.child(0x1065adu, 0x1065b2u, admit_reload);
            frame.at(0x1065b2u);
            admitted = flags.logic(result & 0xffu, 1) != 0;
            frame.at(0x1065b4u);
        }
    }
    if (!admitted) {
        frame.pop(0x106661u, edi);
        frame.pop(0x106662u, esi);
        frame.pop(0x106663u, ebp);
        frame.at(0x106664u);
        state.set(eax, state.reg(ebx, 1, 0), 1);
        frame.pop(0x106666u, ebx);
        frame.finish(0x106667u, 4u);
        return;
    }

    frame.at(0x1065bau);
    result = weapon;
    frame.child(0x1065bcu, 0x1065c1u, changed);
    selected_magazine = frame.read(0x1065c1u, definition + triggers_count);
    pool = frame.read(0x1065c7u, object_pool);
    frame.at(0x1065cdu);
    result = flags.logic(0u, 4);
    frame.at(0x1065cfu);
    flags.logic(selected_magazine, 4);
    frame.at(0x1065d1u);
    if (si(selected_magazine) > 0) {
        constexpr unsigned trigger_stride = 12u, trigger_state = 0x20cu;
        do {
            selected_magazine = frame.read(0x1065d3u, pool + object_rows);
            row = frame.read(0x1065d6u, selected_magazine + object_index + row_body);
            frame.at(0x1065dau);
            selected_magazine = std::uint32_t(std::int32_t(short_word(result)));
            frame.at(0x1065ddu);
            selected_magazine *= trigger_stride / 4u;
            frame.at(0x1065e0u);
            selected_magazine = row + selected_magazine * 4u;
            frame.store(0x1065e3u, selected_magazine + trigger_state, 1, 0u);
            frame.store(0x1065eau, selected_magazine + trigger_state + 2u, 2, 0u);
            selected_magazine = frame.read(0x1065f3u, definition + triggers_count);
            frame.at(0x1065f9u);
            result = flags.increment(result, 4, false);
            frame.at(0x1065fau);
            flags.minus(result, selected_magazine, 4);
            frame.at(0x1065fcu);
        } while (si(result) < si(selected_magazine));
    }

    result = frame.read(0x1065feu, definition + barrels_count);
    frame.at(0x106604u);
    weapon = flags.logic(0u, 4);
    frame.at(0x106606u);
    flags.logic(result, 4);
    frame.at(0x106608u);
    if (si(result) > 0) {
        frame.at(0x10660au);
        do {
            const auto barrel_index = short_word(weapon);
            frame.at(0x106610u);
            flags.logic(std::uint16_t(barrel_index), 2);
            frame.at(0x106613u);
            if (barrel_index >= 0) {
                frame.at(0x106615u);
                flags.minus(std::uint16_t(barrel_index), 2u, 2);
                frame.at(0x106619u);
                if (barrel_index < 2) {
                    row = frame.read(0x10661bu, pool + object_rows);
                    selected_magazine = frame.read(0x10661eu, row + object_index + row_body);
                    frame.at(0x106622u);
                    result = std::uint32_t(std::int32_t(barrel_index));
                    frame.at(0x106625u);
                    result = flags.product(result, barrel_bytes);
                    frame.at(0x106628u);
                    result += selected_magazine + barrels;
                    const auto mode = frame.read(0x10662fu, result + 1u, 1);
                    flags.minus(mode, 1u, 1);
                    frame.at(0x106633u);
                    if (mode != 1) {
                        const auto trigger_flags = frame.read(0x106635u, result + 4u, 1);
                        w(state.memory, state.observe, 0x106635u, result + 4u, 1,
                            flags.logic(trigger_flags & 0xbfu, 1));
                    }
                }
            }
            const auto type = frame.read(0x106639u, definition + weapon_type, 2);
            flags.minus(type, 1u, 2);
            frame.at(0x106641u);
            if (type != 1) {
                result = frame.read(0x106643u, stack + 0x14u);
                frame.push(0x106647u, weapon);
                frame.child(0x106648u, 0x10664du, reset_barrel);
            }
            result = frame.read(0x10664du, definition + barrels_count);
            frame.at(0x106653u);
            weapon = flags.increment(weapon, 4, false);
            frame.at(0x106654u);
            flags.minus(weapon, result, 4);
            frame.at(0x106656u);
        } while (si(weapon) < si(result));
    }
    frame.pop(0x106658u, edi);
    frame.pop(0x106659u, esi);
    frame.pop(0x10665au, ebp);
    frame.at(0x10665bu);
    state.set(eax, 1u, 1);
    frame.pop(0x10665du, ebx);
    frame.finish(0x10665eu, 4u);
}

inline void activity_for_mode(WorldState& state) {
    Frame frame{state};
    auto& result = frame.gp[eax];
    auto& scratch_symbol = frame.gp[ecx];
    auto& scratch_mode = frame.gp[edx];
    auto& flags = frame.flags;
    const auto mode = short_word(scratch_mode);
    const bool empty = (scratch_symbol & 0xffu) != 0;
    frame.at(0x10ac70u);
    scratch_mode = std::uint32_t(std::int32_t(mode));
    frame.at(0x10ac73u);
    result = flags.logic(0xffffffffu, 4);
    frame.at(0x10ac76u);
    scratch_mode = flags.increment(scratch_mode, 4, true);
    constexpr std::uint32_t activity_table = 0x10ac98u;
    const auto route = frame.read(0x10ac77u, activity_table + scratch_mode * 4u);
    if (route == 0x10ac88u) {
        frame.at(route);
        result = std::uint32_t(weapon_magazine_detail::reload_activity(2, empty));
        frame.finish(0x10ac8du, 0u);
        return;
    }
    if (route == 0x10ac8du) {
        frame.finish(route, 0u);
        return;
    }
    if (route != 0x10ac7eu && route != 0x10ac8eu)
        throw std::runtime_error("Unavailable original magazine activity mode");
    const bool incremental = route == 0x10ac8eu;
    frame.at(route);
    state.set(ecx, flags.minus(0u, scratch_symbol & 0xffu, 1), 1);
    frame.at(route + 2u);
    scratch_symbol = flags.borrow(scratch_symbol, scratch_symbol, 4);
    frame.at(route + 4u);
    scratch_symbol = flags.plus(scratch_symbol, incremental ? 11u : 8u, 4);
    frame.at(route + 7u);
    result = std::uint32_t(weapon_magazine_detail::reload_activity(incremental ? 3 : 1, empty));
    frame.finish(route + 9u, 0u);
}

template<class State, class Symbol, class Timing, class Activity>
void transition(State& state, Symbol&& symbol, Timing&& timing, Activity&& activity) {
    Frame frame{state};
    auto& [result, source, row, mode, stack, transfer_ticks, magazine, action] = frame.gp;
    auto& flags = frame.flags;
    frame.push(0x10ab50u, source);
    source = frame.read(0x10ab51u, object_pool);
    row = frame.read(0x10ab57u, source + object_rows);
    frame.push(0x10ab5au, mode);
    frame.at(0x10ab5bu);
    mode = result;
    result = frame.read(0x10ab5du, stack + 0xcu);
    frame.at(0x10ab61u);
    result = flags.logic(result & 0xffffu, 4);
    frame.at(0x10ab66u);
    result *= object_stride / 4u;
    source = frame.read(0x10ab69u, row + result * 4u + row_body);
    result = std::uint32_t(std::int32_t(short_word(frame.read(0x10ab6du, stack + 0x10u, 2))));
    frame.at(0x10ab72u);
    row = result;
    frame.at(0x10ab74u);
    result = flags.product(result, magazine_definition_bytes);
    frame.at(0x10ab77u);
    row = flags.shift(row, 4u, 4);
    frame.push(0x10ab7au, transfer_ticks);
    frame.push(0x10ab7bu, magazine);
    frame.at(0x10ab7cu);
    magazine = source + magazines + row;
    source = frame.read(0x10ab83u, source);
    row = frame.read(0x10ab85u, tag_pool);
    frame.at(0x10ab8bu);
    source = flags.logic(source & 0xffffu, 4);
    frame.at(0x10ab91u);
    source = flags.shift(source, 4u, 4);
    source = frame.read(0x10ab94u, row + source + row_body);
    result = flags.plus(result, frame.read(0x10ab98u, source + magazine_definitions), 4);
    const auto loaded = frame.read(0x10ab9eu, magazine + loaded_offset, 2);
    flags.minus(loaded, 0u, 2);
    frame.push(0x10aba3u, action);
    frame.at(0x10aba4u);
    state.set(ecx, loaded == 0, 1);
    frame.at(0x10aba7u);
    action = flags.logic(0xffffffffu, 4);
    frame.at(0x10abaau);
    transfer_ticks = action;
    frame.store(0x10abacu, stack + 0x1cu, 4, 0xffffffffu);
    frame.at(0x10abb0u);
    row = std::uint32_t(std::int32_t(short_word(mode)));
    constexpr std::uint32_t mode_table = 0x10ac50u;
    const auto route = frame.read(0x10abb3u, mode_table + row * 4u);

    if (route == 0x10abbau) {
        // Chambering stores a single-precision time product before source
        // x87 rounds the stored binary32 value under its own controls.
        constexpr std::uint32_t game_time = 0x51df54u;
        constexpr unsigned chamber_seconds = 0x18u;
        source = frame.read(0x10abbau, game_time);
        row = std::uint32_t(std::int32_t(short_word(frame.read(0x10abc0u, source + 2u, 2))));
        frame.at(0x10abc4u);
        state.xmm[0] = _mm_cvtsi32_ss(state.xmm[0], si(row));
        const auto seconds = f(frame.read(0x10abc8u, result + chamber_seconds));
        state.xmm[0] = native_tu15_leaves::ordered_mul_ss(state.xmm[0], _mm_set_ss(seconds));
        frame.store(0x10abcdu, stack + 0x1cu, 4, u(_mm_cvtss_f32(state.xmm[0])));
        state.fp.push(ext(f(frame.read(0x10abd3u, stack + 0x1cu))));
        frame.at(0x10abd7u);
        const auto ticks = physics_contact_runtime_detail::integer_spill(state.fp.st(0), state.fp.status);
        w(state.memory, state.observe, 0x10abd7u, stack + 0x10u, 4, ticks);
        state.fp.pop();
        result = frame.read(0x10abdbu, stack + 0x10u);
        frame.store(0x10abdfu, stack + 0x1cu, 4, result);
        frame.at(0x10abe3u);
    } else if (route == 0x10abe5u) {
        frame.at(0x10abe5u);
        row = mode;
        frame.child(0x10abe7u, 0x10abecu, activity_for_mode);
        frame.at(0x10abecu);
        action = result;
        frame.at(0x10abeeu);
        flags.minus(action, 0xffffffffu, 4);
        frame.at(0x10abf1u);
        if (action != 0xffffffffu) {
            frame.at(0x10abf3u);
            source = action;
            frame.child(0x10abf5u, 0x10abfau, symbol);
            source = frame.read(0x10abfau, stack + 0x18u);
            frame.at(0x10abfeu);
            transfer_ticks = result;
            frame.push(0x10ac00u, 0u);
            frame.push(0x10ac02u, transfer_ticks);
            frame.child(0x10ac03u, 0x10ac08u, timing);
            frame.at(0x10ac08u);
            const bool start_incremental = short_word(mode) == 2;
            flags.minus(std::uint16_t(mode), 2u, 2);
            frame.store(0x10ac0cu, stack + 0x1cu, 4, result);
            frame.at(0x10ac10u);
            if (start_incremental) {
                frame.at(0x10ac12u);
                transfer_ticks = flags.logic(0xffffffffu, 4);
                frame.at(0x10ac15u);
            } else {
                source = frame.read(0x10ac17u, stack + 0x18u);
                frame.push(0x10ac1bu, 3u);
                frame.push(0x10ac1du, transfer_ticks);
                frame.child(0x10ac1eu, 0x10ac23u, timing);
                frame.at(0x10ac23u);
                transfer_ticks = result;
            }
        }
    } else if (route != 0x10ac25u) throw std::runtime_error("Unavailable original magazine transition mode");

    frame.at(0x10ac25u);
    flags.minus(action, 0xffffffffu, 4);
    const auto duration = frame.read(0x10ac28u, stack + 0x1cu, 2);
    state.set(ecx, duration, 2);
    frame.store(0x10ac2du, magazine, 2, std::uint16_t(mode));
    frame.store(0x10ac30u, magazine + 2u, 2, duration);
    frame.store(0x10ac34u, magazine + 0xcu, 2, std::uint16_t(transfer_ticks));
    frame.store(0x10ac38u, magazine + 0xeu, 2, std::uint16_t(transfer_ticks));
    frame.at(0x10ac3cu);
    if (action != 0xffffffffu) {
        mode = frame.read(0x10ac3eu, stack + 0x18u);
        frame.push(0x10ac42u, action);
        frame.child(0x10ac43u, 0x10ac48u, activity);
    }
    frame.pop(0x10ac48u, edi);
    frame.pop(0x10ac49u, esi);
    frame.pop(0x10ac4au, ebp);
    frame.pop(0x10ac4bu, ebx);
    frame.pop(0x10ac4cu, ecx);
    frame.finish(0x10ac4du, 8u);
}
}
