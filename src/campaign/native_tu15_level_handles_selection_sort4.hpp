#pragma once
// Boundary adapter for 4-byte element selection sort helper, 140BC0
// (native_tu15_level_handles_selection_sort4_systems.hpp).
// ABI: EAX = hi*, stdcall (lo*, cmp_fn, ctx) -> void, RET 12.
// HALO2_REFERENCE_LEVEL_HANDLES_SELECTION_SORT4=1 restores the translated body.
// HALO2_VERIFY_LEVEL_HANDLES_SELECTION_SORT4=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_level_handles_selection_sort4_systems.hpp"
#include "audio/native_tu15_portal_gain_transfer.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_level_handles_selection_sort4_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_level_handles_selection_sort4;
using Access = logic::level_handles_selection_sort4::Access;
using Outcome = logic::level_handles_selection_sort4::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LEVEL_HANDLES_SELECTION_SORT4"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LEVEL_HANDLES_SELECTION_SORT4"); return v; }
enum Branch : unsigned {
    empty_or_single,
    sorted_range,
    branch_count,
};
static_assert(unsigned(Outcome::sorted_range) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Level handles selection sort4"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x140bc1u, 0x140be0u, 0x140be4u, 0x140be6u, 0x140bebu, 0x140bfbu, 0x140bfdu, 0x140bffu, 0x140c01u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::swap_hi_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r)
        : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void push_ebp() { this->push(0x140bc0u, this->gp[ebp]); }
    std::uint32_t push_edi_and_set_hi() {
        this->push(0x140bc5u, this->gp[edi]);
        this->gp[edi] = this->gp[eax];
        return this->gp[edi];
    }
    bool has_more_than_one(std::uint32_t hi, std::uint32_t lo) {
        this->flags.minus(hi, lo, 4);
        return !this->flags.cf && !this->flags.zf;
    }
    void push_ebx_esi() {
        this->push(0x140bccu, this->gp[ebx]);
        this->push(0x140bcdu, this->gp[esi]);
    }
    std::uint32_t init_scan(std::uint32_t lo) {
        this->gp[esi] = lo + 4u;
        return this->gp[esi];
    }
    bool init_scan_has_work(std::uint32_t cur, std::uint32_t hi, std::uint32_t &best) {
        this->flags.minus(cur, hi, 4);
        this->gp[ebx] = best;
        return this->flags.cf || this->flags.zf;
    }
    bool try_compare(std::uint32_t ctx, std::uint32_t best_val, std::uint32_t cand_val) {
        return native_portal_gain_transfer::compare(*this, {ctx, best_val, cand_val});
    }
    void push_cmp_args(std::uint32_t ctx, std::uint32_t best_val, std::uint32_t cand_val) {
        this->push(0x140be8u, ctx);
        this->push(0x140be9u, best_val);
        this->push(0x140beau, cand_val);
    }
    void call_cmp(std::uint32_t cmp_fn) {
        this->call_routed(route, 0x140bebu, 0x140befu, cmp_fn);
    }
    void update_best(std::uint32_t cur, std::uint32_t &best) {
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        if (!this->flags.zf) {
            this->gp[ebx] = cur;
            best = cur;
        }
    }
    bool advance_scan(std::uint32_t &cur, std::uint32_t hi, std::uint32_t stride) {
        this->gp[esi] = this->flags.plus(this->gp[esi], stride, 4);
        cur = this->gp[esi];
        this->flags.minus(this->gp[esi], hi, 4);
        return this->flags.cf || this->flags.zf;
    }
    bool retreat_hi(std::uint32_t &hi, std::uint32_t lo, std::uint32_t stride) {
        this->gp[edi] = this->flags.minus(this->gp[edi], stride, 4);
        hi = this->gp[edi];
        this->flags.minus(this->gp[edi], lo, 4);
        return !this->flags.cf && !this->flags.zf;
    }
    void finish_sorted(std::uint32_t pop_bytes) {
        this->gp[esi] = this->pop(0x140c0au);
        this->gp[ebx] = this->pop(0x140c0bu);
        finish_early(pop_bytes);
    }
    void finish_early(std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x140c0cu);
        this->gp[ebp] = this->pop(0x140c0du);
        this->ret(0x140c0eu, pop_bytes);
        this->publish(0x140c0eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_lo_read: this->gp[ebp] = v; break;
        case arg_ctx_read:
        case swap_best_read: this->gp[eax] = v; break;
        case best_val_read:
        case swap_hi_read: this->gp[ecx] = v; break;
        case cand_val_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::level_handles_selection_sort4::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x140bc0u, 0x140c0eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_level_handles_selection_sort4_detail
