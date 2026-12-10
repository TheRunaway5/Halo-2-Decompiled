#pragma once

#include "halo2/source_physics_store_observers_tu15.hpp"

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include <cstdlib>

namespace halo2::native_projectile_collision_query_loop {
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::esp;

constexpr std::uint32_t entry = 0xfea40u;
constexpr std::uint32_t child_return = 0xfea6au;
constexpr std::uint32_t continuation = 0xfea79u;

struct Resume { std::uint32_t pc; };

template<class State>
class QueryLoop {
    State &state;
    decltype(State::gp) &g = state.gp;
    decltype(State::flags) &flags = state.flags;
    const typename State::InstructionCursor *cursor = state.live_instruction_cursor();
    std::uint32_t *position = cursor ? cursor->position : nullptr;
    bool provider_returned = false;

    void at(std::uint32_t pc) {
        if (provider_returned && !quiet())
            throw Resume{pc};
        provider_returned = false;
        if (position)
            *position = pc;
    }

    std::uint32_t read(std::uint32_t pc, std::uint32_t address) {
        at(pc);
        const auto value = physics_step_detail::r(state.memory, address, 4);
        provider_returned = true;
        return value;
    }

    void push(std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
        provider_returned = true;
    }

public:
    explicit QueryLoop(State &s) : state(s) {}

    bool quiet() const {
        if (!state.services.instruction)
            return !cursor && !state.observe;
        return cursor && state.live_instruction_cursor() == cursor && position == cursor->position &&
            State::has_literal_service_sites(*cursor) &&
            (cursor->observation_only_stores || source_physics_store_observer_is_read_only_tu15(state.observe)) &&
            !(cursor->first_trace && *cursor->first_trace) && !(cursor->second_trace && *cursor->second_trace);
    }

    std::uint32_t after_query() {
        at(child_return);
        flags.logic(g[eax] & 0xffu, 1);
        at(0xfea6cu);
        if (!flags.zf) {
            at(0xfea6eu);
            physics_step_detail::w(state.memory, state.observe, 0xfea6eu, g[esp] + 0x1fu, 1, 1u);
            provider_returned = true;
        }

        at(0xfea73u);
        g[esi] = flags.increment(g[esi], 4, false);
        at(0xfea74u);
        flags.minus(g[esi], 4u, 4);
        at(0xfea77u);
        return flags.sf != flags.of ? entry : continuation;
    }

    template<class Query>
    std::uint32_t execute(Query &query) {
        do {
            g[ecx] = read(entry, g[esp] + 0x3cu);
            g[edx] = read(0xfea44u, g[ecx] + 0x13cu);
            at(0xfea4au);
            g[eax] = g[esp] + 0xe8u;
            push(0xfea51u, g[eax]);
            g[eax] = read(0xfea52u, g[ebp] + 0xc4u);
            push(0xfea58u, g[edx]);
            push(0xfea59u, g[eax]);
            push(0xfea5au, g[esi]);
            at(0xfea5bu);
            g[edi] = g[esp] + 0xc4u;
            at(0xfea62u);
            g[ebx] = g[ebp] + 0x64u;
            push(0xfea65u, child_return);
            query(state);
            provider_returned = true;
        } while (after_query() == entry);
        return continuation;
    }
};

template<class State, class Query>
std::uint32_t run(State &state, Query query) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_PROJECTILE_COLLISION_QUERY_LOOP");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15)
        return 0;
    QueryLoop<State> loop(state);
    if (!loop.quiet())
        return 0;
    try {
        return loop.execute(query);
    } catch (Resume next) {
        return next.pc;
    }
}
} // namespace halo2::native_projectile_collision_query_loop
