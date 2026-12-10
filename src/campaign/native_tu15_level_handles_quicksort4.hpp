#pragma once
// Boundary adapter for iterative 4-byte element quicksort, 140910
// (native_tu15_level_handles_quicksort4_systems.hpp).
// ABI: EAX = count, ECX = base*, stdcall (unused/ctx?, cmp_fn, ctx) -> void, RET 12.
// Direct child: 140BC0.
// HALO2_REFERENCE_LEVEL_HANDLES_QUICKSORT4=1 restores the translated body.
// HALO2_VERIFY_LEVEL_HANDLES_QUICKSORT4=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_level_handles_quicksort4_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_level_handles_quicksort4_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_level_handles_quicksort4;
using Access = logic::level_handles_quicksort4::Access;
using Outcome = logic::level_handles_quicksort4::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LEVEL_HANDLES_QUICKSORT4"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LEVEL_HANDLES_QUICKSORT4"); return v; }
enum Branch : unsigned {
    fewer_than_two,
    small_sort_only,
    quicksort_partitioned,
    branch_count,
};
static_assert(unsigned(Outcome::quicksort_partitioned) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Level handles quicksort4"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x140924u, 0x14093eu, 0x140945u, 0x140956u, 0x14095bu, 0x140965u, 0x140969u,
    0x140972u, 0x140976u, 0x14097cu, 0x14097eu,
    0x14098cu, 0x140993u, 0x140995u, 0x14099au,
    0x1409acu, 0x1409b3u, 0x1409b5u, 0x1409bau,
    0x1409c9u, 0x1409cbu, 0x1409cdu, 0x1409cfu,
    0x1409d3u, 0x1409d5u, 0x1409d7u, 0x1409d9u,
    0x1409f7u, 0x1409feu, 0x140a02u, 0x140a0au,
    0x140a21u, 0x140a25u, 0x140a29u, 0x140a31u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::push_right_depth_write) + 1u);

struct Range { std::uint32_t lo, hi; };
struct Cursors { std::uint32_t left, right; };

