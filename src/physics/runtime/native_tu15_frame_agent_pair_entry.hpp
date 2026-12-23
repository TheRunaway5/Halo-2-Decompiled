#pragma once
#include "physics/runtime/native_tu15_collision_pair_2f88d0.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"
#include "physics/runtime/native_tu15_frame_inputs.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"
#include "halo2/source_runtime_write_protection.hpp"

namespace halo2::native_frame_pair_cache {
// 2F222A calls the current agent, which need not be the convex pair.
// The caller has already read the slot. Commit only for 2F88D0 and only
// if the profiler cannot call its clock between the pushes and body reads.
inline bool prepare_agent(const native_frame_tick::Owner &owner, const native_frame_collection::Registers &gp,
                          const Agent &a, Word saved, Word &begin, Word &end) {
    using Range = SourceRuntimeNativeWriteRange;
    using Window = SourceRuntimeNativeWriteWindow;
    const auto top = a.top;
    if (gp[0] != 0x2f88d0u || gp[1] != a.other || gp[2] != a.fourth || gp[3] != a.dispatcher ||
        gp[4] != top || top > owner.high || saved < owner.low || !owner.receipts || !owner.unwatched)
        return false;
    const std::array ranges{Range{top - 24u, 24u}, Range{saved, 12u}};
    for (const auto &range : ranges)
        if (!owner.unwatched(owner.receipts, range.address, range.bytes)) return false;
    {
        const auto caller = owner.bank.try_read_view(top - 24u, 24);
        if (!caller) return false;
        const native_frame_inputs::Inputs input{owner.bank, *caller};
        const auto clock = input.view(0x48c974u, 8);
        if (clock.size() != 8) return false;
        begin = native_frame_inputs::load<Word>(clock);
        end = native_frame_inputs::load<Word>(clock, 4);
        if (begin < end) return false;
    }
    // No callbacks or intermediate reads in this interval. Release every
    // reservation before the shape, cache, simplex and contact operations.
    Window window(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return false;
    auto store = [&](Word at, Word value) {
        if (!window.store(at, std::as_bytes(std::span(&value, 1)))) std::terminate();
    };
    store(top - 4u, a.fourth);
    store(top - 8u, a.dispatcher);
    store(top - 12u, a.other);
    store(top - 16u, a.body);
    store(top - 20u, 0x2f222cu);
    store(top - 24u, gp[5]);
    store(saved + 8u, gp[3]);
    store(saved + 4u, gp[6]);
    store(saved, gp[7]);
    return true;
}

template<class Selected, class Dispatch, class Compound>
bool run_agent(State &parent, const native_frame_tick::Owner &owner,
               const native_frame_collection::Registers &gp, const native_frame_collection::Flags &flags,
               const Agent &a, Dispatch dispatch, Compound compound) {
    namespace pair = native_collision_pair_2f88d0_detail;
    if (a.top < 24u || ((a.top - 24u) & ~15u) < 0x260u) return false;
    const Word bp = a.top - 24u, saved = (bp & ~15u) - 0x260u;
    Selected child{parent.memory, parent.observe, parent.services, parent.image};
    native_frame_tick::copy_live_state(child, parent);
    Word *pc{}, begin{}, end{};
    if (!native_object_tick_detail::admitted(child, pair::first, pair::last, pc, false) ||
        pc != &owner.cursor || !prepare_agent(owner, gp, a, saved, begin, end)) return false;
    child.gp = gp;
    child.flags = flags;
    child.gp[2] = a.body;
    child.gp[5] = bp;
    child.gp[4] = child.flags.logic(bp & ~15u, 4);
    child.gp[4] = child.flags.minus(child.gp[4], 0x254u, 4) - 12u;
    child.gp[1] = begin;
    child.flags.minus(begin, end, 4);

    pair::ClockSamples clocks;
    pair::Pair<Selected, Dispatch, Compound> continuation{child, pc, nullptr, dispatch, compound, clocks};
    continuation.load();
    try {
        continuation.after_open(&a);
    } catch (...) {
        native_frame_tick::copy_live_state(parent, child);
        throw;
    }
    native_frame_tick::copy_live_state(parent, child);
    return true;
}
} // namespace halo2::native_frame_pair_cache
