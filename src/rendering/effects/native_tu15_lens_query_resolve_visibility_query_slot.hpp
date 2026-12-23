#pragma once
// Boundary adapter for D3D visibility query slot lookup/allocation, 402650.
#include "rendering/effects/native_tu15_lens_query_resolve_visibility_query_slot_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_lens_query_resolve_visibility_query_slot_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_lens_query_resolve_visibility_query_slot;
using Access = logic::lens_query_resolve_visibility_query_slot::Access;
using Outcome = logic::lens_query_resolve_visibility_query_slot::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LENS_QUERY_RESOLVE_VISIBILITY_QUERY_SLOT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LENS_QUERY_RESOLVE_VISIBILITY_QUERY_SLOT"); return v; }
enum Branch : unsigned { alloc_failed, resolved_keep_sentinel, resolved_reset_sentinel, branch_count };
static_assert(unsigned(Outcome::resolved_reset_sentinel) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Lens query resolve visibility query slot"}; return v; }

inline constexpr std::uint32_t sites[]{0x402651u, 0x402660u, 0x40267cu, 0x402689u, 0x402690u, 0x4026a5u};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::slot_sentinel_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::device_ptr_r) this->gp[ebx] = v;
        else if (a == Access::page_entry_r) this->gp[eax] = v;
        else if (a == Access::page_entry_reload_r) this->gp[edx] = v;
        else if (a == Access::device_flags_r) this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void push_ebx() { this->push(0x402650u, this->gp[ebx]); }
    std::uint32_t save_handle_and_page_index() {
        this->push(0x402657u, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
        this->push(0x40265au, this->gp[edi]);
        this->gp[edi] = this->flags.right(this->gp[esi], 8u, 4, false);
        return this->gp[edi];
    }
    bool is_zero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    std::uint32_t alloc_page() {
        this->push(0x40266bu, logic::kQueryPageAllocFlags);
        this->push(0x402670u, logic::kQueryPageBytes);
        this->call_routed(route, 0x402675u, 0x40267au, logic::kAllocQueryPageTarget);
        return this->gp[eax];
    }
    void epilog_failed() {
        this->gp[edi] = this->pop(0x402685u);
        this->gp[esi] = this->pop(0x402686u);
        this->gp[ebx] = this->pop(0x402687u);
        this->ret(0x402688u, 0u);
        this->publish(0x402688u);
    }
    std::uint32_t compute_slot_ptr(std::uint32_t page, std::uint8_t flags) {
        this->gp[esi] = this->flags.logic(this->gp[esi] & 0xffu, 4);
        this->gp[esi] = this->flags.shift(this->gp[esi], 4u, 4);
        this->gp[esi] = this->flags.plus(this->gp[esi], page, 4);
        this->flags.logic(flags & 4u, 1);
        this->gp[eax] = this->gp[esi];
        return this->gp[eax];
    }
    bool should_reset_sentinel() const { return this->flags.zf; }
    void epilog_resolved() {
        this->gp[edi] = this->pop(0x4026acu);
        this->gp[esi] = this->pop(0x4026adu);
        this->gp[ebx] = this->pop(0x4026aeu);
        this->ret(0x4026afu, 0u);
        this->publish(0x4026afu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::lens_query_resolve_visibility_query_slot::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x402650u, 0x4026afu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_lens_query_resolve_visibility_query_slot_detail
