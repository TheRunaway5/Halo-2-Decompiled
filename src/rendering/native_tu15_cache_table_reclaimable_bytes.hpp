#pragma once
// Boundary adapter for cache table reclaimable bytes sum, 140430
// (native_tu15_cache_table_reclaimable_bytes_systems.hpp).
// ABI: [ESP+4] = cache_ctx, [ESP+8] = age_window -> EAX = total bytes, RET 8.
// HALO2_REFERENCE_CACHE_TABLE_RECLAIMABLE_BYTES=1 restores the translated body.
// HALO2_VERIFY_CACHE_TABLE_RECLAIMABLE_BYTES=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/native_tu15_cache_table_reclaimable_bytes_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_cache_table_reclaimable_bytes_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cache_table_reclaimable_bytes;
using Access = logic::cache_table_reclaimable_bytes::Access;
using Outcome = logic::cache_table_reclaimable_bytes::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CACHE_TABLE_RECLAIMABLE_BYTES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CACHE_TABLE_RECLAIMABLE_BYTES"); return v; }
enum Branch : unsigned {
    empty_table,
    summed_without_filter,
    filtered_by_callback,
    branch_count,
};
static_assert(unsigned(Outcome::filtered_by_callback) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cache table reclaimable bytes"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x140432u, 0x140438u, 0x14043bu, 0x14044du, 0x140454u,
    0x140471u, 0x14048bu, 0x14048eu, 0x140494u, 0x140498u,
    0x1404a5u, 0x1404a9u, 0x1404aeu, 0x1404bcu, 0x1404c0u,
    0x1404c5u, 0x14047bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::acc_final_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }

    void push_ebx_ebp() {
        this->push(0x140430u, this->gp[ebx]);
        this->push(0x140431u, this->gp[ebp]);
    }
    void push_esi_edi() {
        this->push(0x140436u, this->gp[esi]);
        this->push(0x140437u, this->gp[edi]);
    }
    void init_prev_invalid() { this->gp[ebx] = this->flags.logic(this->gp[ebx] | 0xffffffffu, 4); }
    bool step_index_nonneg() {
        this->gp[eax] = this->gp[ebx] + 1u;
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    bool index_lt_limit(std::uint32_t lim) {
        this->flags.minus(this->gp[eax], lim, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t prep_bitset_probe(std::uint32_t bits) {
        this->gp[ecx] = this->flags.logic(this->gp[eax] & 0x1fu, 4);
        this->gp[ebx] = this->flags.shift(1u, std::uint8_t(this->gp[ecx] & 0xffu), 4);
        this->gp[ecx] = this->flags.right(this->gp[eax], 5u, 4, true);
        return bits + this->gp[ecx] * 4u;
    }
    bool is_bit_set(std::uint32_t word) {
        this->flags.logic(word & this->gp[ebx], 4);
        return !this->flags.zf;
    }
    bool advance_bitset_scan(std::uint32_t lim) {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        this->flags.minus(this->gp[eax], lim, 4);
        return this->flags.sf != this->flags.of;
    }
    bool is_index_invalid(std::uint32_t inv) {
        this->flags.minus(this->gp[eax], inv, 4);
        return this->flags.zf;
    }
    std::uint32_t mul_entry_offset(std::uint32_t esize) {
        this->gp[esi] = this->flags.product(esize, this->gp[eax]);
        return this->gp[esi];
    }
    std::uint32_t build_handle_and_entry(std::uint32_t off, std::uint32_t dptr, std::uint16_t salt) {
        this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(salt)));
        this->gp[esi] = this->flags.plus(off, dptr, 4);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 0x10u, 4);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] | this->gp[eax], 4);
        this->gp[ebx] = this->gp[eax];
        return this->gp[esi];
    }
    std::uint32_t add_window(std::uint32_t age, std::uint32_t win) {
        this->gp[edx] = this->flags.plus(age, win, 4);
        return this->gp[edx];
    }
    bool is_recent_age(std::uint32_t sum_age, std::uint32_t clk) {
        this->flags.minus(sum_age, clk, 4);
        return this->flags.cf;
    }
    bool is_fn_nonzero(std::uint32_t fn) {
        this->gp[eax] = fn;
        this->flags.logic(fn & fn, 4);
        return !this->flags.zf;
    }
    bool call_filter_callback(std::uint32_t fn) {
        this->push(0x1404b5u, this->gp[ecx]);
        this->call_routed(route, 0x1404b6u, 0x1404b8u, fn);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    std::uint32_t add_acc(std::uint32_t cur, std::uint32_t bsz) {
        this->gp[ecx] = this->flags.plus(cur, bsz, 4);
        return this->gp[ecx];
    }
    void finish(std::uint32_t total, std::uint32_t pop_bytes) {
        this->gp[eax] = total;
        this->gp[edi] = this->pop(0x14047fu);
        this->gp[esi] = this->pop(0x140480u);
        this->gp[ebp] = this->pop(0x140481u);
        this->gp[ebx] = this->pop(0x140482u);
        this->ret(0x140483u, pop_bytes);
        this->publish(0x140483u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_ctx_read: this->gp[ebp] = v; break;
        case datum_table_read: this->gp[edi] = v; break;
        case first_unused_read:
        case element_size_read: this->gp[esi] = v; break;
        case bitset_ptr_read:
        case entry_age_read: this->gp[edx] = v; break;
        case data_ptr_read: this->gp[ebx] = v; break;
        case acc_reload_read: this->gp[ecx] = v; break;
        case entry_size_read: this->gp[eax] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cache_table_reclaimable_bytes::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x140430u, 0x140483u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_cache_table_reclaimable_bytes_detail
