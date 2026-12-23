#pragma once
// Boundary adapter for D3D visibility query begin, 4026B0.
#include "rendering/effects/native_tu15_lens_query_begin_visibility_query_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_lens_query_begin_visibility_query_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_lens_query_begin_visibility_query;
using Access = logic::lens_query_begin_visibility_query::Access;
using Outcome = logic::lens_query_begin_visibility_query::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_BEGIN_VISIBILITY_QUERY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_BEGIN_VISIBILITY_QUERY"); return v; }
enum Branch : unsigned { out_of_memory, emitted_inline, emitted_after_flush, branch_count };
static_assert(unsigned(Outcome::emitted_after_flush) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query begin visibility query"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x4026c4u, 0x4026cau, 0x4026cdu, 0x4026cfu, 0x4026d1u,
    0x4026d6u, 0x4026e5u, 0x4026f1u, 0x4026feu, 0x402704u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::push_put_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::device_ptr_r) this->gp[edi] = v;
        else if (a == Access::device_fence_r || a == Access::push_put_r || a == Access::min_space_r) this->gp[eax] = v;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter_and_resolve_slot() {
        this->push(0x4026b0u, this->gp[esi]);
        this->call_routed(route, 0x4026b1u, 0x4026b6u, logic::kResolveSlotTarget);
        this->gp[esi] = this->gp[eax];
        this->flags.logic(this->gp[esi] & this->gp[esi], 4);
        return this->gp[esi];
    }
    void epilog_oom() {
        this->gp[eax] = logic::kEOutOfMemory;
        this->gp[esi] = this->pop(0x4026c1u);
        this->ret(0x4026c2u, 0u);
        this->publish(0x4026c2u);
    }
    void push_edi() { this->push(0x4026c3u, this->gp[edi]); }
    bool needs_flush(std::uint32_t put, std::uint32_t lim) {
        this->flags.minus(put, lim, 4);
        return !this->flags.cf;
    }
    std::uint32_t flush_push_buffer(std::uint32_t min_sp) {
        this->gp[ecx] = this->flags.right(min_sp, 1u, 4, false);
        this->push(0x4026dfu, this->gp[ecx]);
        this->call_routed(route, 0x4026e0u, 0x4026e5u, logic::kFlushPushBufferTarget);
        return this->gp[eax];
    }
    std::uint32_t mask_slot_lo(std::uint32_t slot) {
        this->gp[esi] = this->flags.logic(slot & 0xeffffffu, 4);
        return this->gp[esi];
    }
    std::uint32_t tag_slot_gpu(std::uint32_t masked) {
        this->gp[esi] = this->flags.logic(masked | 0x1000000u, 4);
        return this->gp[esi];
    }
    std::uint32_t advance_put(std::uint32_t put) {
        this->gp[eax] = this->flags.plus(put, 0xcu, 4);
        return this->gp[eax];
    }
    void epilog_ok() {
        this->gp[edi] = this->pop(0x402706u);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[esi] = this->pop(0x402709u);
        this->ret(0x40270au, 0u);
        this->publish(0x40270au);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_begin_visibility_query::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x4026b0u, 0x40270au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_lens_query_begin_visibility_query_detail
