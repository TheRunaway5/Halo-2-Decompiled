#pragma once
// Boundary adapter for campaign level-handle datum table populator, 1A6020
// (native_tu15_level_handles_populate_campaign_systems.hpp).
// ABI: stdcall (datum_table*) -> void, RET 4.
// Direct children: 32B560, 16E600, 16E6A0, 140910. Routed child: 140850.
// HALO2_REFERENCE_LEVEL_HANDLES_POPULATE_CAMPAIGN=1 restores the translated body.
// HALO2_VERIFY_LEVEL_HANDLES_POPULATE_CAMPAIGN=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_level_handles_populate_campaign_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_level_handles_populate_campaign_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_level_handles_populate_campaign;
using Access = logic::level_handles_populate_campaign::Access;
using Outcome = logic::level_handles_populate_campaign::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_LEVEL_HANDLES_POPULATE_CAMPAIGN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_LEVEL_HANDLES_POPULATE_CAMPAIGN"); return v; }
enum Branch : unsigned {
    no_block,
    empty_block,
    populated_no_coop_marked,
    populated_coop_marked,
    branch_count,
};
static_assert(unsigned(Outcome::populated_coop_marked) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Level handles populate campaign"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1a6020u, 0x1a6025u, 0x1a6032u, 0x1a6042u, 0x1a6050u,
    0x1a6056u, 0x1a605fu, 0x1a6065u, 0x1a606bu, 0x1a6070u,
    0x1a6078u, 0x1a6088u, 0x1a608du, 0x1a6092u, 0x1a6099u,
    0x1a60a0u, 0x1a60acu, 0x1a60b0u, 0x1a60b5u, 0x1a60b9u,
    0x1a60c0u, 0x1a60c4u, 0x1a6103u, 0x1a6106u, 0x1a6112u,
    0x1a6127u, 0x1a613eu, 0x1a6143u, 0x1a6157u, 0x1a615cu,
    0x1a6176u, 0x1a6179u, 0x1a6185u, 0x1a6195u, 0x1a61a3u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::datum_coop_flag_write) + 1u);

