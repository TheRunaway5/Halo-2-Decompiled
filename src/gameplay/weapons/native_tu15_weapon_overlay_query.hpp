#pragma once

#include "gameplay/weapons/native_tu15_weapon_reload.hpp"

namespace halo2::native_tu15_weapon_overlay_query {

using native_tu15_weapon_reload::Frame;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::esi;

constexpr std::uint32_t absent = 0xffffffffu;
constexpr std::uint32_t stored_query_frame = 0x2cu;
constexpr std::uint32_t overlay_records = 0xcu;
constexpr std::uint32_t overlay_stride = 8u;

enum class Result { returned, search_variants };

template<class State>
void restore_stack(Frame<State>& frame, std::uint32_t pc) {
    frame.at(pc);
    auto& stack = frame.gp[4];
    stack = frame.flags.plus(stack, stored_query_frame, 4);
}

// Search the selected graph-mode hierarchy for the authored overlay symbol.
// When a clip is found, the next phase compares the graph's variants. Its
// existing providers consume the original frame and live register state.
template<class State, class SearchMode, class SearchTable, class OverlaySymbol>
Result find_overlay(State& state, SearchMode&& search_mode, SearchTable&& search_table,
                    OverlaySymbol&& overlay_symbol) {
    Frame frame{state};
    auto& [value, key, mode, result_slot, stack, class_output, graph_cursor, query] = frame.gp;
    auto& flags = frame.flags;
    frame.at(0x1e3f30u); stack = flags.minus(stack, stored_query_frame, 4);
    mode = frame.read(0x1e3f33u, stack + 0x3cu);
    frame.push(0x1e3f37u, class_output);
    class_output = frame.read(0x1e3f38u, stack + 0x48u);
    frame.at(0x1e3f3cu); key = flags.logic(absent, 4);
    frame.at(0x1e3f3fu); flags.minus(mode, key, 4);
    frame.push(0x1e3f41u, query);
    frame.at(0x1e3f42u); query = value;
    value = frame.read(0x1e3f44u, stack + 0x3cu);
    frame.store(0x1e3f48u, stack + 0x14u, 2, key);
    frame.store(0x1e3f4du, stack + 0x16u, 2, key);
    frame.at(0x1e3f52u);
    if (flags.zf) {
        key = frame.read(0x1e4a2bu, stack + 0x14u);
        frame.pop(0x1e4a2fu, edi);
        frame.store(0x1e4a30u, value, 4, key);
        frame.pop(0x1e4a32u, ebp);
        restore_stack(frame, 0x1e4a33u);
        frame.finish(0x1e4a36u, 32);
        return Result::returned;
    }

    key = frame.read(0x1e3f58u, stack + 0x40u);
    frame.at(0x1e3f5cu); value = flags.logic(absent, 4);
    frame.store(0x1e3f5fu, stack + 8u, 4, value);
    frame.store(0x1e3f63u, stack + 0xcu, 4, value);
    frame.store(0x1e3f67u, stack + 0x10u, 4, value);
    value = frame.read(0x1e3f6bu, stack + 0x38u);
    frame.store(0x1e3f6fu, stack + 0x18u, 4, value);
    frame.at(0x1e3f73u); value = flags.logic(0, 4);
    frame.store(0x1e3f75u, stack + 0x28u, 4, value);
    frame.store(0x1e3f79u, stack + 0x2cu, 4, value);
    frame.store(0x1e3f7du, stack + 0x30u, 4, value);
    value = frame.read(0x1e3f81u, stack + 0x48u);
    frame.push(0x1e3f85u, result_slot);
    frame.push(0x1e3f86u, graph_cursor);
    frame.store(0x1e3f87u, stack + 0x24u, 4, key);
    frame.store(0x1e3f8bu, stack + 0x28u, 4, mode);
    frame.store(0x1e3f8fu, stack + 0x2cu, 4, value);
    for (;;) {
        frame.at(0x1e3f93u); key = stack + 0x14u;
        frame.at(0x1e3f97u); mode = stack + 0x10u;
        frame.push(0x1e3f9bu, key);
        frame.at(0x1e3f9cu); graph_cursor = stack + 0x24u;
        frame.at(0x1e3fa0u); result_slot = stack + 0x1cu;
        frame.push(0x1e3fa4u, mode);
        frame.child(0x1e3fa5u, 0x1e3faau, search_mode);
        frame.at(0x1e3faau); graph_cursor = flags.logic(absent, 4);
        frame.at(0x1e3fadu); flags.logic(value, 4);
        frame.at(0x1e3fafu);
        if (flags.zf) {
            key = frame.read(0x1e3fe6u, stack + 0x1cu);
            break;
        }
        frame.push(0x1e3fb1u, overlay_stride);
        frame.at(0x1e3fb3u);
        native_two_bone_solve::push_word(state, 0x1e3fb3u, overlay_symbol(state, query));
        frame.at(0x1e3fb4u); value = flags.plus(value, overlay_records, 4);
        frame.push(0x1e3fb7u, value);
        frame.store(0x1e3fb8u, stack + 0x60u, 2, graph_cursor);
        frame.store(0x1e3fbdu, stack + 0x62u, 2, graph_cursor);
        frame.child(0x1e3fc2u, 0x1e3fc7u, search_table);
        frame.at(0x1e3fc7u); flags.logic(value, 4);
        frame.at(0x1e3fc9u);
        if (!flags.zf) {
            value = frame.read(0x1e3fcbu, value + 4u);
            frame.store(0x1e3fceu, stack + 0x54u, 4, value);
        }
        key = frame.read(0x1e3fd2u, stack + 0x54u);
        frame.at(0x1e3fd6u); value = key;
        frame.at(0x1e3fd8u); value = flags.right(value, 16, 4, false);
        frame.at(0x1e3fdbu); flags.minus(value, graph_cursor, 2);
        frame.store(0x1e3fdeu, stack + 0x1cu, 4, key);
        frame.at(0x1e3fe2u);
        if (!flags.zf) break;
        frame.at(0x1e3fe4u);
    }

    frame.at(0x1e3feau); flags.logic(class_output, 4);
    frame.at(0x1e3fecu);
    if (!flags.zf) {
        value = frame.read(0x1e3feeu, stack + 0x10u);
        frame.store(0x1e3ff2u, class_output, 4, value);
    }
    value = frame.read(0x1e3ff5u, stack + 0x58u);
    frame.at(0x1e3ff9u); flags.logic(value, 4);
    frame.at(0x1e3ffbu);
    if (!flags.zf) {
        mode = frame.read(0x1e3ffdu, stack + 0x14u);
        frame.store(0x1e4001u, value, 4, mode);
    }
    value = frame.read(0x1e4003u, stack + 0x5cu);
    frame.at(0x1e4007u); flags.logic(value, 4);
    frame.at(0x1e4009u);
    if (!flags.zf) {
        mode = frame.read(0x1e400bu, stack + 0x18u);
        frame.store(0x1e400fu, value, 4, mode);
    }
    flags.minus(frame.read(0x1e4011u, stack + 0x1eu, 2), graph_cursor, 2);
    frame.at(0x1e4016u);
    if (!flags.zf) return Result::search_variants;

    value = frame.read(0x1e4a07u, stack + 0x44u);
    frame.pop(0x1e4a0bu, esi);
    frame.pop(0x1e4a0cu, ebx);
    frame.pop(0x1e4a0du, edi);
    frame.store(0x1e4a0eu, value, 4, key);
    frame.pop(0x1e4a10u, ebp);
    restore_stack(frame, 0x1e4a11u);
    frame.finish(0x1e4a14u, 32);
    return Result::returned;
}

template<class State>
void finish_variants(State& state) {
    Frame frame{state};
    auto& [value, key, selected, result_slot, stack, class_output, graph_cursor, query] = frame.gp;
    value = frame.read(0x1e4a17u, stack + 0x44u);
    selected = frame.read(0x1e4a1bu, stack + 0x1cu);
    frame.pop(0x1e4a1fu, esi);
    frame.pop(0x1e4a20u, ebx);
    frame.pop(0x1e4a21u, edi);
    frame.store(0x1e4a22u, value, 4, selected);
    frame.pop(0x1e4a24u, ebp);
    restore_stack(frame, 0x1e4a25u);
    frame.finish(0x1e4a28u, 32);
}

}
