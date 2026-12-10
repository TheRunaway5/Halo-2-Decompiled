#pragma once
// Boundary adapter for weighted sound permutation selector, 21FB20
// (native_tu15_sound_perm_select_weighted_systems.hpp).
// ABI: EAX = sound_def, CX = pitch_range_idx, ESI = played_mask_ptr,
//      [ESP+4] = last_played, [ESP+8] = rng_ptr, [ESP+0xC] = out_wrapped_ptr,
//      [ESP+0x10] = invert_skip_flag -> EAX = chosen_perm (RET 16).
// HALO2_REFERENCE_SOUND_PERM_SELECT_WEIGHTED=1 restores the translated body.
// HALO2_VERIFY_SOUND_PERM_SELECT_WEIGHTED=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_perm_select_weighted_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_sound_perm_select_weighted_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_sound_perm_select_weighted;
using Access = logic::sound_perm_select_weighted::Access;
using Outcome = logic::sound_perm_select_weighted::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_PERM_SELECT_WEIGHTED"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_PERM_SELECT_WEIGHTED"); return v; }
enum Branch : unsigned {
    accepted_normal,
    accepted_inverted_skip,
    accepted_after_mask_reset_with_last,
    accepted_after_mask_reset_no_last,
    accepted_with_wrapped_output,
    exhausted_retries,
    branch_count,
};
static_assert(unsigned(Outcome::exhausted_retries) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound perm select weighted"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x21fb23u, // first_pitch_range_read
    0x21fb2du, // arg_out_wrapped_init_read
    0x21fb36u, // sound_gestalt_init_read
    0x21fb3bu, // pitch_ranges_ptr_read
    0x21fb43u, // perm_count_init_read
    0x21fb47u, // local_perm_count_write
    0x21fb4du, // out_wrapped_clear_write
    0x21fb50u, // inv_65535_read
    0x21fb58u, // half_threshold_read
    0x21fb60u, // one_float_read
    0x21fb68u, // local_retry_init_write
    0x21fb70u, // arg_rng_ptr_pick_read
    0x21fb74u, // rng_seed_pick_read
    0x21fb81u, // rng_seed_pick_write
    0x21fb83u, // local_perm_count_pick_read
    0x21fb8eu, // perm_count_byte_read
    0x21fb9au, // played_mask_full_check_read
    0x21fba6u, // played_mask_reset_zero_write
    0x21fbacu, // perm_count_multi_check_read
    0x21fbb2u, // arg_last_played_read
    0x21fbc0u, // played_mask_set_last_write
    0x21fbc2u, // arg_last_played_clear_write
    0x21fbd1u, // played_mask_bit_check_read
    0x21fbdbu, // played_mask_mark_write
    0x21fbdfu, // local_perm_count_wrap_read
    0x21fbefu, // arg_out_wrapped_reload_read
    0x21fbf5u, // out_wrapped_set_write
    0x21fbf8u, // first_perm_index_read
    0x21fbfcu, // sound_gestalt_perm_read
    0x21fc02u, // perms_ptr_read
    0x21fc0au, // perm_skip_fraction_read
    0x21fc0fu, // arg_invert_flag_read
    0x21fc1du, // local_skip_thresh_write
    0x21fc31u, // local_skip_thresh_invert_write
    0x21fc37u, // arg_rng_ptr_skip_read
    0x21fc3bu, // rng_seed_skip_read
    0x21fc49u, // rng_seed_skip_write
    0x21fc50u, // local_rand_int_spill_write
    0x21fc54u, // local_rand_int_spill_read
    0x21fc5au, // x87_u32_bias_read
    0x21fc60u, // x87_inv_65535_read
    0x21fc66u, // local_skip_thresh_x87_read
    0x21fc72u, // local_retry_read
    0x21fc76u, // local_perm_count_retry_read
    0x21fc7fu, // local_retry_write
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_retry_write) + 1u);

