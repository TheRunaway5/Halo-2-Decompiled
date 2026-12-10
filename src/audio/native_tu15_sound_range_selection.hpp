#pragma once
// Boundary adapter for sound pitch-range selector, 21F960
// (native_tu15_sound_range_selection_systems.hpp).
// ABI: AX = hint_range_index, ECX = sound_tag_ptr, XMM1 = pitch; returns AX.
// HALO2_REFERENCE_SOUND_RANGE_SELECTION=1 restores the translated body.
// HALO2_VERIFY_SOUND_RANGE_SELECTION=1 records the native run and replays the
// unmodified translated body against it.
#include "audio/native_tu15_sound_range_selection_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_sound_range_selection_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_range_selection;
using Access = logic::sound_range_selection::Access;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_RANGE_SELECTION"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_RANGE_SELECTION"); return v; }
enum Branch : unsigned {
    hint_none,
    hint_out_of_range,
    hint_below_min,
    hint_above_max,
    hint_in_bounds,
    hint_pitch_mismatch,
    hint_zero_perms,
    hint_accepted,
    empty_ranges,
    scan_skip_zero_perms,
    scan_below_min,
    scan_above_max,
    scan_in_bounds,
    scan_exact_match,
    dist_above_bend_max,
    dist_at_or_below_bend_max,
    dist_improved,
    dist_not_improved,
    scan_continue,
    branch_count
};
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound range selection"}; return v; }

inline void set_low_word(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff0000u) | (v & 0xffffu);
}
inline void set_high_byte(std::uint32_t &reg, std::uint32_t v) {
    reg = (reg & 0xffff00ffu) | ((v & 0xffu) << 8);
}

