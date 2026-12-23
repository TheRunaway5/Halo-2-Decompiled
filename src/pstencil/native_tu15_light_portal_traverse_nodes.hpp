#pragma once
// Boundary adapter for portal cluster node traverse & callback, 175F00
// (native_tu15_light_portal_traverse_nodes_systems.hpp).
// ABI: custom register + stdcall (EBX=pool, EDI=bucket table, 4 stack args), RET 16.
// HALO2_REFERENCE_LIGHT_PORTAL_TRAVERSE_NODES=1 restores the translated body.
// HALO2_VERIFY_LIGHT_PORTAL_TRAVERSE_NODES=1 records the native run and replays
// the unmodified translated body against it.
#include "pstencil/native_tu15_light_portal_traverse_nodes_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_light_portal_traverse_nodes_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_light_portal_traverse_nodes;
using Outcome = logic::light_portal_traverse_nodes::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_LIGHT_PORTAL_TRAVERSE_NODES");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_LIGHT_PORTAL_TRAVERSE_NODES");
    return v;
}
enum Branch : unsigned {
    empty_pool,
    completed_no_callbacks,
    completed_with_callbacks,
    stopped_by_callback,
    branch_count,
};
static_assert(unsigned(Outcome::stopped_by_callback) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Light portal traverse nodes"}; return v; }

template<class State, class CallbackFn>
struct Adapter : Port<State> {
    CallbackFn &callback_fn;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CallbackFn &cb)
        : Port<State>(s, c, t, {}), callback_fn(cb) {}

    static std::uint32_t sign_extend16(std::uint32_t v) {
        return std::uint32_t(std::int32_t(std::int16_t(v & 0xffffu)));
    }

    bool begin_iteration() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[esp] = flags.minus(gp[esp], 8u, 4);
        gp[eax] = this->read(0x175f03u, gp[ebx], 4);
        this->push(0x175f05u, gp[esi]);
        gp[esi] = flags.logic(0u, 4);
        flags.logic(gp[eax], 4);
        this->store(0x175f0au, gp[esp] + 8u, 4, gp[eax]);
        if (flags.zf || (flags.sf != flags.of)) return false;
        gp[eax] = gp[ebx] + logic::kFirstKeyOffset;
        this->store(0x175f13u, gp[esp] + 4u, 4, gp[eax]);
        this->push(0x175f17u, gp[ebp]);
        return true;
    }

    bool node_is_bucket_head() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x175f20u, gp[esp] + 8u, 4);
        gp[edx] = sign_extend16(this->read(0x175f24u, gp[ecx], 2));
        gp[eax] = sign_extend16(gp[edx]);
        gp[ecx] = flags.logic(gp[eax] & 0x1fu, 4);
        gp[ebp] = flags.shift(1u, gp[ecx] & 0xffu, 4);
        gp[ecx] = flags.right(gp[eax], 5u, 4, true);
        const std::uint32_t word = this->read(0x175f3bu, gp[edi] + gp[ecx] * 4u, 4);
        flags.logic(word & gp[ebp], 4);
        if (!flags.zf) {
            gp[eax] = sign_extend16(this->read(0x175f40u, logic::kBucketHeadsOffset + gp[edi] + gp[eax] * 2u, 2));
        } else {
            gp[eax] = flags.logic(gp[eax] | 0xffffffffu, 4);
        }
        gp[eax] = sign_extend16(gp[eax]);
        flags.minus(gp[esi], gp[eax], 4);
        return flags.zf;
    }

    bool invoke_node_callback() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x175f51u, gp[esp] + 0x20u, 4);
        gp[eax] = this->read(0x175f55u, gp[esp] + 0x18u, 4);
        this->push(0x175f59u, gp[edx]);
        gp[edx] = this->read(0x175f5au, gp[esp] + 0x20u, 4);
        this->push(0x175f5eu, gp[esi]);
        this->push(0x175f5fu, gp[ecx]);
        this->push(0x175f60u, gp[edx]);
        gp[edx] = this->read(0x175f61u, gp[esp] + 0x24u, 4);
        this->push(0x175f65u, gp[eax]);
        this->push(0x175f66u, gp[ebx]);
        this->push(0x175f67u, gp[edi]);
        this->call(0x175f68u, 0x175f6du, logic::kNodeCallbackTarget, callback_fn);
        flags.logic(gp[eax] & 0xffu, 1);
        return !flags.zf;
    }

    bool advance_node() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x175f71u, gp[esp] + 8u, 4);
        gp[eax] = this->read(0x175f75u, gp[esp] + 0xcu, 4);
        gp[esi] = flags.increment(gp[esi], 4, false);
        gp[ecx] = flags.plus(gp[ecx], logic::kNodeStride, 4);
        flags.minus(gp[esi], gp[eax], 4);
        this->store(0x175f7fu, gp[esp] + 8u, 4, gp[ecx]);
        return flags.sf != flags.of;
    }

    void end_iteration() {
        this->gp[ebp] = this->pop(0x175f85u);
    }

    void run() {
        const auto outcome = logic::light_portal_traverse_nodes::traverse(*this);
        this->reached(unsigned(outcome));
        this->gp[esi] = this->pop(0x175f86u);
        this->gp[esp] = this->flags.plus(this->gp[esp], 8u, 4);
        this->ret(0x175f8au, 16u);
        this->publish(0x175f8au);
    }
};

template<class State, class Reference, class CallbackFn>
inline bool bridge(State &s, Reference &&reference, CallbackFn &&callback_fn) {
    return run_owner(
        s, 0x175f00u, 0x175f8au, reference_mode(), verify_mode(), coverage(), summary(),
        std::forward<Reference>(reference),
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, std::decay_t<CallbackFn>>{v, c, t, callback_fn};
        });
}
} // namespace halo2::native_light_portal_traverse_nodes_detail
