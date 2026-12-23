#pragma once
#include "physics/runtime/native_tu15_frame_collection_kernel.hpp"
#include "physics/runtime/native_tu15_collection_filter_world.hpp"
#include "physics/runtime/native_tu15_pair_simplex_continuation.hpp"

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
namespace halo2::native_frame_collection {
namespace world = native_world_leaves_detail;
namespace filter = native_collection_filter_world_detail;

// The native child starts after the saved words. Reserve only the exact
// overwritten intervals so receipt anchors and dirty-page sets stay exact.
inline bool initialize(const Owner &owner, const Registers &gp, const Arguments &a) {
    using Range = SourceRuntimeNativeWriteRange;
    using Window = SourceRuntimeNativeWriteWindow;
    const Word top = a.top;
    const auto frame = top - 0x140u;
    const std::array<Range, 3> ranges{{
        {top - (a.filtering() ? 32u : 20u), a.filtering() ? 32u : 20u},
        {frame, 12u}, {frame + 0x1cu, 4u}}};
    const std::array<Range, 3> query_ranges{{{top - 16, 16}, {top - 0x10c, 8}, {top + 0x3ac, 4}}};
    const auto touched = a.querying() ? std::span<const Range>(query_ranges) :
        std::span(ranges).first(a.filtering() ? 3u : 1u);
    for (const auto &range : touched)
        if (!owner.unwatched(owner.receipts, range.address, range.bytes)) return false;
    Window window(owner.bank, touched, owner.serial, std::array{owner.receipts}, Window::PinPhysicalPages{});
    if (!window) return false;
    const auto store = [&](Word at, Word value) {
        if (!window.store(at, std::as_bytes(std::span(&value, 1)))) std::terminate();
    };
    if (a.querying()) {
        store(top - 4, a.output);
        store(top + 0x3ac, gp[0]);
        store(top - 8, a.query);
        store(top - 12, a.site() + 3);
        store(top - 16, gp[5]);
        store(top - 0x108, gp[3]);
        store(top - 0x10c, gp[6]);
    } else if (a.filtering()) {
        store(top - 4, a.key);
        store(top - 8, a.collection);
        store(top - 12, a.second_body);
        store(top - 16, a.first_body);
        store(top - 20, a.query);
        store(top - 24, a.output);
        store(top - 28, 0x2f4adeu);
        store(top - 32, gp[5]);
        store(frame + 8, gp[3]);
        store(frame + 4, gp[6]);
        store(frame, gp[7]);
        store(frame + 0x1cu, gp[1]);
    } else {
        store(top - 4, a.output);
        store(top - 8, a.key);
        store(top - 12, a.site() + 3);
        store(top - 16, gp[1]);
        store(top - 20, gp[6]);
    }
    if (a.method == Method::mopp_shape) return true;
    if (auto *stats = metrics()) {
        if (a.querying()) ++stats->queries;
        else if (a.filtering()) ++stats->filters;
        else ++stats->shapes;
        stats->stores += window.writes();
    }
    return true;
}

template<class Selected, class Dispatch, class Groups, class Children, class Queries>
bool run(State &parent, const Owner &owner, const Registers &gp, const Flags &flags, const Arguments &a,
         Dispatch dispatch, Groups groups, Children children, Queries queries) {
    if (world::verify_mode()) return false;
    Selected child{parent.memory, parent.observe, parent.services, parent.image};
    child.selected_observation_pcs = true;
    native_frame_simplex::copy_pair_state(child, parent);
    child.gp = gp;
    child.flags = flags;
    if (a.querying()) {
        child.gp[0] = a.collection;
        child.gp[2] = a.query;
    } else if (a.method != Method::mopp_shape) {
        // 30B634 still holds the shape in EAX. Its key is in EDI.
        child.gp[0] = a.filtering() ? a.output : a.key;
    }
    child.gp[4] = a.top - a.depth();
    world::Publication publication;
    const auto functions = a.querying() ? std::span<const world::Function>(world::published::f_1f6d10)
                         : a.filtering() ? std::span<const world::Function>(filter::functions)
                                         : std::span<const world::Function>(world::published::f_1f7c10);
    if (!world::admitted(child, functions, publication) || publication.cursor != &owner.cursor ||
        !initialize(owner, gp, a)) return false;

    // The full original argument block and saves are now visible. The
    // World child can reenter, fault or replace storage. Never retry it.
    auto kernel = [&](world::Port<Selected> &port) {
        if (a.querying()) {
            const world::AabbQueryInputs inputs{a.query, a.output};
            world::kernel_1f6d10(port, queries, &inputs);
        } else if (a.filtering()) {
            auto &g = port.gp;
            g[5] = a.top - 32u;
            g[4] = port.flags.logic(g[5] & 0xfffffff0u, 4);
            g[4] = port.flags.minus(g[4], 0x114u, 4) - 12u;
            g[7] = a.first_body;
            g[0] = a.parent;
            port.flags.logic(g[0], 4);
            port.at(0x1cbe87u);
            filter::Frame frame{port, dispatch, groups};
            frame.inputs = &a;
            frame.after_parent_load();
        } else {
            world::kernel_1f7c10(port, children, &a.key);
        }
    };
    try {
        world::run_kernel(child, publication, kernel);
    } catch (...) {
        native_frame_simplex::copy_pair_state(parent, child);
        throw;
    }
    native_frame_simplex::copy_pair_state(parent, child);
    return true;
}
} // namespace halo2::native_frame_collection
#endif
