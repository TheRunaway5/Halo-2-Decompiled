#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/native_tu15_frame_surface_filter.hpp"

#include <cstdlib>

namespace halo2::native_world_shape_key_compaction {

inline bool enabled(SourcePhysicsContactImage image) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_WORLD_SHAPE_KEY_COMPACTION");
        return value && *value && *value != '0';
    }();
    return !reference && image == SourcePhysicsContactImage::TitleUpdate15;
}

template<bool Selected, class State, class Filter>
void compact(State &state, Filter filter) {
    using namespace native_world_leaves_detail;
    using physics_step_detail::r;
    using physics_step_detail::w;

    auto &g = state.gp;
    auto &flags = state.flags;
    auto &memory = state.memory;
    const auto published = [](std::uint32_t site) { return site - (Selected ? 0u : 0x48f0u); };
    const auto at = [&](std::uint32_t site) { state.instruction_literal(published(site)); };
    const auto store = [&](std::uint32_t site, std::uint32_t address, std::uint32_t value) {
        w(memory, state.observe, published(site), address, 4u, value);
    };

    at(0x1f6fa0u);
    g[eax] = r(memory, g[esi] + 4u);
    at(0x1f6fa3u);
    native_two_bone_solve::push_word(state, published(0x1f6fa3u), g[edi]);
    at(0x1f6fa4u);
    g[edi] = flags.logic(0u, 4u);
    at(0x1f6fa6u);
    flags.logic(g[eax], 4u);
    at(0x1f6fa8u);
    if (!flags.zf && flags.sf == flags.of) {
        const auto count = g[eax];
        at(0x1f6faau);
        g[eax] = r(memory, g[esp] + 8u);
        at(0x1f6faeu);
        g[eax] = flags.plus(g[eax], 0x14u, 4u);
        at(0x1f6fb1u);
        store(0x1f6fb1u, g[esp] + 8u, g[eax]);

        bool completed = false;
        if constexpr (Selected && std::is_convertible_v<State *, native_frame_surface_filter::State *>)
            completed = native_frame_surface_filter::batch(state, count);
        while (!completed) {
            at(0x1f6fb5u);
            g[ecx] = r(memory, g[esi]);
            at(0x1f6fb7u);
            g[edx] = r(memory, g[ecx] + g[edi] * 4u);
            at(0x1f6fbau);
            native_two_bone_solve::push_word(state, published(0x1f6fbau), 0x1f6fbfu);
            filter();
            at(0x1f6fbfu);
            flags.logic(g[eax] & 0xffu, 1u);
            at(0x1f6fc1u);
            if (flags.zf) {
                at(0x1f6fc3u);
                g[eax] = r(memory, g[esi] + 4u);
                at(0x1f6fc6u);
                g[eax] = flags.increment(g[eax], 4u, true);
                at(0x1f6fc7u);
                g[ecx] = g[eax];
                at(0x1f6fc9u);
                flags.minus(g[edi], g[ecx], 4u);
                at(0x1f6fcbu);
                store(0x1f6fcbu, g[esi] + 4u, g[eax]);
                at(0x1f6fceu);
                g[eax] = g[edi];
                at(0x1f6fd0u);
                if (flags.sf != flags.of) {
                    // Overlapping copies must run ascending and re-read the
                    // backing pointer and count after every committed write.
                    do {
                        at(0x1f6fd2u);
                        g[edx] = r(memory, g[esi]);
                        at(0x1f6fd4u);
                        g[ecx] = g[edx] + g[eax] * 4u;
                        at(0x1f6fd7u);
                        g[edx] = r(memory, g[ecx] + 4u);
                        at(0x1f6fdau);
                        store(0x1f6fdau, g[ecx], g[edx]);
                        at(0x1f6fdcu);
                        g[ecx] = r(memory, g[esi] + 4u);
                        at(0x1f6fdfu);
                        g[eax] = flags.increment(g[eax], 4u, false);
                        at(0x1f6fe0u);
                        flags.minus(g[eax], g[ecx], 4u);
                        at(0x1f6fe2u);
                    } while (flags.sf != flags.of);
                }
                // Inspect the replacement at this index on the next pass.
                at(0x1f6fe4u);
                g[edi] = flags.increment(g[edi], 4u, true);
            }

            at(0x1f6fe5u);
            g[eax] = r(memory, g[esi] + 4u);
            at(0x1f6fe8u);
            g[edi] = flags.increment(g[edi], 4u, false);
            at(0x1f6fe9u);
            flags.minus(g[edi], g[eax], 4u);
            at(0x1f6febu);
            completed = flags.sf == flags.of;
        }
    }

    at(0x1f6fedu);
    g[edi] = state.pop();
    at(0x1f6feeu);
    state.pop();
    g[esp] += 4u;
}

template<class State, class Filter>
void run(State &state, Filter filter) {
    if (state.selected_observation_pcs)
        compact<true>(state, filter);
    else
        compact<false>(state, filter);
}

} // namespace halo2::native_world_shape_key_compaction
