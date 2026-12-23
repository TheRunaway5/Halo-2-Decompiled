#pragma once
#include "physics/runtime/native_tu15_frame_instance_query_scope.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "physics/runtime/native_tu15_update_queries_frame.hpp"
#include "physics/runtime/native_tu15_frame_live_state.hpp"

#include "physics/runtime/native_tu15_mopp_oriented_aabb_query.hpp"

namespace halo2::native_frame_instance_query {
// Continue the same typed packet only through the last argument load.
namespace oriented = native_mopp_oriented_aabb_query_detail;
using Access = oriented::Access;
template <class LiveState, class Route> struct Prepared : oriented::Adapter<LiveState, Route> {
    using Base = oriented::Adapter<LiveState, Route>;
    Transfer &x;
    Prepared(LiveState &s, Word *pc, Route &route, Transfer &input) : Base(s, pc, nullptr, route), x(input) {}
    // 30A020..30A029. Both saves precede the first argument read and
    // can themselves activate an observer.
    void open_frame() {
        auto &g = this->gp;
        auto push = [&](Word pc, Word value) {
            if (x.put(this->s, pc, g[4] - 4, value)) {
                g[4] -= 4;
                return;
            }
            this->push(pc, value);
        };
        push(0x30a020, g[5]);
        g[5] = g[4];
        g[4] = this->flags.logic(g[4] & ~15u, 4);
        g[4] = this->flags.minus(g[4], 0x6c, 4);
        push(0x30a029, g[6]);
    }
    struct Inputs : native_object_tick_detail::boundary::Memory<Base> {
        using Memory = native_object_tick_detail::boundary::Memory<Base>;
        Transfer &x;
        Word load32(Access slot, Word address) {
            using enum Access;
            if (!x.valid)
                return Memory::load32(slot, address);
            Word value;
            switch (slot) {
            case arg_key_array:
                value = x.args.hits;
                break;
            case arg_code:
                value = x.code;
                break;
            case arg_half_extents:
                value = x.args.extents;
                break;
            case arg_tolerance:
                value = x.args.tolerance;
                break;
            case arg_transform:
                value = x.args.transform;
                break;
            default:
                return Memory::load32(slot, address);
            }
            this->b.at(this->b.instruction(slot, address));
            this->b.loaded(slot, address, value);
            ++x.reads;
            return value;
        }
        void store32(Access slot, Word address, Word value) {
            using enum Access;
            if ((slot == cache_key_array_store || slot == cache_code_store || slot == tolerance_spill) &&
                x.put(this->b.s, this->b.instruction(slot, address), address, value))
                return;
            Memory::store32(slot, address, value);
        }
    };
    void run() {
        Inputs memory{{*this}, x};
        oriented::logic::run(memory, *this);
    }
};
template <class LiveState, class Route, class Reference>
bool invoke(LiveState &s, Transfer &x, Route route, Reference reference) {
    if (!x.valid || oriented::verify_mode())
        return false;
    return oriented::run_owner(s, 0x30a020u, 0x30a1d4u, oriented::reference_mode(), false, oriented::coverage(),
                               oriented::summary(), reference,
                               [&](LiveState &v, Word *pc, native_object_tick_detail::Trace<LiveState> *) {
                                   return Prepared<LiveState, Route>{v, pc, route, x};
                               });
}

template <class LiveState, class Child, class Dispatch>
void deliver(State &parent, Transfer &x, Child construct, Dispatch dispatch) {
    auto *stats = metrics();
    // Use the live support unit's own FP boundary. If the traversal changes
    // control or sticky bits, restore the ABI after its host scope unwinds.
    std::optional<SourcePhysicsContactRuntimeAbi> changed;
    try {
        native_live_support::FpScope controls(x.controls);
        LiveState child{parent.memory, parent.observe, parent.services, parent.image};
        native_frame_tick::copy_live_state(child, parent);
        const auto exceptions = child.fp.status & 63u;
        try {
            auto call = [&](LiveState &state) {
                auto route = [&](auto &v, Word target, Word site) { dispatch(v, target, site, false); };
                // A late refusal resumes at 30A020, never at 2E9640.
                if (!invoke(state, x, route, construct)) {
                    x.valid = false;
                    construct(state);
                }
            };
            native_update_queries::Update<LiveState>{{child}}.invoke_aligned(call, &x);
        } catch (...) {
            changed.emplace(child.save());
            throw;
        }
        const auto exit = native_motion_transfer::controls();
        if (exit.x87_control_word != x.controls.x87_control_word || exit.mxcsr != x.controls.mxcsr ||
            (child.fp.word() & 63u) != exceptions)
            changed.emplace(child.save());
        else
            native_frame_tick::copy_live_state(parent, child);
    } catch (...) {
        if (stats) {
            ++stats->faults;
            stats->late += !x.valid;
            stats->arguments += x.reads;
        }
        if (changed)
            parent.load(*changed);
        throw;
    }
    if (changed)
        parent.load(*changed);
    if (stats) {
        ++stats->direct;
        stats->late += !x.valid;
        stats->arguments += x.reads;
    }
}
} // namespace halo2::native_frame_instance_query
