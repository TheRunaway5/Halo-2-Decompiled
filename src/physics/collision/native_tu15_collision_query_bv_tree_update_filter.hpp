#pragma once
// Boundary adapter for Havok BV-tree agent updateShapeCollectionFilter, 2F3260.
// ABI: __thiscall(this=ECX, bodyA, bodyB, input), RET 12.
#include "physics/collision/native_tu15_collision_query_bv_tree_update_filter_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <cstdint>

namespace halo2::native_collision_query_bv_tree_update_filter_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_bv_tree_update_filter;
using Outcome = logic::collision_query_bv_tree_update_filter::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_BV_TREE_UPDATE_FILTER");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_BV_TREE_UPDATE_FILTER");
    return v;
}
enum Branch : unsigned {
    empty_list,
    filtered_already_null,
    filtered_cleaned_up,
    enabled_created_agent,
    enabled_updated_agent,
    branch_count,
};
static_assert(unsigned(Outcome::enabled_updated_agent) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query BV-tree update filter"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    bool prologue_and_check_count() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->push(0x2f3260u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = flags.minus(gp[esp], logic::kFrameBytes, 4);
        this->push(0x2f326cu, gp[ebx]);
        this->push(0x2f326du, gp[esi]);
        this->push(0x2f326eu, gp[edi]);
        gp[edi] = this->read(0x2f326fu, gp[ebp] + 0xcu, 4);
        gp[eax] = this->read(0x2f3272u, gp[edi], 4);
        gp[esi] = gp[ecx];
        gp[ecx] = this->read(0x2f3276u, gp[eax] + 0xcu, 4);
        gp[eax] = this->read(0x2f3279u, gp[esi] + 0x10u, 4);
        gp[ebx] = flags.logic(gp[ebx] ^ gp[ebx], 4);
        flags.minus(gp[eax], gp[ebx], 4);
        this->store(0x2f3280u, gp[esp] + 0x18u, 4, gp[ecx]);
        this->store(0x2f3284u, gp[esp] + 0x14u, 4, gp[ebx]);
        return !(flags.zf || (flags.sf != flags.of));
    }

    void reload_loop_vars() {
        auto &gp = this->gp;
        gp[edi] = this->read(0x2f3290u, gp[ebp] + 0xcu, 4);
        gp[ecx] = this->read(0x2f3293u, gp[esp] + 0x18u, 4);
    }

    bool query_child_and_filter() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = this->read(0x2f3297u, gp[ecx], 4);
        gp[eax] = gp[esp] + 0x30u;
        this->push(0x2f329du, gp[eax]);
        gp[eax] = this->read(0x2f329eu, gp[esi] + 0xcu, 4);
        gp[eax] = this->read(0x2f32a1u, gp[ebx] + gp[eax], 4);
        this->push(0x2f32a4u, gp[eax]);
        const auto get_shape = this->read(0x2f32a5u, gp[edx] + logic::kVtableGetChildShapeOff, 4);
        this->call_routed(route, 0x2f32a5u, 0x2f32a8u, get_shape);
        gp[ecx] = this->read(0x2f32a8u, gp[edi] + 8u, 4);
        gp[edx] = this->read(0x2f32abu, gp[esi] + 0xcu, 4);
        gp[edx] = flags.plus(gp[edx], gp[ebx], 4);
        this->store(0x2f32b0u, gp[esp] + 0x2cu, 4, gp[edi]);
        gp[edi] = this->read(0x2f32b4u, gp[ebp] + 0x10u, 4);
        this->store(0x2f32b7u, gp[esp] + 0x28u, 4, gp[ecx]);
        gp[ecx] = this->read(0x2f32bbu, gp[edx], 4);
        this->store(0x2f32bdu, gp[esp] + 0x24u, 4, gp[ecx]);
        gp[ecx] = this->read(0x2f32c1u, gp[edi] + 4u, 4);
        this->store(0x2f32c4u, gp[esp] + 0x20u, 4, gp[eax]);
        gp[edx] = this->read(0x2f32c8u, gp[edx], 4);
        gp[eax] = this->read(0x2f32cau, gp[ecx], 4);
        this->push(0x2f32ccu, gp[edx]);
        gp[edx] = this->read(0x2f32cdu, gp[esp] + 0x1cu, 4);
        this->push(0x2f32d1u, gp[edx]);
        gp[edx] = this->read(0x2f32d2u, gp[ebp] + 0xcu, 4);
        this->push(0x2f32d5u, gp[edx]);
        gp[edx] = this->read(0x2f32d6u, gp[ebp] + 8u, 4);
        this->push(0x2f32d9u, gp[edx]);
        this->push(0x2f32dau, gp[edi]);
        gp[edx] = gp[esp] + 0x27u;
        this->push(0x2f32dfu, gp[edx]);
        const auto filter_fn = this->read(0x2f32e0u, gp[eax] + logic::kVtableFilterEnabledOff, 4);
        this->call_routed(route, 0x2f32e0u, 0x2f32e2u, filter_fn);
        flags.minus(this->read(0x2f32e2u, gp[eax], 1), 0u, 1);
        return !flags.zf;
    }

    bool check_agent_is_null_for_enable() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2f32e7u, gp[esi] + 0xcu, 4);
        gp[ecx] = this->read(0x2f32eau, 8u + gp[ebx] + gp[eax], 4);
        this->store(0x2f32eeu, gp[esp] + 0xcu, 4, gp[ecx]);
        this->call_routed(route, 0x2f32f2u, 0x2f32f7u, logic::globals::kNullAgentTarget);
        gp[ecx] = this->read(0x2f32f7u, gp[esp] + 0xcu, 4);
        flags.minus(gp[ecx], gp[eax], 4);
        return flags.zf;
    }

    void create_child_agent() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = this->read(0x2f32ffu, gp[esi] + 8u, 4);
        gp[ecx] = this->read(0x2f3302u, gp[ebp] + 8u, 4);
        gp[ecx] = this->read(0x2f3305u, gp[ecx], 4);
        gp[eax] = this->read(0x2f3307u, gp[edi], 4);
        this->store(0x2f3309u, gp[esp] + 0x1cu, 4, gp[edx]);
        gp[edx] = this->read(0x2f330du, gp[ecx], 4);
        this->store(0x2f330fu, gp[esp] + 0xcu, 4, gp[eax]);
        const auto type_a = this->read(0x2f3313u, gp[edx] + logic::kVtableGetTypeOff, 4);
        this->call_routed(route, 0x2f3313u, 0x2f3316u, type_a);
        gp[ecx] = this->read(0x2f3316u, gp[esp] + 0x20u, 4);
        gp[edi] = gp[eax];
        gp[eax] = this->read(0x2f331cu, gp[ecx], 4);
        const auto type_b = this->read(0x2f331eu, gp[eax] + logic::kVtableGetTypeOff, 4);
        this->call_routed(route, 0x2f331eu, 0x2f3321u, type_b);
        gp[ecx] = this->read(0x2f3321u, gp[esp] + 0xcu, 4);
        gp[edx] = this->read(0x2f3325u, gp[esp] + 0x1cu, 4);
        gp[edi] = flags.shift(gp[edi], 5u, 4);
        gp[edi] = flags.plus(gp[edi], gp[eax], 4);
        gp[eax] = this->read(0x2f332eu, logic::kCreateAgentTableOff + gp[ecx] + gp[edi] * 4u, 4);
        gp[ecx] = this->read(0x2f3335u, gp[ebp] + 0x10u, 4);
        gp[edi] = this->read(0x2f3338u, gp[esi] + 0xcu, 4);
        this->push(0x2f333bu, gp[edx]);
        this->push(0x2f333cu, gp[ecx]);
        gp[ecx] = this->read(0x2f333du, gp[ebp] + 8u, 4);
        gp[edx] = gp[esp] + 0x28u;
        this->push(0x2f3344u, gp[edx]);
        this->push(0x2f3345u, gp[ecx]);
        gp[edi] = flags.plus(gp[edi], gp[ebx], 4);
        this->call_routed(route, 0x2f3348u, 0x2f334au, gp[eax]);
        gp[esp] = flags.plus(gp[esp], 0x10u, 4);
        this->store(0x2f3381u, gp[edi] + 8u, 4, gp[eax]);
    }

    void update_existing_agent() {
        auto &gp = this->gp;
        gp[edx] = this->read(0x2f334fu, gp[ecx], 4);
        this->push(0x2f3351u, gp[edi]);
        gp[eax] = gp[esp] + 0x24u;
        this->push(0x2f3356u, gp[eax]);
        gp[eax] = this->read(0x2f3357u, gp[ebp] + 8u, 4);
        this->push(0x2f335au, gp[eax]);
        const auto upd_fn = this->read(0x2f335bu, gp[edx] + logic::kVtableUpdateFilterOff, 4);
        this->call_routed(route, 0x2f335bu, 0x2f335eu, upd_fn);
    }

    bool cleanup_agent_if_non_null() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x2f3360u, gp[esi] + 0xcu, 4);
        gp[edi] = this->read(0x2f3363u, 8u + gp[ebx] + gp[ecx], 4);
        this->call_routed(route, 0x2f3367u, 0x2f336cu, logic::globals::kNullAgentTarget);
        flags.minus(gp[edi], gp[eax], 4);
        if (flags.zf) return false;
        gp[edx] = this->read(0x2f3370u, gp[edi], 4);
        gp[ecx] = gp[edi];
        const auto cleanup_fn = this->read(0x2f3374u, gp[edx] + logic::kVtableCleanupOff, 4);
        this->call_routed(route, 0x2f3374u, 0x2f3377u, cleanup_fn);
        gp[edi] = this->read(0x2f3377u, gp[esi] + 0xcu, 4);
        gp[edi] = flags.plus(gp[edi], gp[ebx], 4);
        this->call_routed(route, 0x2f337cu, 0x2f3381u, logic::globals::kNullAgentTarget);
        this->store(0x2f3381u, gp[edi] + 8u, 4, gp[eax]);
        return true;
    }

    bool advance_loop() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x2f3384u, gp[esp] + 0x14u, 4);
        gp[ecx] = this->read(0x2f3388u, gp[esi] + 0x10u, 4);
        gp[eax] = flags.increment(gp[eax], 4, false);
        gp[ebx] = flags.plus(gp[ebx], logic::kEntryStride, 4);
        flags.minus(gp[eax], gp[ecx], 4);
        this->store(0x2f3391u, gp[esp] + 0x14u, 4, gp[eax]);
        return flags.sf != flags.of;
    }

    void epilogue() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x2f339bu);
        gp[esi] = this->pop(0x2f339cu);
        gp[ebx] = this->pop(0x2f339du);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x2f33a0u);
        this->ret(0x2f33a1u, 12u);
        this->publish(0x2f33a1u);
    }

    void run() {
        const auto outcome = logic::collision_query_bv_tree_update_filter::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x2f3260u, 0x2f33a1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_bv_tree_update_filter_detail
