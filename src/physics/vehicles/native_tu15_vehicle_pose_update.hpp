#pragma once

#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_two_bone_solve.hpp"

#include <cstdlib>

namespace halo2::native_tu15_vehicle_pose_update {

inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_VEHICLE_POSE_UPDATE");
        return value && *value && *value != '0';
    }();
    return image == SourcePhysicsContactImage::TitleUpdate15 && !reference;
}

template<class State, class Dispatch>
void update(State &state, Dispatch dispatch) {
    using namespace native_object_tick_detail::boundary;
    using physics_step_detail::r;
    using physics_step_detail::w;

    constexpr std::uint32_t object_table = 0x4ecbd0u;
    constexpr std::uint32_t datum_rows = 0x44u;
    constexpr std::uint32_t datum_object = 8u;
    constexpr std::uint32_t position = 0x88u;
    constexpr std::uint32_t orientation = 0x94u;
    constexpr std::uint32_t notice_target = 0xd4u;
    constexpr std::uint32_t position_changed = 0x10u;
    constexpr std::uint32_t orientation_changed = 0x20u;

    auto &g = state.gp;
    auto &flags = state.flags;
    auto &memory = state.memory;
    // Vehicle Update publishes the canonical PCs for both executable images.
    const auto at = [&](std::uint32_t pc) {
        state.instruction_literal(pc);
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    };
    const auto store = [&](std::uint32_t pc, std::uint32_t address, std::uint32_t value) {
        at(pc);
        w(memory, state.observe, pc, address, 4, value);
    };

    at(0xb8630u);
    g[eax] = flags.logic(g[eax] & 0xffffu, 4);
    push(0xb8635u, g[ebx]);
    at(0xb8636u);
    g[ebx] = r(memory, object_table);
    at(0xb863cu);
    g[edx] = r(memory, g[ebx] + datum_rows);
    at(0xb863fu);
    g[eax] *= 3u;
    at(0xb8642u);
    g[eax] = flags.shift(g[eax], 2, 4);
    push(0xb8645u, g[esi]);
    at(0xb8646u);
    g[esi] = r(memory, g[edx] + g[eax] + datum_object);
    at(0xb864au);
    g[edx] = flags.logic(0, 4);

    at(0xb864cu);
    flags.logic(g[ecx], 4);
    at(0xb864eu);
    if (!flags.zf) {
        push(0xb8650u, g[ebp]);
        at(0xb8651u);
        g[ebp] = r(memory, g[ecx]);
        at(0xb8653u);
        g[edx] = g[esi] + position;
        store(0xb8659u, g[edx], g[ebp]);
        at(0xb865bu);
        g[ebp] = r(memory, g[ecx] + 4u);
        store(0xb865eu, g[edx] + 4u, g[ebp]);
        at(0xb8661u);
        g[ecx] = r(memory, g[ecx] + 8u);
        store(0xb8664u, g[edx] + 8u, g[ecx]);
        at(0xb8667u);
        g[edx] = position_changed;
        at(0xb866cu);
        g[ebp] = state.pop();
    }

    at(0xb866du);
    flags.logic(g[edi], 4);
    at(0xb866fu);
    if (!flags.zf) {
        at(0xb8671u);
        g[ecx] = r(memory, g[edi]);
        at(0xb8673u);
        g[esi] = flags.plus(g[esi], orientation, 4);
        store(0xb8679u, g[esi], g[ecx]);
        at(0xb867bu);
        g[ecx] = r(memory, g[edi] + 4u);
        store(0xb867eu, g[esi] + 4u, g[ecx]);
        at(0xb8681u);
        g[ecx] = r(memory, g[edi] + 8u);
        store(0xb8684u, g[esi] + 8u, g[ecx]);
        at(0xb8687u);
        g[edx] = flags.logic(g[edx] | orientation_changed, 4);
    }

    at(0xb868au);
    state.set(ecx, r(memory, g[esp] + 12u, 1), 1, 0);
    at(0xb868eu);
    flags.logic(g[ecx] & 0xffu, 1);
    at(0xb8690u);
    if (flags.zf) {
        at(0xb8692u);
        flags.logic(g[edx], 4);
        at(0xb8694u);
        if (!flags.zf) {
            at(0xb8696u);
            g[ecx] = r(memory, g[ebx] + datum_rows);
            at(0xb8699u);
            g[eax] = r(memory, g[ecx] + g[eax] + datum_object);
            at(0xb869du);
            g[eax] = r(memory, g[eax] + notice_target);
            at(0xb86a3u);
            flags.minus(g[eax], 0xffffffffu, 4);
            at(0xb86a6u);
            if (!flags.zf) {
                push(0xb86a8u, g[edx]);
                push(0xb86a9u, g[eax]);
                push(0xb86aau, 0xb97efu);
                dispatch(state, 0xb7e50u, 0xb86aau, false);
            }
        }
    }

    at(0xb86afu);
    g[esi] = state.pop();
    at(0xb86b0u);
    g[ebx] = state.pop();
    at(0xb86b1u);
    state.pop();
    g[esp] += 4u;
}

} // namespace halo2::native_tu15_vehicle_pose_update
