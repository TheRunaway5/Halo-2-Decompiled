#pragma once
// Boundary adapter for MSVC CRT iterative quicksort, 32B560
// (native_tu15_crt_qsort_systems.hpp).
// ABI: cdecl (base, num, width, cmp) -> void, RET 0.
// Routed calls: 32B4F0 (short_sort) and indirect comparator cmp(a, b).
// HALO2_REFERENCE_CRT_QSORT=1 restores the translated body.
// HALO2_VERIFY_CRT_QSORT=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/native_tu15_crt_qsort_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"

namespace halo2::native_crt_qsort_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_crt_qsort;
using Access = logic::crt_qsort::Access;
using Outcome = logic::crt_qsort::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CRT_QSORT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CRT_QSORT"); return v; }
enum Branch : unsigned {
    trivial_count,
    zero_width,
    short_sorted_only,
    partitioned_sorted,
    branch_count,
};
static_assert(unsigned(Outcome::partitioned_sorted) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"CRT qsort"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x32b560u, 0x32b574u, 0x32b584u, 0x32b594u, 0x32b59cu, 0x32b5a0u,
    0x32b5b3u, 0x32b5c7u, 0x32b5ccu, 0x32b5d6u, 0x32b5dau, 0x32b5e1u, 0x32b5e5u,
    0x32b614u, 0x32b616u, 0x32b619u, 0x32b61cu, 0x32b622u, 0x32b626u,
    0x32b646u, 0x32b648u, 0x32b64bu, 0x32b64eu, 0x32b654u, 0x32b658u,
    0x32b678u, 0x32b67au, 0x32b67du, 0x32b680u, 0x32b686u, 0x32b68au,
    0x32b6b0u, 0x32b6eeu, 0x32b6f9u, 0x32b700u, 0x32b703u, 0x32b705u, 0x32b708u,
    0x32b70au, 0x32b710u, 0x32b716u, 0x32b750u, 0x32b76au, 0x32b76eu,
    0x32b782u, 0x32b786u, 0x32b78au, 0x32b792u, 0x32b79eu, 0x32b7a2u,
    0x32b7afu, 0x32b7b3u, 0x32b7b7u, 0x32b7bfu, 0x32b7cbu, 0x32b7cfu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cont_left_hi_write) + 1u);

struct CmpCallSite {
    std::uint32_t push_b_pc;
    std::uint32_t push_a_pc;
    std::uint32_t call_pc;
    std::uint32_t ret_pc;
};