template<class State> struct Adapter : Port<State> {
    bool invert_flag_nonzero{};
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }
    std::uint32_t eax_reg() const { return this->gp[eax]; }
    std::uint32_t mask_ptr() const { return this->gp[esi]; }

    void sub_esp() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    std::uint32_t add_pitch_range_index(std::uint16_t first_pr) {
        const std::uint32_t first_sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(first_pr)));
        const std::uint32_t cx_sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(this->gp[ecx]))));
        this->gp[ecx] = cx_sext;
        this->gp[eax] = this->flags.plus(first_sext, cx_sext, 4);
        return this->gp[eax];
    }

    void push_ebx() { this->push(0x21fb2cu, this->gp[ebx]); }

    bool test_out_wrapped_and_scale(std::uint32_t out_wrapped, std::uint32_t pr_sum) {
        this->flags.logic(out_wrapped & out_wrapped, 4);
        const bool has = !this->flags.zf;
        this->gp[edx] = pr_sum + pr_sum * 2u;
        return has;
    }

    std::uint32_t push_ebp_edi_resolve_pr(std::uint32_t pr_base) {
        this->push(0x21fb3eu, this->gp[ebp]);
        this->push(0x21fb3fu, this->gp[edi]);
        this->gp[edi] = pr_base + this->gp[edx] * 4u;
        return this->gp[edi];
    }

    std::uint32_t sext_perm_count(std::uint16_t raw_cnt) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw_cnt)));
    }

    void load_float_constants(std::uint32_t inv_bits, std::uint32_t half_bits, std::uint32_t one_bits) {
        this->s.xmm[1] = scalar(inv_bits);
        this->s.xmm[2] = scalar(half_bits);
        this->s.xmm[3] = scalar(one_bits);
    }

    std::uint32_t step_lcg_eax(std::uint32_t seed) {
        std::uint32_t v = this->flags.product(seed, logic::lcg_multiplier);
        v = this->flags.plus(v, logic::lcg_increment, 4);
        this->gp[eax] = v;
        return v;
    }

    std::uint32_t compute_candidate_pre(std::uint32_t seed, std::uint16_t local_cnt16) {
        const std::uint32_t cnt = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(local_cnt16)));
        std::uint32_t hi = this->flags.right(seed, 0x10u, 4, false);
        hi = this->flags.product(hi, cnt);
        this->gp[eax] = hi;
        return hi;
    }

    std::uint32_t build_full_mask_edx1(std::uint8_t cnt_byte) {
        this->gp[edx] = 1u;
        this->gp[ebp] = this->flags.shift(1u, cnt_byte, 4);
        return this->gp[ebp];
    }

    std::uint32_t finish_candidate_check_full(std::uint32_t cand_pre, std::uint32_t cur_mask, std::uint32_t full_mask) {
        this->gp[eax] = this->flags.right(cand_pre, 0x10u, 4, false);
        this->gp[ecx] = ~cur_mask;
        this->gp[ebp] = this->flags.increment(full_mask, 4, true);
        this->flags.logic(this->gp[ecx] & this->gp[ebp], 4);
        return this->gp[eax];
    }

    bool was_full_mask_zero() const { return this->flags.zf; }

    bool is_count_gt_one(std::uint16_t cnt) {
        this->flags.minus(cnt, std::uint16_t(this->gp[edx] & 0xffffu), 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }

    bool is_invalid_last_played(std::uint32_t last_val) {
        this->flags.minus(last_val & 0xffffu, logic::invalid_last_played16, 2);
        return this->flags.zf;
    }

    std::uint32_t shift_one_by_last(std::uint32_t last_val) {
        this->gp[ebp] = this->flags.shift(this->gp[edx], last_val & 0xffu, 4);
        return this->gp[ebp];
    }

    std::uint32_t build_candidate_bit(std::uint32_t cand) {
        const std::uint32_t sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(cand))));
        this->gp[ebp] = sext;
        this->gp[ecx] = sext;
        this->gp[edx] = this->flags.shift(this->gp[edx], sext & 0xffu, 4);
        return this->gp[edx];
    }

    bool is_candidate_already_played(std::uint32_t live_mask, std::uint32_t cand_bit) {
        this->flags.logic(live_mask & cand_bit, 4);
        return !this->flags.zf;
    }

    std::uint32_t mark_candidate_check_wrapped_ptr(std::uint32_t live_mask, std::uint32_t cand_bit) {
        this->gp[edx] = this->flags.logic(cand_bit | live_mask, 4);
        this->flags.logic(this->gp[ebx] & this->gp[ebx], 4);
        return this->gp[edx];
    }

    bool has_wrapped_ptr_after_mark() const { return !this->flags.zf; }

    bool check_now_full(std::uint32_t new_mask, std::uint32_t cnt_wrap) {
        this->gp[ebx] = this->flags.shift(1u, cnt_wrap & 0xffu, 4);
        this->gp[edx] = ~new_mask;
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, true);
        this->flags.logic(this->gp[edx] & this->gp[ebx], 4);
        return this->flags.zf;
    }

    std::uint32_t compute_perm_offset(std::uint16_t first_perm) {
        const std::uint32_t first_sext = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(first_perm)));
        std::uint32_t sum = this->flags.plus(first_sext, this->gp[ebp], 4);
        sum = this->flags.shift(sum, logic::perm_entry_shift, 4);
        this->gp[edx] = sum;
        return sum;
    }

    std::uint32_t compute_skip_float(std::uint16_t skip_raw, std::uint8_t invert_flag) {
        this->flags.logic(invert_flag & invert_flag, 1);
        invert_flag_nonzero = !this->flags.zf;
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::int32_t(std::uint32_t(skip_raw)));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[1]);
        return scalar_bits(this->s.xmm[0]);
    }

    bool should_invert_skip() {
        if (!invert_flag_nonzero) return false;
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        return !this->flags.cf;
    }

    std::uint32_t compute_inverted_skip() {
        this->s.xmm[4] = _mm_sub_ss(this->s.xmm[3], this->s.xmm[0]);
        return scalar_bits(this->s.xmm[4]);
    }

    std::uint32_t step_lcg_ecx(std::uint32_t seed) {
        std::uint32_t v = this->flags.product(seed, logic::lcg_multiplier);
        v = this->flags.plus(v, logic::lcg_increment, 4);
        this->gp[ecx] = v;
        return v;
    }

    std::uint32_t extract_rand_u16(std::uint32_t seed) {
        const std::uint32_t hi = this->flags.right(seed, 0x10u, 4, false);
        this->gp[ecx] = hi;
        this->flags.logic(hi & hi, 4);
        return hi;
    }

    bool x87_load_int_check_neg(std::uint32_t spilled_u16) {
        this->s.fp.push(static_cast<long double>(std::bit_cast<std::int32_t>(spilled_u16)));
        this->s.fp.status &= ~0x200u;
        return this->flags.sf != this->flags.of;
    }

    void x87_add_bias(std::uint32_t bias_bits) {
        this->s.fp.st(0) = physics_step_detail::add(this->s.fp.st(0), physics_step_detail::ext(physics_step_detail::f(bias_bits)));
    }

    void x87_mul_inv(std::uint32_t inv_bits) {
        this->s.fp.st(0) = physics_step_detail::mul(this->s.fp.st(0), physics_step_detail::ext(physics_step_detail::f(inv_bits)));
    }

    bool x87_compare_rand_lt_skip(std::uint32_t thresh_bits) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(thresh_bits)));
        this->s.fp.status &= ~0x200u;
        std::swap(this->s.fp.st(0), this->s.fp.st(1));
        this->s.fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        return this->flags.cf;
    }

    std::uint32_t increment_and_check_retries(std::uint32_t retries, std::uint32_t cnt) {
        const std::uint32_t next = this->flags.increment(retries, 4, false);
        this->gp[edx] = next;
        const std::uint32_t limit = this->flags.plus(cnt, cnt, 4);
        this->gp[ecx] = limit;
        this->flags.minus(next, limit, 4);
        return next;
    }

    bool retries_exhausted() const { return this->flags.zf; }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == first_pitch_range_read)
            this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == arg_out_wrapped_init_read || a == arg_out_wrapped_reload_read) this->gp[ebx] = value;
        else if (a == sound_gestalt_init_read || a == rng_seed_pick_read) this->gp[eax] = value;
        else if (a == pitch_ranges_ptr_read || a == arg_rng_ptr_pick_read || a == played_mask_full_check_read
            || a == arg_last_played_read || a == played_mask_bit_check_read || a == local_perm_count_wrap_read
            || a == sound_gestalt_perm_read || a == perms_ptr_read || a == rng_seed_skip_read
            || a == local_perm_count_retry_read)
            this->gp[ecx] = value;
        else if (a == perm_count_init_read || a == first_perm_index_read)
            this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == local_perm_count_pick_read)
            this->gp[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(value))));
        else if (a == perm_count_byte_read || a == arg_invert_flag_read)
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (value & 0xffu);
        else if (a == perm_skip_fraction_read) this->gp[edx] = value & 0xffffu;
        else if (a == arg_rng_ptr_skip_read || a == local_retry_read) this->gp[edx] = value;
    }

    void finish() {
        this->gp[edi] = this->pop(0x21fc89u);
        this->gp[ebp] = this->pop(0x21fc8au);
        this->gp[ebx] = this->pop(0x21fc8bu);
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x21fc8fu, logic::ret_pop_bytes);
        this->publish(0x21fc8fu);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_perm_select_weighted::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x21fb20u, 0x21fc8fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_perm_select_weighted_detail
