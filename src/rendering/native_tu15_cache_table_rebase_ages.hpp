#pragma once
// Boundary adapter for cache table age rebase on clock wrap, 13FD10
// (native_tu15_cache_table_rebase_ages_systems.hpp).
// ABI: EAX = cache_ctx -> resets clock to 0x101 and rebases entry ages, RET 0.
// HALO2_REFERENCE_CACHE_TABLE_REBASE_AGES=1 restores the translated body.
// HALO2_VERIFY_CACHE_TABLE_REBASE_AGES=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/native_tu15_cache_table_rebase_ages_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <utility>

namespace halo2::native_cache_table_rebase_ages_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_cache_table_rebase_ages;
using Access = logic::cache_table_rebase_ages::Access;
using Outcome = logic::cache_table_rebase_ages::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CACHE_TABLE_REBASE_AGES"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CACHE_TABLE_REBASE_AGES"); return v; }
enum Branch : unsigned {
    empty_table,
    rebased_zero_only,
    rebased_recent,
    branch_count,
};
static_assert(unsigned(Outcome::rebased_recent) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Cache table rebase ages"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x13fd13u, 0x13fd16u, 0x13fd23u, 0x13fd2au, 0x13fd41u,
    0x13fd54u, 0x13fd57u, 0x13fd61u, 0x13fd73u, 0x13fd83u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::entry_age_rebase_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }

    std::uint32_t prologue() {
        this->push(0x13fd10u, this->gp[ebp]);
        this->push(0x13fd11u, this->gp[esi]);
        this->push(0x13fd12u, this->gp[edi]);
        return this->gp[eax];
    }
    void init_index_invalid() { this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4); }
    bool inc_index_nonneg() {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        return !this->flags.sf;
    }
    bool index_lt_limit(std::uint32_t lim) {
        this->flags.minus(this->gp[eax], lim, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t prep_bitset_probe(std::uint32_t bits) {
        this->gp[ecx] = this->flags.logic(this->gp[eax] & 0x1fu, 4);
        this->gp[ebp] = this->flags.shift(1u, std::uint8_t(this->gp[ecx] & 0xffu), 4);
        this->gp[ecx] = this->flags.right(this->gp[eax], 5u, 4, true);
        return bits + this->gp[ecx] * 4u;
    }
    bool is_bit_set(std::uint32_t word) {
        this->flags.logic(word & this->gp[ebp], 4);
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
    std::pair<std::uint32_t, bool> compute_entry_ptr(std::uint32_t esize, std::uint32_t dptr) {
        this->gp[ecx] = this->flags.product(esize, this->gp[eax]);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], dptr, 4);
        return {this->gp[ecx], !this->flags.zf};
    }
    std::pair<bool, std::uint32_t> rebase_age(std::uint32_t age, std::uint32_t wrap_max, std::uint32_t win) {
        this->gp[edx] = this->flags.minus(wrap_max, age, 4);
        this->flags.minus(this->gp[edx], win, 4);
        if (!this->flags.cf && !this->flags.zf) return {true, 0u};
        this->gp[esi] = this->flags.minus(win, this->gp[edx], 4);
        return {false, this->gp[esi]};
    }
    void finish() {
        this->gp[edi] = this->pop(0x13fd4bu);
        this->gp[esi] = this->pop(0x13fd4cu);
        this->gp[ebp] = this->pop(0x13fd4du);
        this->ret(0x13fd4eu, 0u);
        this->publish(0x13fd4eu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case datum_table_read: this->gp[edi] = v; break;
        case first_unused_read: this->gp[esi] = v; break;
        case bitset_ptr_read:
        case data_ptr_read: this->gp[edx] = v; break;
        case element_size_read: this->gp[ecx] = v; break;
        case entry_age_read: this->gp[ebp] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::cache_table_rebase_ages::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x13fd10u, 0x13fd4eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_cache_table_rebase_ages_detail