template<class State, class QsortChild, class ResetChild, class AllocChild, class Quicksort4Child, class Route>
struct Adapter : Port<State> {
    QsortChild &qsort_child;
    ResetChild &reset_child;
    AllocChild &alloc_child;
    Quicksort4Child &quicksort4_child;
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t,
            QsortChild &qc, ResetChild &rc, AllocChild &ac, Quicksort4Child &q4c, Route &rt)
        : Port<State>(s, c, t, {}), qsort_child(qc), reset_child(rc), alloc_child(ac),
          quicksort4_child(q4c), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void sub_frame_and_push_ebx(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x1a6031u, this->gp[ebx]);
    }
    bool push_callee_saved_and_test_present(std::uint32_t present) {
        this->push(0x1a6039u, this->gp[ebp]);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->flags.minus(present, this->gp[edx], 4);
        this->push(0x1a603eu, this->gp[esi]);
        this->push(0x1a603fu, this->gp[edi]);
        return !this->flags.zf;
    }
    void zero_edi() { this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4); }
    bool zero_all_count_and_test_block(std::uint32_t block) {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
        this->flags.minus(block, this->gp[edx], 4);
        return !this->flags.zf;
    }
    bool zero_i_and_is_positive(std::uint32_t count) {
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        this->flags.minus(count, this->gp[edx], 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    bool is_nonzero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    void zero_ecx() { this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4); }
    bool zero_eax_and_is_nonzero(std::uint32_t v) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool is_gt_zero_eax(std::uint32_t cnt) {
        this->flags.minus(cnt, this->gp[eax], 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t add_entry_offset(std::uint32_t data, std::uint32_t off) {
        this->gp[eax] = this->flags.plus(data, off, 4);
        return this->gp[eax];
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    std::uint32_t inc_all_count() {
        this->gp[ebp] = this->flags.increment(this->gp[ebp], 4, false);
        return this->gp[ebp];
    }
    bool has_coop_bit(std::uint8_t f) {
        this->flags.logic(std::uint32_t(f) & 1u, 1);
        return !this->flags.zf;
    }
    std::uint32_t copy_coop_idx_and_inc(std::uint32_t idx) {
        this->gp[ecx] = idx;
        this->gp[ebx] = this->flags.increment(idx, 4, false);
        return this->gp[ebx];
    }
    bool advance_scan(std::uint32_t total, std::uint32_t &off, std::uint32_t stride) {
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        this->gp[edx] = this->flags.plus(this->gp[edx], stride, 4);
        off = this->gp[edx];
        this->flags.minus(this->gp[esi], total, 4);
        return this->flags.sf != this->flags.of;
    }
    void call_qsort(std::uint32_t cnt, std::uint32_t cmp_fn, std::uint32_t target) {
        this->push(0x1a60d2u, cmp_fn);
        this->push(0x1a60d7u, 4u);
        this->gp[edx] = this->gp[esp] + 0xe8u;
        this->push(0x1a60e0u, cnt);
        this->push(0x1a60e1u, this->gp[edx]);
        this->call(0x1a60e2u, 0x1a60e7u, target, qsort_child);
        this->gp[esp] = this->flags.plus(this->gp[esp], 0x10u, 4);
    }
    void call_reset_table(std::uint32_t table, std::uint32_t target) {
        this->gp[esi] = table;
        this->call(0x1a60ecu, 0x1a60f1u, target, reset_child);
    }
    bool zero_edi_and_is_positive(std::uint32_t cnt) {
        this->gp[edi] = this->flags.logic(this->gp[edi] ^ this->gp[edi], 4);
        this->flags.logic(cnt & cnt, 4);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    std::uint32_t call_alloc_datum(std::uint32_t table, std::uint32_t target) {
        this->gp[edx] = table;
        this->call(0x1a60f9u, 0x1a60feu, target, alloc_child);
        return this->gp[eax];
    }
    std::uint32_t mask_low16(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        return this->gp[eax];
    }
    bool advance_insert(std::uint32_t cnt) {
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, false);
        this->flags.minus(this->gp[edi], cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    void push_quicksort4_args(std::uint32_t cmp_fn) {
        this->push(0x1a611bu, 0u);
        this->push(0x1a611du, cmp_fn);
        this->gp[eax] = this->gp[esp] + 0x18u;
        this->push(0x1a6126u, this->gp[eax]);
    }
    void call_quicksort4(std::uint32_t, std::uint32_t target) {
        this->gp[ecx] = this->gp[esp] + 0x24u;
        this->call(0x1a612fu, 0x1a6134u, target, quicksort4_child);
    }
    std::uint32_t init_bitmap_cursor() {
        this->gp[ebp] = this->flags.logic(this->gp[ebp] | 0xffffffffu, 4);
        return this->gp[ebp];
    }
    std::uint32_t next_bitmap_index(std::uint32_t cur) {
        this->gp[eax] = cur + 1u;
        return this->gp[eax];
    }
    bool is_negative32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.sf != this->flags.of;
    }
    bool is_signed_lt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t compute_bit_mask(std::uint32_t idx) {
        this->gp[ecx] = this->flags.logic(idx & 0x1fu, 4);
        this->gp[esi] = this->flags.shift(1u, std::uint8_t(this->gp[ecx]), 4);
        return this->gp[esi];
    }
    std::uint32_t compute_word_index(std::uint32_t idx) {
        this->gp[ecx] = this->flags.right(idx, 5u, 4, true);
        return this->gp[ecx];
    }
    bool test_bit_set(std::uint32_t word, std::uint32_t mask) {
        this->flags.logic(word & mask, 4);
        return !this->flags.zf;
    }
    bool inc_bitmap_index_lt(std::uint32_t &idx, std::uint32_t max_used) {
        this->gp[eax] = this->flags.increment(idx, 4, false);
        idx = this->gp[eax];
        this->flags.minus(idx, max_used, 4);
        return this->flags.sf != this->flags.of;
    }
    bool compute_datum_ptr_and_advance_cursor(
        std::uint32_t datum_size, std::uint32_t idx, std::uint32_t tdata,
        std::uint32_t &cur, std::uint32_t &datum_ptr) {
        this->gp[edi] = this->flags.product(datum_size, idx);
        this->gp[edi] = this->flags.plus(this->gp[edi], tdata, 4);
        this->gp[ebp] = idx;
        cur = idx;
        datum_ptr = this->gp[edi];
        return !this->flags.zf;
    }
    void push_bsearch_args(std::uint32_t cmp_fn, std::uint32_t d_handle) {
        this->push(0x1a6188u, 0u);
        this->push(0x1a618au, cmp_fn);
        this->gp[edx] = this->gp[esp] + 0x20u;
        this->push(0x1a6193u, this->gp[edx]);
        this->push(0x1a6194u, d_handle);
    }
    std::uint32_t call_bsearch(std::uint32_t, std::uint32_t target) {
        this->call_routed(route, 0x1a6199u, 0x1a619eu, target);
        return this->gp[eax];
    }
    void finish(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x1a6164u);
        this->gp[esi] = this->pop(0x1a6165u);
        this->gp[ebp] = this->pop(0x1a6166u);
        this->gp[ebx] = this->pop(0x1a6167u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x1a616eu, pop_bytes);
        this->publish(0x1a616eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case scenario_meta_init_read:
        case scenario_meta_loop_read:
        case block2_data_read:
        case entry_handle_reread:
        case block_count_loop_read:
        case coop_count_sort_read:
        case datum_handle_lookup_read:
        case coop_count_search_read: this->gp[eax] = v; break;
        case campaign_present_init_read:
        case block_count_init_read:
        case campaign_present_cache_read:
        case present_cache_read:
        case campaign_block_loop_read:
        case entry_handle_read:
        case table_data_insert_read:
        case table_max_used_scan_read:
        case table_data_mark_read: this->gp[ecx] = v; break;
        case entry_coop_flag_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case arg_table_init_read:
        case coop_count_read:
        case arg_table_reload_read: this->gp[ebx] = v; break;
        case campaign_block_init_read:
        case table_datum_size_read: this->gp[edi] = v; break;
        case sorted_handle_read:
        case table_bitmap_ptr_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::level_handles_populate_campaign::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class QsortChild, class ResetChild, class AllocChild, class Quicksort4Child, class Route>
bool bridge(State &s, Reference reference, QsortChild qsort_child, ResetChild reset_child,
            AllocChild alloc_child, Quicksort4Child quicksort4_child, Route route) {
    return run_owner(s, 0x1a6020u, 0x1a616eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, QsortChild, ResetChild, AllocChild, Quicksort4Child, Route>(
                v, c, t, qsort_child, reset_child, alloc_child, quicksort4_child, route);
        });
}
} // namespace halo2::native_level_handles_populate_campaign_detail
