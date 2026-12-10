#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_factory_placement {
using native_tu15_weapon_reload::Frame;
using native_tu15_weapon_reload::object_pool;
using native_tu15_weapon_reload::object_rows;
using native_tu15_weapon_reload::object_stride;
using native_tu15_weapon_reload::row_body;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;

// Invoke the retained type hierarchy's placement callbacks in order. The
// callback sequence is read from the source type table after each invocation.
template<class State, class Invoke>
void place_object(State& state, Invoke&& invoke) {
    constexpr std::uint32_t type_table = 0x474b90u;
    constexpr unsigned type_field = 0xaau, chain = 0x84u, place_slot = 0x38u;
    Frame frame{state};
    auto& [next, type, rows, datum, stack, unused, index, descriptor] = frame.gp;
    auto& flags = frame.flags;
    type = frame.read(0x10dc30u, object_pool);
    rows = frame.read(0x10dc36u, type + object_rows);
    frame.at(0x10dc39u);
    next = datum;
    frame.at(0x10dc3bu);
    next = flags.logic(next & 0xffffu, 4);
    frame.at(0x10dc40u);
    next *= object_stride / 4u;
    next = frame.read(0x10dc43u, rows + next * 4u + row_body);
    const auto body_type = frame.read(0x10dc47u, next + type_field, 1);
    type = std::uint32_t(std::int32_t(std::bit_cast<std::int8_t>(std::uint8_t(body_type))));
    frame.push(0x10dc4eu, index);
    frame.push(0x10dc4fu, descriptor);
    descriptor = frame.read(0x10dc50u, type_table + type * 4u);
    type = frame.read(0x10dc57u, descriptor + chain);
    frame.at(0x10dc5du);
    next = descriptor + chain;
    frame.at(0x10dc63u);
    index = flags.logic(0u, 4);
    frame.at(0x10dc65u);
    flags.logic(type, 4);
    frame.at(0x10dc67u);
    if (type != 0) {
        frame.at(0x10dc69u);
        do {
            next = frame.read(0x10dc70u, next);
            next = frame.read(0x10dc72u, next + place_slot);
            frame.at(0x10dc75u);
            flags.logic(next, 4);
            frame.at(0x10dc77u);
            if (next != 0) {
                frame.push(0x10dc79u, datum);
                frame.child(0x10dc7au, 0x10dc7cu,
                    [&](State& active) { invoke(active, next, 0x10dc7au); });
            }
            frame.at(0x10dc7cu);
            index = flags.increment(index, 4, false);
            frame.at(0x10dc7du);
            rows = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(index))));
            type = frame.read(0x10dc80u, descriptor + chain + rows * 4u);
            frame.at(0x10dc87u);
            flags.logic(type, 4);
            frame.at(0x10dc89u);
            next = descriptor + chain + rows * 4u;
            frame.at(0x10dc90u);
        } while (type != 0);
    }
    frame.pop(0x10dc92u, edi);
    frame.pop(0x10dc93u, esi);
    frame.finish(0x10dc94u, 0);
}

// Look up the object's BSP location from its center, then use the sphere
// query and the object position in the original order when the center has
// no cluster. The retained BSP providers write the same caller-owned output.
template<class State, class Invoke>
void locate_object(State& state, Invoke&& invoke) {
    constexpr unsigned frame_bytes = 0x1010u, location_cluster = 4u;
    constexpr unsigned sphere_result_count = 0xc18u, sphere_first_entry = 0xc1cu;
    constexpr unsigned object_center = 0x40u, object_radius = 0x4cu, object_position = 0x64u;
    constexpr std::uint32_t structure_bsp = 0x4ecc10u;
    constexpr std::uint16_t no_cluster = 0xffffu;
    Frame frame{state};
    auto& [result, rows, point, body, stack, center, query_output, location] = frame.gp;
    auto& flags = frame.flags;
    const auto call = [&](std::uint32_t site, std::uint32_t resume, std::uint32_t target) {
        frame.child(site, resume, [&](State& active) { invoke(active, target, site); });
    };
    frame.at(0xc1540u);
    result = frame_bytes;
    call(0xc1545u, 0xc154au, 0x32a660u);
    result = frame.read(0xc154au, stack + frame_bytes + 4u);
    rows = frame.read(0xc1551u, object_pool);
    point = frame.read(0xc1557u, rows + object_rows);
    frame.at(0xc155au);
    result = flags.logic(result & 0xffffu, 4);
    frame.push(0xc155fu, body);
    frame.at(0xc1560u);
    result *= object_stride / 4u;
    body = frame.read(0xc1563u, point + result * 4u + row_body);
    frame.push(0xc1567u, center);
    frame.push(0xc1568u, query_output);
    frame.at(0xc1569u);
    center = body + object_center;
    frame.at(0xc156cu);
    point = center;
    frame.at(0xc156eu);
    query_output = location;
    call(0xc1570u, 0xc1575u, 0x11e600u);
    const auto center_cluster = frame.read(0xc1575u, location + location_cluster, 2);
    flags.minus(center_cluster, no_cluster, 2);
    frame.at(0xc157au);
    if (center_cluster == no_cluster) {
        result = frame.read(0xc157cu, body + object_radius);
        frame.push(0xc157fu, result);
        result = frame.read(0xc1580u, structure_bsp);
        frame.push(0xc1585u, center);
        frame.at(0xc1586u);
        query_output = stack + 0x14u;
        frame.at(0xc158au);
        point = flags.logic(0u, 4);
        frame.at(0xc158cu);
        rows = flags.logic(0u, 4);
        call(0xc158eu, 0xc1593u, 0x1e60c0u);
        result = frame.read(0xc1593u, stack + sphere_result_count);
        frame.at(0xc159au);
        flags.logic(result, 4);
        frame.at(0xc159cu);
        if (result != 0) {
            rows = frame.read(0xc159eu, stack + sphere_first_entry);
            frame.at(0xc15a5u);
            result = location;
            call(0xc15a7u, 0xc15acu, 0x11e5c0u);
            frame.at(0xc15acu);
        } else {
            frame.at(0xc15aeu);
            point = body + object_position;
            frame.at(0xc15b1u);
            query_output = location;
            call(0xc15b3u, 0xc15b8u, 0x11e600u);
        }
    }
    frame.at(0xc15b8u);
    result = flags.logic(0u, 4);
    const auto selected_cluster = frame.read(0xc15bau, location + location_cluster, 2);
    flags.minus(selected_cluster, no_cluster, 2);
    frame.pop(0xc15bfu, esi);
    frame.pop(0xc15c0u, ebp);
    frame.at(0xc15c1u);
    state.set(eax, !flags.zf, 1);
    frame.pop(0xc15c4u, ebx);
    frame.at(0xc15c5u);
    stack = flags.plus(stack, frame_bytes, 4);
    frame.finish(0xc15cbu, 4);
}

}
