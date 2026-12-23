#pragma once
#include "physics/runtime/native_tu15_frame_mopp_ray_kernel.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"
#include "physics/runtime/native_tu15_shape_ray_hit.hpp"

namespace halo2::native_frame_mopp_ray {
using Range = SourceRuntimeNativeWriteRange;
using Window = SourceRuntimeNativeWriteWindow;

// These are the only intervals overwritten before the virtual cast. A
// refused window has made no stores. Release it before calling the child.
template<std::size_t N, class Stores>
bool commit(const Owner &owner, const std::array<Range, N> &ranges, Stores stores) {
    for (const auto &r : ranges)
        if (!owner.unwatched(owner.receipts, r.address, r.bytes)) return false;
    Window window(owner.bank, ranges, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return false;
    stores([&](Word address, Word value) {
        if (!window.store(address, std::as_bytes(std::span(&value, 1)))) std::terminate();
    });
    return true;
}

// 2E9140 through 2E9163. Only the collector and input arguments are
// consumed here. The body at [EBP+0C] remains live across the cast.
template<class Frame>
bool prepare_cast(const Owner &owner, Frame &frame, Word collector, Word input) {
    auto &g = frame.gp;
    const Word bp = g[4] - 4u;
    const Word local = (bp & ~15u) - 0x30u;
    Word table, fraction;
    {
        using namespace native_frame_inputs;
        const auto cursor = std::as_bytes(std::span(&owner.cursor, 1));
        const Inputs source{owner.bank, cursor};
        const auto stack = source.view(local - 12u, bp + 4u - (local - 12u));
        if (stack.empty() || collector > UINT32_MAX - 7u || g[1] > UINT32_MAX - 3u) return false;
        const auto shape = source.view(g[1], 4);
        const auto early = source.view(collector + 4u, 4);
        if (shape.empty() || early.empty() || overlap(stack, shape) || overlap(stack, early)) return false;
        table = load<Word>(shape);
        fraction = load<Word>(early);
    }
    const std::array ranges{Range{bp, 4}, Range{local - 12u, 16}, Range{local + 0x24u, 4}};
    if (!commit(owner, ranges, [&](auto put) {
            put(bp, g[5]);
            put(local, g[6]);
            put(local + 0x24u, fraction);
            put(local - 4u, local + 0x10u);
            put(local - 8u, input);
            put(local - 12u, local + 0x0fu);
        })) return false;
    g[5] = bp;
    g[4] = frame.flags.minus(frame.flags.logic(bp & ~15u, 4), 0x2cu, 4) - 16u;
    g[2] = table;
    g[6] = collector;
    g[0] = local + 0x0fu;
    frame.depth = 12;
    return true;
}

template<class Live, class Dispatch>
bool run_collector(State &parent, const Owner &owner, bool &reloaded, Dispatch dispatch) {
    namespace hit = native_shape_ray_hit_detail;
    const auto &g = parent.gp;
    const Word top = g[4], collector = g[1], input = g[6] + 0x20u;
    Live child{parent.memory, parent.observe, parent.services, parent.image};
    native_frame_tick::copy_live_state(child, parent);
    Word *pc{};
    if (hit::verify_mode() || !native_object_tick_detail::admitted(child, 0x2e9140u, 0x2e91c5u, pc,
            hit::reference_mode()) || pc != &owner.cursor) return false;
    const std::array ranges{Range{top - 16u, 16}, Range{top + 0x60u, 8}};
    if (!commit(owner, ranges, [&](auto put) {
            put(top - 4u, collector);
            put(top - 8u, top + 0x60u);
            put(top - 12u, input);
            put(top + 0x60u, g[0]);
            put(top + 0x64u, g[7]);
            put(top - 16u, 0x30b699u);
        })) return false;
    // 30B696 has retired. A device-backed input or protected local takes
    // the existing callee from its entry. Never replay the caller stores.
    child.gp[1] = g[0];
    child.gp[4] = top - 16u;
    hit::Adapter<Live, Dispatch> frame(child, pc, nullptr, dispatch);
    frame.load();
    try {
        reloaded = !prepare_cast(owner, frame, collector, input);
        if (reloaded) frame.run();
        else frame.after_inputs();
        hit::coverage().fetch_or(frame.hit, std::memory_order_relaxed);
        hit::summary().hit = hit::coverage().load();
    } catch (...) {
        native_frame_tick::copy_live_state(parent, child);
        throw;
    }
    native_frame_tick::copy_live_state(parent, child);
    return true;
}
} // namespace halo2::native_frame_mopp_ray