inline constexpr std::uint32_t sites[]{
    0x21f963u, 0x21f968u, 0x21f975u, 0x21f986u, 0x21f98au,
    0x21f98fu, 0x21f998u, 0x21f9a3u, 0x21f9afu, 0x21f9c8u,
    0x21f9d8u, 0x21f9eau, 0x21f9eeu, 0x21f9f8u, 0x21fa03u,
    0x21fa07u, 0x21fa10u, 0x21fa1du, 0x21fa36u, 0x21fa4cu,
    0x21fa5du, 0x21fa6cu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::best_index_load) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) { return sites[unsigned(a)]; }

    void mark_hint_none() { this->reached(Branch::hint_none); }
    void mark_hint_out_of_range() { this->reached(Branch::hint_out_of_range); }
    void mark_hint_below_min() { this->reached(Branch::hint_below_min); }
    void mark_hint_above_max() { this->reached(Branch::hint_above_max); }
    void mark_hint_in_bounds() { this->reached(Branch::hint_in_bounds); }
    void mark_hint_pitch_mismatch() { this->reached(Branch::hint_pitch_mismatch); }
    void mark_hint_zero_perms() { this->reached(Branch::hint_zero_perms); }
    void mark_hint_accepted() { this->reached(Branch::hint_accepted); }
    void mark_empty_ranges() { this->reached(Branch::empty_ranges); }
    void mark_scan_skip_zero_perms() { this->reached(Branch::scan_skip_zero_perms); }
    void mark_scan_below_min() { this->reached(Branch::scan_below_min); }
    void mark_scan_above_max() { this->reached(Branch::scan_above_max); }
    void mark_scan_in_bounds() { this->reached(Branch::scan_in_bounds); }
    void mark_scan_exact_match() { this->reached(Branch::scan_exact_match); }
    void mark_dist_above_bend_max() { this->reached(Branch::dist_above_bend_max); }
    void mark_dist_at_or_below_bend_max() { this->reached(Branch::dist_at_or_below_bend_max); }
    void mark_dist_improved() { this->reached(Branch::dist_improved); }
    void mark_dist_not_improved() { this->reached(Branch::dist_not_improved); }
    void mark_scan_continue() { this->reached(Branch::scan_continue); }

    std::uint32_t best_index_slot() const { return this->gp[esp] + 0x10u; }

    void push_ecx_ebx_ebp() {
        this->push(0x21f960u, this->gp[ecx]);
        this->push(0x21f961u, this->gp[ebx]);
        this->push(0x21f962u, this->gp[ebp]);
    }
    void push_esi() { this->push(0x21f967u, this->gp[esi]); }

    std::uint32_t push_edi_capture_hint() {
        this->push(0x21f96eu, this->gp[edi]);
        this->gp[edi] = this->gp[eax];
        return this->gp[edi];
    }

    bool cmp_hint_none(std::uint32_t hint) {
        this->flags.minus(hint & 0xffffu, 0xffffu, 2);
        return this->flags.zf != 0;
    }

    std::uint32_t widen_hint(std::uint32_t hint) {
        this->gp[edx] = logic::widen16(hint);
        return this->gp[edx];
    }

    bool cmp_lt(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.sf != this->flags.of;
    }

    std::uint32_t add_hint_index(std::uint32_t first, std::uint32_t hint_i32) {
        this->gp[eax] = this->flags.plus(first, hint_i32, 4);
        return this->gp[eax];
    }

    std::uint32_t compute_hint_range_ptr(std::uint32_t ranges_base, std::uint32_t combined) {
        auto &gp = this->gp;
        gp[eax] = combined + combined * 2u;
        gp[edx] = ranges_base + gp[eax] * 4u;
        return gp[edx];
    }

    std::uint32_t compute_hint_bounds_ptr(std::uint32_t params_base, std::uint32_t pidx) {
        auto &gp = this->gp;
        gp[eax] = pidx + pidx * 4u;
        gp[eax] = params_base + gp[eax] * 2u + 6u;
        return gp[eax];
    }

    bool hint_clamp_check_min(std::uint32_t bmin) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::bit_cast<std::int32_t>(bmin));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool hint_clamp_check_max(std::uint32_t bmax) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::bit_cast<std::int32_t>(bmax));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    bool scan_clamp_check_min(std::uint32_t bmin) {
        return hint_clamp_check_min(bmin);
    }

    bool scan_clamp_check_max(std::uint32_t bmax) {
        return hint_clamp_check_max(bmax);
    }

    void assign_xmm0_xmm1() { this->s.xmm[0] = this->s.xmm[1]; }

    bool ucomiss_equal_ordered() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], true);
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        set_high_byte(this->gp[eax], ah);
        this->flags.logic(ah & 0x44u, 1);
        return !this->flags.pf;
    }

    bool cmp_i16_positive(std::uint32_t word) {
        this->flags.minus(word & 0xffffu, 0u, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    void epilogue_hint(std::uint32_t hint) {
        auto &gp = this->gp;
        set_low_word(gp[eax], hint);
        gp[edi] = this->pop(0x21f9d2u);
        gp[esi] = this->pop(0x21f9d3u);
        gp[ebp] = this->pop(0x21f9d4u);
        gp[ebx] = this->pop(0x21f9d5u);
        gp[ecx] = this->pop(0x21f9d6u);
        this->ret(0x21f9d7u, 0u);
        this->publish(0x21f9d7u);
    }

    void init_best_distance_and_zero_ebx(std::uint32_t sentinel_bits) {
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(sentinel_bits));
        this->gp[ebx] = this->flags.logic(0u, 4);
    }

    bool test_positive(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(0u, 4);
        return 0u;
    }

    std::uint32_t scan_range_offset(std::uint32_t loop_i, std::uint32_t first) {
        auto &gp = this->gp;
        gp[eax] = this->flags.plus(loop_i, first, 4);
        gp[ecx] = gp[eax] + gp[eax] * 2u;
        return gp[ecx] * 4u;
    }

    std::uint32_t set_scan_range_ptr(std::uint32_t ptr) {
        this->gp[eax] = ptr;
        return ptr;
    }

    std::uint32_t compute_scan_param_ptr(std::uint32_t params_base, std::uint32_t pidx) {
        auto &gp = this->gp;
        gp[eax] = pidx + pidx * 4u;
        gp[ecx] = params_base + gp[eax] * 2u;
        return gp[ecx];
    }

    bool check_pitch_above_bend_max(std::uint32_t bend_hi) {
        this->s.xmm[2] = _mm_cvtsi32_ss(this->s.xmm[2], std::bit_cast<std::int32_t>(bend_hi));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void compute_dist_above_max() {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[2]);
    }

    void compute_dist_below_min(std::uint32_t bend_lo) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::bit_cast<std::int32_t>(bend_lo));
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[1]);
    }

    bool check_closer_distance() {
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void update_best_distance() { this->s.xmm[3] = this->s.xmm[0]; }

    std::uint32_t inc_ebx(std::uint32_t v) {
        this->gp[ebx] = this->flags.increment(v, 4, false);
        return this->gp[ebx];
    }

    std::uint32_t widen_ebx(std::uint32_t v) {
        this->gp[eax] = logic::widen16(v);
        return this->gp[eax];
    }

    void epilogue_best() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x21fa71u);
        gp[esi] = this->pop(0x21fa72u);
        gp[ebp] = this->pop(0x21fa73u);
        gp[ebx] = this->pop(0x21fa74u);
        gp[ecx] = this->pop(0x21fa75u);
        this->ret(0x21fa76u, 0u);
        this->publish(0x21fa76u);
    }

    void epilogue_exact(std::uint32_t idx) {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x21fa77u);
        gp[esi] = this->pop(0x21fa78u);
        gp[ebp] = this->pop(0x21fa79u);
        set_low_word(gp[eax], idx);
        gp[ebx] = this->pop(0x21fa7du);
        gp[ecx] = this->pop(0x21fa7eu);
        this->ret(0x21fa7fu, 0u);
        this->publish(0x21fa7fu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        using enum Access;
        switch (a) {
        case pitch_range_count:
            gp[ebp] = logic::widen8(v);
            break;
        case sound_gestalt_ptr:
            gp[esi] = v;
            break;
        case hint_first_range:
        case hint_params_idx:
        case hint_bound_max:
        case scan_params_idx:
        case scan_bound_min:
        case scan_bound_max:
        case scan_bend_max:
            gp[eax] = logic::widen16(v);
            break;
        case hint_params_base:
            gp[ebx] = v;
            break;
        case hint_ranges_base:
            gp[edx] = v;
            break;
        case hint_bound_min:
            gp[ebx] = logic::widen16(v);
            break;
        case scan_first_range:
            gp[edx] = logic::widen16(v);
            break;
        case scan_ranges_base:
            gp[edi] = v;
            break;
        case scan_params_base:
            gp[ecx] = v;
            break;
        case scan_bend_min:
            gp[ecx] = logic::widen16(v);
            break;
        case best_index_load:
            set_low_word(gp[eax], v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        logic::sound_range_selection::select(memory, *this, this->gp[ecx]);
    }
};

template<class State, class Reference> bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x21f960u, 0x21fa7fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_range_selection_detail