inline constexpr CmpCallSite cmp_sites[8]{
    {0x32b5f8u, 0x32b5f9u, 0x32b5fau, 0x32b601u},
    {0x32b62au, 0x32b62bu, 0x32b62cu, 0x32b633u},
    {0x32b65cu, 0x32b65du, 0x32b65eu, 0x32b665u},
    {0x32b69au, 0x32b69bu, 0x32b69cu, 0x32b6a3u},
    {0x32b6bau, 0x32b6bbu, 0x32b6bcu, 0x32b6c3u},
    {0x32b6d6u, 0x32b6d7u, 0x32b6d8u, 0x32b6dfu},
    {0x32b738u, 0x32b739u, 0x32b73au, 0x32b741u},
    {0x32b75au, 0x32b75bu, 0x32b75cu, 0x32b763u},
};

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;

    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &rt)
        : Port<State>(s, c, t, {}), route(rt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }

    void sub_frame(std::uint32_t frame) { this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4); }
    bool is_below_two(std::uint32_t num) {
        this->flags.minus(num, 2u, 4);
        return this->flags.cf;
    }
    void push_ebp() { this->push(0x32b573u, this->gp[ebp]); }
    bool is_zero32(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return this->flags.zf;
    }
    void push_ebx() { this->push(0x32b583u, this->gp[ebx]); }
    void push_esi() { this->push(0x32b58bu, this->gp[esi]); }
    std::uint32_t compute_initial_hi(std::uint32_t num, std::uint32_t width, std::uint32_t base) {
        this->gp[esi] = num + 0xffffffffu;
        this->gp[esi] = this->flags.product(this->gp[esi], width);
        this->gp[esi] = this->flags.plus(this->gp[esi], base, 4);
        return this->gp[esi];
    }
    void push_edi() { this->push(0x32b5a4u, this->gp[edi]); }

    std::uint32_t compute_partition_size(std::uint32_t hi, std::uint32_t lo, std::uint32_t width) {
        this->gp[eax] = this->flags.minus(hi, lo, 4);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        const std::uint32_t diff = this->gp[eax];
        this->gp[eax] = diff / width;
        this->gp[edx] = diff % width;
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, false);
        return this->gp[eax];
    }
    bool is_le_cutoff(std::uint32_t size, std::uint32_t cutoff) {
        this->flags.minus(size, cutoff, 4);
        return this->flags.cf || this->flags.zf;
    }
    void call_short_sort(std::uint32_t cmp_fn, std::uint32_t width, std::uint32_t lo, std::uint32_t hi, std::uint32_t target) {
        this->push(0x32b5bau, cmp_fn);
        this->push(0x32b5bbu, width);
        this->push(0x32b5bcu, lo);
        this->gp[eax] = hi;
        this->call_routed(route, 0x32b5bfu, 0x32b5c4u, target);
        this->gp[esp] = this->flags.plus(this->gp[esp], 0xcu, 4);
    }
    std::uint32_t dec_stkptr(std::uint32_t sp) {
        this->gp[eax] = this->flags.increment(sp, 4, true);
        return this->gp[eax];
    }
    bool is_sf_set() const { return this->flags.sf; }
    bool is_zf_set() const { return this->flags.zf; }
    void set_lo_hi(std::uint32_t lo, std::uint32_t hi) {
        this->gp[ebx] = lo;
        this->gp[esi] = hi;
    }
    std::uint32_t compute_mid(std::uint32_t size, std::uint32_t width, std::uint32_t lo) {
        this->gp[eax] = this->flags.right(size, 1u, 4, false);
        this->gp[eax] = this->flags.product(this->gp[eax], width);
        this->gp[eax] = this->flags.plus(this->gp[eax], lo, 4);
        this->gp[edi] = this->gp[eax];
        return this->gp[edi];
    }
    std::uint32_t call_cmp(unsigned idx, std::uint32_t a, std::uint32_t b) {
        const auto &cs = cmp_sites[idx];
        this->push(cs.push_b_pc, b);
        this->push(cs.push_a_pc, a);
        const std::uint32_t target = this->read(cs.call_pc, this->gp[esp] + 0x128u, 4);
        this->call_routed(route, cs.call_pc, cs.ret_pc, target);
        this->gp[esp] = this->flags.plus(this->gp[esp], 8u, 4);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->gp[eax];
    }
    bool call_cmp_gt(unsigned idx, std::uint32_t a, std::uint32_t b) {
        call_cmp(idx, a, b);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool call_cmp_eq(unsigned idx, std::uint32_t a, std::uint32_t b) {
        call_cmp(idx, a, b);
        return this->flags.zf;
    }
    bool set_eax_and_ne(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        this->gp[eax] = b;
        return !this->flags.zf;
    }
    std::uint32_t init_median_swap(std::uint32_t a, std::uint32_t b, std::uint32_t width) {
        this->gp[ecx] = this->flags.minus(a, b, 4);
        this->gp[esi] = width;
        return this->gp[ecx];
    }
    bool step_median_swap(std::uint32_t &cur_b) {
        this->gp[eax] = this->flags.increment(cur_b, 4, false);
        cur_b = this->gp[eax];
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, true);
        return !this->flags.zf;
    }
    bool is_unsigned_gt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return !this->flags.cf && !this->flags.zf;
    }
    bool is_unsigned_lt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.cf;
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    std::uint32_t add_loguy(std::uint32_t loguy, std::uint32_t width) {
        this->gp[ebx] = this->flags.plus(loguy, width, 4);
        return this->gp[ebx];
    }
    std::uint32_t sub_higuy(std::uint32_t higuy, std::uint32_t width) {
        this->gp[esi] = this->flags.minus(higuy, width, 4);
        return this->gp[esi];
    }
    std::uint32_t add_higuy(std::uint32_t higuy, std::uint32_t width) {
        this->gp[esi] = this->flags.plus(higuy, width, 4);
        return this->gp[esi];
    }
    bool set_eax_and_zf_clear(std::uint32_t higuy) {
        this->gp[eax] = higuy;
        return !this->flags.zf;
    }
    std::uint32_t init_part_swap(std::uint32_t loguy, std::uint32_t higuy) {
        this->gp[ebp] = this->flags.minus(loguy, higuy, 4);
        return this->gp[ebp];
    }
    std::uint32_t step_part_swap(std::uint32_t &cur_hi, std::uint32_t rem) {
        this->gp[eax] = this->flags.increment(cur_hi, 4, false);
        cur_hi = this->gp[eax];
        this->gp[ecx] = this->flags.increment(rem, 4, true);
        return this->gp[ecx];
    }
    std::uint32_t set_mid(std::uint32_t loguy) {
        this->gp[edi] = loguy;
        return this->gp[edi];
    }
    bool left_subpart_ge_right(std::uint32_t hi, std::uint32_t loguy, std::uint32_t higuy, std::uint32_t lo) {
        this->gp[ecx] = this->flags.minus(hi, loguy, 4);
        this->gp[edi] = this->flags.minus(higuy, lo, 4);
        this->flags.minus(this->gp[edi], this->gp[ecx], 4);
        return this->flags.sf == this->flags.of;
    }
    std::uint32_t inc_ecx(std::uint32_t v) {
        this->gp[ecx] = this->flags.increment(v, 4, false);
        return this->gp[ecx];
    }
    void finish_trivial(std::uint32_t frame) {
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x32b7e2u, 0u);
        this->publish(0x32b7e2u);
    }
    void finish_zero_width(std::uint32_t frame) {
        this->gp[ebp] = this->pop(0x32b7dbu);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x32b7e2u, 0u);
        this->publish(0x32b7e2u);
    }
    void finish_full(std::uint32_t frame) {
        this->gp[edi] = this->pop(0x32b7d8u);
        this->gp[esi] = this->pop(0x32b7d9u);
        this->gp[ebx] = this->pop(0x32b7dau);
        this->gp[ebp] = this->pop(0x32b7dbu);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x32b7e2u, 0u);
        this->publish(0x32b7e2u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_num_read:
        case cmp_short_sort_read:
        case stkptr_pop_read:
        case histk_pop_read:
        case loguy_hi_read:
        case eq_lo_read:
        case post_eq_lo_read: this->gp[eax] = v; break;
        case arg_width_read:
        case swap4_width_restore: this->gp[ebp] = v; break;
        case arg_base_read:
        case swap1_lo_reload:
        case swap2_lo_reload:
        case swap3_lo_reload:
        case cont_left_lo_read: this->gp[ebx] = v; break;
        case lostk_pop_read:
        case post_eq_hi_read: this->gp[edx] = v; break;
        case swap1_hi_reload:
        case swap2_hi_reload:
        case part_hi_reload:
        case cont_right_hi_read: this->gp[esi] = v; break;
        case swap4_width_read:
        case swap4_rem_read:
        case push_left_stkptr_read:
        case push_right_stkptr_read: this->gp[ecx] = v; break;
        case swap1_b_read:
        case swap2_b_read:
        case swap3_b_read: this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (v & 0xffu); break;
        case swap1_a_read:
        case swap2_a_read:
        case swap3_a_read:
        case swap4_b_read: this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        case swap4_a_read: this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::crt_qsort::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x32b560u, 0x32b7e2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route>(v, c, t, route);
        });
}
} // namespace halo2::native_crt_qsort_detail
