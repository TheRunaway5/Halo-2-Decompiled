#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"
#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"

namespace halo2::native_tu15_weapon_reload {

inline void first_animation_resource(WorldState& state) {
    Frame frame{state};
    auto& clip = frame.gp[ecx];
    auto& result = frame.gp[eax];
    auto& count = frame.gp[edx];
    auto& flags = frame.flags;
    constexpr unsigned resource_count = 0x54u, resource_rows = 0x58u;
    count = frame.read(0x1e3130u, clip + resource_count);
    frame.at(0x1e3133u);
    result = flags.logic(0xffffffffu, 4);
    frame.at(0x1e3136u);
    flags.logic(count, 4);
    frame.at(0x1e3138u);
    if (si(count) > 0) {
        result = frame.read(0x1e313au, clip + resource_rows);
        result = std::uint32_t(std::int32_t(short_word(frame.read(0x1e313du, result, 2))));
    }
    frame.finish(0x1e3140u, 0u);
}

template<class State, class Invoke>
void resolve_clip(State& state, Invoke&& invoke) {
    Frame frame{state};
    auto& [result, query, row, weapon, stack, local, graph, variant] = frame.gp;
    auto& flags = frame.flags;
    constexpr unsigned equipped_unit = 0x154u, unit_player = 0x13cu, player_view = 0x88u;
    constexpr std::uint32_t player_pool = 0x4f54f4u, none = 0xffffffffu;
    constexpr unsigned lookup_bytes = 0x94u;
    constexpr std::uint32_t base_class = 0x7000101u, alternate_variant = 0x400054bu;
    const auto call = [&](std::uint32_t target, std::uint32_t at, std::uint32_t resume) {
        frame.child(at, resume, [&](State& active) { invoke(active, target, at); });
    };
    const auto finish = [&] {
        result = frame.read(0x16b440u, local - 4u);
        frame.pop(0x16b443u, edi);
        frame.pop(0x16b444u, esi);
        frame.pop(0x16b445u, ebx);
        frame.at(0x16b446u);
        stack = local;
        local = state.pop();
        frame.finish(0x16b447u, 8u);
    };

    frame.push(0x16b31bu, local);
    frame.at(0x16b31cu);
    local = stack;
    frame.at(0x16b31eu);
    stack = flags.minus(stack, lookup_bytes, 4);
    result = frame.read(0x16b324u, object_pool);
    row = frame.read(0x16b329u, result + object_rows);
    frame.read(0x16b32cu, local - 4u);
    w(state.memory, state.observe, 0x16b32cu, local - 4u, 4, flags.logic(0u, 4));
    frame.at(0x16b330u);
    result = 0xffffu;
    frame.at(0x16b335u);
    query = flags.logic(query & result, 4);
    frame.at(0x16b337u);
    query *= object_stride / 4u;
    frame.push(0x16b33au, weapon);
    weapon = frame.read(0x16b33bu, row + query * 4u + row_body);
    query = frame.read(0x16b33fu, weapon);
    frame.at(0x16b341u);
    query = flags.logic(query & result, 4);
    frame.push(0x16b343u, graph);
    graph = frame.read(0x16b344u, tag_pool);
    frame.at(0x16b34au);
    query = flags.shift(query, 4u, 4);
    graph = frame.read(0x16b34du, graph + query + row_body);
    query = frame.read(0x16b351u, weapon + equipped_unit);
    frame.push(0x16b357u, variant);
    frame.at(0x16b358u);
    variant = flags.logic(none, 4);
    frame.at(0x16b35bu);
    flags.minus(query, variant, 4);
    frame.at(0x16b35du);
    if (query == none) { finish(); return; }
    frame.at(0x16b363u);
    query = flags.logic(query & result, 4);
    frame.at(0x16b365u);
    query *= object_stride / 4u;
    row = frame.read(0x16b368u, row + query * 4u + row_body);
    query = frame.read(0x16b36cu, row + unit_player);
    frame.at(0x16b372u);
    flags.minus(query, variant, 4);
    frame.at(0x16b374u);
    if (query == none) { finish(); return; }
    frame.at(0x16b37au);
    query = flags.logic(query & result, 4);
    result = frame.read(0x16b37cu, player_pool);
    frame.at(0x16b381u);
    query = flags.product(query, 0x21cu);
    result = frame.read(0x16b387u, result + 0x44u);
    const auto local_user = std::bit_cast<std::int8_t>(std::uint8_t(frame.read(0x16b38au, result + query + player_view, 1)));
    row = std::uint32_t(std::int32_t(local_user));
    frame.at(0x16b392u);
    flags.minus(row, variant, 4);
    frame.at(0x16b394u);
    if (local_user == -1) { finish(); return; }

    call(0x11e060u, 0x16b39au, 0x16b39fu);
    frame.at(0x16b39fu);
    graph = result;
    frame.at(0x16b3a1u);
    flags.logic(graph, 4);
    frame.at(0x16b3a3u);
    if (graph == 0) { finish(); return; }
    const auto graph_datum = frame.read(0x16b3a9u, graph + 0xcu);
    flags.minus(graph_datum, variant, 4);
    frame.at(0x16b3acu);
    if (graph_datum == none) { finish(); return; }

    frame.at(0x16b3b2u);
    result = local - lookup_bytes;
    call(0x1d3180u, 0x16b3b8u, 0x16b3bdu);
    frame.at(0x16b3bdu);
    row = variant;
    variant = frame.read(0x16b3bfu, graph + 0xcu);
    frame.push(0x16b3c2u, 1u);
    frame.at(0x16b3c4u);
    graph = result;
    call(0x1d3380u, 0x16b3c6u, 0x16b3cbu);
    frame.at(0x16b3cbu);
    const bool graph_ready = flags.logic(result & 0xffu, 1) != 0;
    frame.at(0x16b3cdu);
    if (graph_ready) {
        weapon = frame.read(0x16b3cfu, weapon + equipped_unit);
        frame.at(0x16b3d5u);
        flags.minus(weapon, none, 4);
        frame.at(0x16b3d8u);
        graph = base_class;
        frame.at(0x16b3ddu);
        variant = graph;
        frame.at(0x16b3dfu);
        if (weapon != none) {
            frame.at(0x16b3e1u);
            result = weapon;
            call(0xcfb40u, 0x16b3e3u, 0x16b3e8u);
            frame.at(0x16b3e8u);
            const bool uses_alternate = flags.logic(result & 0xffu, 1) != 0;
            frame.at(0x16b3eau);
            if (uses_alternate) {
                frame.at(0x16b3ecu);
                variant = alternate_variant;
            }
        }

        // Prepared MCC copies this query key into its qualified graph
        // namespace. Retain the original live symbol boundary and return site.
        frame.at(0x16b3f1u);
        const auto activity = source_weapon_animation_query_symbol_tu15(
            state.memory, r(state.memory, local + 4u, 4), r(state.memory, local + 8u, 4));
        native_two_bone_solve::push_word(state, 0x16b3f1u, activity);
        frame.at(0x16b3f4u);
        result = graph;
        frame.push(0x16b3f6u, variant);
        frame.at(0x16b3f7u);
        graph = local - lookup_bytes;
        call(0x1d3d30u, 0x16b3fdu, 0x16b402u);
        frame.at(0x16b402u);
        query = result;
        frame.at(0x16b404u);
        flags.logic(query, 4);
        frame.store(0x16b406u, local - 4u, 4, query);
        frame.at(0x16b409u);
        if (query != 0) {
            call(0x1e3130u, 0x16b40bu, 0x16b410u);
            frame.at(0x16b410u);
            flags.minus(std::uint16_t(result), 0xffffu, 2);
            frame.at(0x16b414u);
            if (std::uint16_t(result) != 0xffffu) {
                graph = frame.read(0x16b416u, local + 0xcu);
                frame.at(0x16b419u);
                flags.logic(graph, 4);
                frame.at(0x16b41bu);
                if (graph != 0) {
                    call(0x1e3130u, 0x16b41du, 0x16b422u);
                    frame.at(0x16b422u);
                    result = std::uint32_t(std::int32_t(short_word(result)));
                    frame.at(0x16b425u);
                    query = local - lookup_bytes;
                    call(0x1d40d0u, 0x16b42bu, 0x16b430u);
                    result = frame.read(0x16b430u, result + 4u);
                    frame.store(0x16b433u, graph, 4, result);
                }
            }
        }
    }

    frame.at(0x16b435u);
    result = local - lookup_bytes;
    call(0x1d3350u, 0x16b43bu, 0x16b440u);
    finish();
}

}