template<class State, class Route, class ShortSortChild> struct Adapter : Port<State> {
    Route &route;
    ShortSortChild &short_sort_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r, ShortSortChild &sc)
        : Port<State>(s, c, t, {}), route(r), short_sort_child(sc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    bool prologue_and_check_min_count(std::uint32_t frame, std::uint32_t min_cnt) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->flags.minus(this->gp[eax], min_cnt, 4);
        this->push(0x140919u, this->gp[esi]);
        this->gp[esi] = this->gp[ecx];
        return !this->flags.cf;
    }
    void push_ebp_ebx() {
        this->push(0x140922u, this->gp[ebp]);
        this->push(0x140923u, this->gp[ebx]);
    }
    Range init_range_and_push_edi() {
        this->gp[ebp] = this->gp[esi] + this->gp[eax] * 4u - 4u;
        this->push(0x140930u, this->gp[edi]);
        return {this->gp[esi], this->gp[ebp]};
    }
    bool is_small_partition(std::uint32_t lo, std::uint32_t hi, std::uint32_t thresh) {
        this->gp[eax] = hi;
        this->gp[eax] = this->flags.minus(this->gp[eax], lo, 4);
        this->gp[eax] = this->flags.right(this->gp[eax], 2u, 4, true);
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->flags.minus(this->gp[eax], thresh, 4);
        return this->flags.cf || this->flags.zf;
    }
    void call_selection_sort(std::uint32_t ctx, std::uint32_t cmp, std::uint32_t lo, std::uint32_t hi, std::uint32_t target) {
        this->push(0x14094cu, ctx);
        this->push(0x14094du, cmp);
        this->push(0x14094eu, lo);
        this->gp[eax] = hi;
        this->call(0x140951u, 0x140956u, target, short_sort_child);
    }
    std::uint32_t compute_mid_addr(std::uint32_t lo) {
        this->gp[eax] = this->flags.right(this->gp[eax], 1u, 4, false);
        return lo + this->gp[eax] * 4u;
    }
    void set_eax(std::uint32_t v) { this->gp[eax] = v; }
    Cursors init_partition_cursors(std::uint32_t lo, std::uint32_t hi) {
        this->gp[ebx] = lo;
        this->gp[edi] = hi + 4u;
        return {this->gp[ebx], this->gp[edi]};
    }
    bool advance_left_cursor(std::uint32_t &left, std::uint32_t hi) {
        this->gp[ebx] = this->flags.plus(this->gp[ebx], 4u, 4);
        left = this->gp[ebx];
        this->flags.minus(this->gp[ebx], hi, 4);
        return this->flags.cf || this->flags.zf;
    }
    void push_left_cmp_args(std::uint32_t ctx, std::uint32_t piv, std::uint32_t cur) {
        this->push(0x140997u, ctx);
        this->push(0x140998u, piv);
        this->push(0x140999u, cur);
    }
    bool call_left_cmp(std::uint32_t cmp) {
        this->call_routed(route, 0x14099au, 0x1409a1u, cmp);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool retreat_right_cursor(std::uint32_t &right, std::uint32_t lo) {
        this->gp[edi] = this->flags.minus(this->gp[edi], 4u, 4);
        right = this->gp[edi];
        this->flags.minus(this->gp[edi], lo, 4);
        return !this->flags.cf && !this->flags.zf;
    }
    void push_right_cmp_args(std::uint32_t ctx, std::uint32_t cur, std::uint32_t piv) {
        this->push(0x1409b7u, ctx);
        this->push(0x1409b8u, cur);
        this->push(0x1409b9u, piv);
    }
    bool call_right_cmp(std::uint32_t cmp) {
        this->call_routed(route, 0x1409bau, 0x1409c1u, cmp);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool cursors_crossed(std::uint32_t right, std::uint32_t left) {
        this->flags.minus(right, left, 4);
        return this->flags.cf;
    }
    bool left_partition_not_smaller(std::uint32_t lo, std::uint32_t right, std::uint32_t left, std::uint32_t hi) {
        this->gp[eax] = right;
        this->gp[eax] = this->flags.minus(this->gp[eax], lo, 4);
        this->gp[ecx] = hi;
        this->gp[eax] = this->flags.minus(this->gp[eax], 4u, 4);
        this->gp[ecx] = this->flags.minus(this->gp[ecx], left, 4);
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0xfffffffcu, 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0xfffffffcu, 4);
        this->flags.minus(this->gp[eax], this->gp[ecx], 4);
        return this->flags.sf == this->flags.of;
    }
    bool has_left_subrange(std::uint32_t lo, std::uint32_t right) {
        this->gp[edx] = lo + 4u;
        this->flags.minus(this->gp[edx], right, 4);
        return this->flags.cf;
    }
    std::uint32_t sub4_edi() {
        this->gp[edi] = this->flags.plus(this->gp[edi], 0xfffffffcu, 4);
        return this->gp[edi];
    }
    std::uint32_t inc_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.increment(v, 4, false);
        return this->gp[eax];
    }
    bool has_right_subrange_recurse(std::uint32_t left, std::uint32_t hi, std::uint32_t &lo_out) {
        this->flags.minus(left, hi, 4);
        if (!this->flags.cf) return false;
        this->gp[esi] = left;
        lo_out = left;
        return true;
    }
    bool has_right_subrange_push(std::uint32_t left, std::uint32_t hi) {
        this->flags.minus(left, hi, 4);
        return this->flags.cf;
    }
    bool has_left_subrange_recurse(std::uint32_t lo, std::uint32_t right, std::uint32_t &hi_out) {
        this->gp[eax] = lo + 4u;
        this->flags.minus(this->gp[eax], right, 4);
        if (!this->flags.cf) return false;
        this->gp[ebp] = right - 4u;
        hi_out = this->gp[ebp];
        return true;
    }
    std::uint32_t dec_depth(std::uint32_t d) {
        this->gp[eax] = this->flags.increment(d, 4, true);
        return this->gp[eax];
    }
    bool depth_underflowed() const { return this->flags.sf; }
    void finish_full(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x140a48u);
        this->gp[ebx] = this->pop(0x140a49u);
        this->gp[ebp] = this->pop(0x140a4au);
        finish_early(frame, pop_bytes);
    }
    void finish_early(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[esi] = this->pop(0x140a4bu);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x140a52u, pop_bytes);
        this->publish(0x140a52u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case short_ctx_read:
        case pop_depth_read:
        case left_ctx_read:
        case right_ctx_read:
        case swap_lo_read:
        case final_pivot_read:
        case push_left_depth_read:
        case push_right_depth_read: this->gp[eax] = v; break;
        case short_cmp_read:
        case pivot_mid_read:
        case left_pivot_read:
        case right_cur_read:
        case swap_hi_read: this->gp[ecx] = v; break;
        case pivot_lo_read:
        case left_cur_read:
        case right_pivot_read:
        case final_hi_read: this->gp[edx] = v; break;
        case pop_lo_read: this->gp[esi] = v; break;
        case pop_hi_read: this->gp[ebp] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::level_handles_quicksort4::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class ShortSortChild>
bool bridge(State &s, Reference reference, Route route, ShortSortChild short_sort_child) {
    return run_owner(s, 0x140910u, 0x140a52u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, ShortSortChild>(v, c, t, route, short_sort_child);
        });
}
} // namespace halo2::native_level_handles_quicksort4_detail
