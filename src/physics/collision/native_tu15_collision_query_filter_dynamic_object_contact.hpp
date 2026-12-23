#pragma once
// Boundary adapter for dynamic object collision contact filter, 1CE2C0
// (native_tu15_collision_query_filter_dynamic_object_contact_systems.hpp).
// ABI: __stdcall(body_ptr, pair_arg), returns 1.0f in x87 ST(0), RET 8.
#include "physics/collision/native_tu15_collision_query_filter_dynamic_object_contact_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <cstdint>

namespace halo2::native_collision_query_filter_dynamic_object_contact_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_collision_query_filter_dynamic_object_contact;
using Outcome = logic::collision_query_filter_dynamic_object_contact::Outcome;

inline bool reference_mode() {
    static const bool v = flag("HALO2_REFERENCE_COLLISION_QUERY_FILTER_DYNAMIC_OBJECT_CONTACT");
    return v;
}
inline bool verify_mode() {
    static const bool v = flag("HALO2_VERIFY_COLLISION_QUERY_FILTER_DYNAMIC_OBJECT_CONTACT");
    return v;
}
enum Branch : unsigned {
    null_arg_filtered,
    nonnull_arg_filtered,
    not_dynamic_type,
    null_object_ref,
    invalid_object_handle,
    woke_object,
    branch_count,
};
static_assert(unsigned(Outcome::woke_object) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Collision query filter dynamic object contact"}; return v; }

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    bool load_entity_header() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[eax] = this->read(0x1ce2c0u, gp[esp] + 4u, 4);
        flags.logic(gp[eax] & gp[eax], 4);
        this->push(0x1ce2c6u, gp[edi]);
        if (flags.zf) {
            gp[edi] = flags.logic(gp[edi] ^ gp[edi], 4);
            return false;
        }
        gp[edi] = gp[eax] + logic::kEntityHeaderDelta;
        return true;
    }

    bool invoke_world_filter() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x1ce2d0u, logic::globals::kPhysicsWorldPtr, 4);
        this->push(0x1ce2d6u, gp[esi]);
        gp[esi] = this->read(0x1ce2d7u, gp[ecx] + 0xd0u, 4);
        gp[esi] = flags.plus(gp[esi], 8u, 4);
        this->call_routed(route, 0x1ce2e0u, 0x1ce2e5u, logic::globals::kGetContextTarget);
        gp[edx] = this->read(0x1ce2e5u, gp[esi], 4);
        gp[eax] = flags.plus(gp[eax], 0xcu, 4);
        this->push(0x1ce2eau, gp[eax]);
        this->push(0x1ce2ebu, gp[edi]);
        gp[eax] = gp[esp] + 0x14u;
        this->push(0x1ce2f0u, gp[eax]);
        gp[ecx] = gp[esi];
        const auto filter_fn = this->read(0x1ce2f3u, gp[edx], 4);
        this->call_routed(route, 0x1ce2f3u, 0x1ce2f5u, filter_fn);
        flags.minus(this->read(0x1ce2f5u, gp[eax], 1), 0u, 1);
        gp[esi] = this->pop(0x1ce2f8u);
        return !flags.zf;
    }

    bool is_dynamic_type() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        flags.minus(this->read(0x1ce2fbu, gp[edi] + 0x18u, 4), logic::kDynamicTypeId, 4);
        return flags.zf;
    }

    bool has_object_ref() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[ecx] = this->read(0x1ce301u, gp[edi] + 0x20u, 4);
        flags.logic(gp[ecx] & gp[ecx], 4);
        return !flags.zf;
    }

    bool resolve_object_handle() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        this->call_routed(route, 0x1ce308u, 0x1ce30du, logic::globals::kResolveObjectTarget);
        flags.minus(gp[eax], 0xffffffffu, 4);
        return !flags.zf;
    }

    void wake_object() {
        auto &gp = this->gp;
        auto &flags = this->flags;
        gp[edx] = this->read(0x1ce312u, logic::globals::kObjectArrayPtr, 4);
        gp[eax] = flags.logic(gp[eax] & 0xffffu, 4);
        gp[ecx] = gp[eax] + gp[eax] * 4u;
        gp[eax] = this->read(0x1ce320u, gp[edx] + 0x44u, 4);
        gp[ecx] = flags.shift(gp[ecx], 5u, 4);
        gp[ecx] = this->read(0x1ce326u, 8u + gp[ecx] + gp[eax], 4);
        this->push(0x1ce32au, gp[ecx]);
        const auto dl = flags.logic((gp[edx] & 0xffu) ^ (gp[edx] & 0xffu), 1);
        gp[edx] = (gp[edx] & 0xffffff00u) | (dl & 0xffu);
        this->call_routed(route, 0x1ce32du, 0x1ce332u, logic::globals::kWakeObjectTarget);
    }

    void finish() {
        auto &gp = this->gp;
        const auto one_bits = this->read(0x1ce332u, logic::globals::kOneFloat, 4);
        this->s.fp.push(static_cast<long double>(std::bit_cast<float>(one_bits)));
        this->s.fp.status &= ~0x200u;
        gp[edi] = this->pop(0x1ce338u);
        this->ret(0x1ce339u, 8u);
        this->publish(0x1ce339u);
    }

    void run() {
        const auto outcome = logic::collision_query_filter_dynamic_object_contact::run(*this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
inline bool bridge(State &s, Reference reference, Route route) {
    return run_owner(
        s, 0x1ce2c0u, 0x1ce339u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>{v, c, t, route}; });
}
} // namespace halo2::native_collision_query_filter_dynamic_object_contact_detail
