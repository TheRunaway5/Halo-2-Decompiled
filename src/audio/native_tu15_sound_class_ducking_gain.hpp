#pragma once
// Boundary adapter for sound class ducking/envelope gain evaluator, 129B20
// (native_tu15_sound_class_ducking_gain_systems.hpp).
// ABI: CX = int16 sound_class_index -> EAX = float gain bits (RET 0).
// Calls direct run_228220.
// HALO2_REFERENCE_SOUND_CLASS_DUCKING_GAIN=1 restores the translated body.
// HALO2_VERIFY_SOUND_CLASS_DUCKING_GAIN=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_class_ducking_gain_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_sound_class_ducking_gain_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_sound_class_ducking_gain;
using Access = logic::sound_class_ducking_gain::Access;
using Outcome = logic::sound_class_ducking_gain::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_CLASS_DUCKING_GAIN"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_CLASS_DUCKING_GAIN"); return v; }
enum Branch : unsigned {
    immune_fast_return,
    same_slot_hold_full,
    same_slot_overlap_fade,
    same_slot_fade_in_only,
    same_slot_zero_fade_in_skip,
    distinct_both_fading,
    distinct_fade_out_only,
    distinct_fade_in_only,
    distinct_neither_active,
    branch_count,
};
static_assert(unsigned(Outcome::distinct_neither_active) == Branch::distinct_neither_active);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound class ducking gain"}; return v; }

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}
inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x129b23u, 0x129b32u, 0x129b35u, 0x129b3cu, 0x129b4du, 0x129b53u, 0x129b62u, 0x129b70u,
    0x129b78u, 0x129b83u, 0x129b92u, 0x129b97u, 0x129ba8u, 0x129bb9u, 0x129bc7u, 0x129bd2u,
    0x129bdau, 0x129be7u, 0x129bfau, 0x129c0bu, 0x129c0du, 0x129c11u, 0x129c17u, 0x129c1fu,
    0x129c2du, 0x129c3cu, 0x129c42u, 0x129c4bu, 0x129c53u, 0x129c5fu, 0x129c6cu, 0x129c6eu,
    0x129c72u, 0x129c78u, 0x129c80u, 0x129c92u, 0x129c99u, 0x129c9fu, 0x129ca8u, 0x129caau,
    0x129caeu, 0x129cb4u, 0x129cbbu, 0x129cc1u, 0x129ccau, 0x129cd2u, 0x129ce4u, 0x129cf3u,
    0x129cfcu, 0x129d1bu, 0x129d1du, 0x129d21u, 0x129d27u, 0x129d2bu, 0x129d3du, 0x129d43u,
    0x129d49u, 0x129d4du, 0x129d5bu, 0x129d6au, 0x129d72u, 0x129d7fu, 0x129d81u, 0x129d85u,
    0x129d8bu, 0x129d8fu, 0x129da1u, 0x129da8u, 0x129daeu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::cur_local_out_read) + 1u);

template<class State, class TableChild> struct Adapter : Port<State> {
    TableChild &table_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, TableChild &tc)
        : Port<State>(s, c, t, {}), table_child(tc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    void sub_stack() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::stack_frame_bytes, 4);
    }

    std::uint32_t compute_class_entry_push_edi(std::uint32_t idx_word, std::uint32_t state_base) {
        auto &gp = this->gp;
        gp[eax] = widen16(idx_word);
        gp[eax] = this->flags.shift(gp[eax], 4u, 4);
        gp[eax] = this->flags.plus(gp[eax], state_base, 4);
        this->push(0x129b31u, gp[edi]);
        return gp[eax];
    }

    bool test_ducking_enabled(std::uint32_t flags_byte) {
        const std::uint32_t inv = (~flags_byte) & 0xffu;
        set_low_byte(this->gp[eax], inv);
        this->flags.logic(inv & logic::immune_flag_bit, 1);
        return !this->flags.zf;
    }

    std::uint32_t push_esi_and_call_table_query(std::uint32_t class_idx_word) {
        this->push(0x129b46u, this->gp[esi]);
        this->push(0x129b47u, class_idx_word);
        this->call(0x129b48u, 0x129b4du, logic::ducking_table_query_target, table_child);
        return this->gp[eax];
    }

    bool eq32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }

    std::uint32_t compute_same_delta_and_slot_off(std::uint32_t cur_el, std::uint32_t prev_el, std::uint32_t slot) {
        this->s.xmm[3] = _mm_sub_ss(scalar(cur_el), scalar(prev_el));
        this->gp[esi] = this->flags.shift(slot, 4u, 4);
        return this->gp[esi];
    }

    std::uint32_t set_eax_env_and_cmp_hold(std::uint32_t duck_tbl, std::uint32_t slot_off, std::uint32_t hold_dur) {
        this->flags.scalar_compare(this->s.xmm[3], scalar(hold_dur), false);
        this->gp[eax] = logic::ducking_table_base_offset + slot_off + duck_tbl;
        return this->gp[eax];
    }

    bool same_in_hold() const { return this->flags.cf || this->flags.zf; }

    std::uint32_t add_hold_pop_esi(std::uint32_t t_sse, std::uint32_t b_sse) {
        this->s.xmm[0] = ordered_add_ss(scalar(t_sse), scalar(b_sse));
        this->gp[esi] = this->pop(0x129cbau);
        return scalar_bits(this->s.xmm[0]);
    }

    bool scalar_lt_xmm1_xmm0(std::uint32_t, std::uint32_t) {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return this->flags.cf;
    }

    bool scalar_lt_xmm1_xmm0_keep_eps(std::uint32_t) {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return this->flags.cf;
    }

    bool overlap_duration_exceeds_delta(std::uint32_t hold_add) {
        auto &x = this->s.xmm;
        x[0] = x[1];
        x[0] = ordered_add_ss(x[0], scalar(hold_add));
        this->flags.scalar_compare(x[0], x[3], false);
        return !this->flags.cf && !this->flags.zf;
    }

    void overlap_prep_inv_fi(std::uint32_t fi_div1) {
        auto &x = this->s.xmm;
        x[2] = x[4];
        x[2] = _mm_div_ss(x[2], scalar(fi_div1));
    }

    void overlap_step_mul(std::uint32_t hold_sub) {
        auto &x = this->s.xmm;
        x[0] = x[3];
        x[0] = _mm_sub_ss(x[0], scalar(hold_sub));
        x[0] = ordered_mul_ss(x[0], x[2]);
        x[0] = ordered_mul_ss(x[0], x[1]);
    }

    void overlap_step_accum(std::uint32_t cur_el2) {
        auto &x = this->s.xmm;
        x[1] = _mm_sub_ss(scalar(cur_el2), x[3]);
        x[1] = ordered_add_ss(x[1], x[0]);
        x[0] = x[1];
    }

    void overlap_clamp_factor(std::uint32_t fi_div2) {
        auto &x = this->s.xmm;
        x[1] = _mm_div_ss(x[1], scalar(fi_div2));
        x[0] = ordered_mul_ss(x[0], x[2]);
        this->flags.scalar_compare(x[4], x[0], false);
        if (this->flags.cf || this->flags.zf) {
            x[1] = x[4];
        }
    }

    void overlap_lerp_mul(std::uint32_t t_sse, std::uint32_t z_sse) {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(scalar(t_sse), scalar(z_sse));
        x[0] = ordered_mul_ss(x[0], x[1]);
    }

    std::uint32_t overlap_lerp_add_pop_esi(std::uint32_t b_sse) {
        auto &x = this->s.xmm;
        x[1] = scalar(b_sse);
        x[0] = ordered_add_ss(x[0], x[2]);
        x[1] = ordered_add_ss(x[1], x[0]);
        this->gp[esi] = this->pop(0x129c3bu);
        return scalar_bits(x[1]);
    }

    void fadein_compute_clamp(std::uint32_t, std::uint32_t fi_dur) {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(x[0], x[3]);
        x[0] = _mm_div_ss(x[0], scalar(fi_dur));
        this->flags.scalar_compare(x[1], x[0], false);
        if (!this->flags.cf && !this->flags.zf) {
            x[1] = x[0];
        }
    }

    std::uint32_t fadein_lerp_pop_esi(std::uint32_t t_sse, std::uint32_t z_sse, std::uint32_t b_sse) {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(scalar(t_sse), scalar(z_sse));
        x[0] = ordered_mul_ss(x[0], x[1]);
        x[0] = ordered_add_ss(x[0], x[2]);
        x[0] = ordered_add_ss(x[0], scalar(b_sse));
        this->gp[esi] = this->pop(0x129c98u);
        return scalar_bits(x[0]);
    }

    void zero_esi() {
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
    }

    std::uint32_t shl4_ecx(std::uint32_t v) {
        this->gp[ecx] = this->flags.shift(v, 4u, 4);
        return this->gp[ecx];
    }

    std::uint32_t set_ecx_env_and_cmp_eps(std::uint32_t duck_tbl, std::uint32_t off, std::uint32_t) {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        this->gp[ecx] = logic::ducking_table_base_offset + off + duck_tbl;
        return this->gp[ecx];
    }

    std::uint32_t set_eax_env_and_cmp_eps(std::uint32_t duck_tbl, std::uint32_t off, std::uint32_t) {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        this->gp[eax] = logic::ducking_table_base_offset + off + duck_tbl;
        return this->gp[eax];
    }

    bool last_cf() const { return this->flags.cf; }

    void prev_div_hold_by_fout(std::uint32_t) {
        this->s.xmm[1] = _mm_div_ss(this->s.xmm[1], this->s.xmm[0]);
    }

    void prev_clamp_factor(std::uint32_t) {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(x[0], x[1]);
        x[1] = _mm_xor_ps(x[1], x[1]);
        this->flags.scalar_compare(x[1], x[0], false);
        if (!this->flags.cf && !this->flags.zf) return;
        this->flags.scalar_compare(x[0], x[2], false);
        x[1] = x[2];
        if (!this->flags.cf && !this->flags.zf) return;
        x[1] = x[0];
    }

    std::uint32_t prev_lerp_add(std::uint32_t z_sse, std::uint32_t t_sse, std::uint32_t b_sse) {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(scalar(z_sse), scalar(t_sse));
        x[0] = ordered_mul_ss(x[0], x[1]);
        x[0] = ordered_add_ss(x[0], x[3]);
        x[0] = ordered_add_ss(x[0], scalar(b_sse));
        return scalar_bits(x[0]);
    }

    void cur_div_clamp(std::uint32_t, std::uint32_t c_fin2) {
        auto &x = this->s.xmm;
        x[0] = _mm_div_ss(x[0], scalar(c_fin2));
        this->flags.scalar_compare(x[2], x[0], false);
        if (!this->flags.cf && !this->flags.zf) {
            x[2] = x[0];
        }
    }

    std::uint32_t cur_lerp_pop_esi(std::uint32_t z_sse, std::uint32_t t_sse, std::uint32_t b_sse) {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(scalar(t_sse), scalar(z_sse));
        x[0] = ordered_mul_ss(x[0], x[2]);
        x[0] = ordered_add_ss(x[0], x[1]);
        x[0] = ordered_add_ss(x[0], scalar(b_sse));
        this->gp[esi] = this->pop(0x129da7u);
        return scalar_bits(x[0]);
    }

    void finish_fast() {
        auto &gp = this->gp;
        gp[eax] = gp[edi];
        gp[edi] = this->pop(0x129db9u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x129dbdu, 0u);
        this->publish(0x129dbdu);
    }

    void finish_129dbe() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0x129dbeu);
        gp[eax] = gp[edi];
        gp[edi] = this->pop(0x129dc1u);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(0x129dc5u, 0u);
        this->publish(0x129dc5u);
    }

    void finish_after_pop_esi(std::uint32_t pop_edi_pc, std::uint32_t, std::uint32_t ret_pc) {
        auto &gp = this->gp;
        gp[edi] = this->pop(pop_edi_pc);
        gp[esp] = this->flags.plus(gp[esp], logic::stack_frame_bytes, 4);
        this->ret(ret_pc, 0u);
        this->publish(ret_pc);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        using enum Access;
        switch (a) {
        case class_state_base_read:
        case listeners_base_read:
        case fadein_target_read:
        case cur_target_read:
            gp[edx] = v;
            break;
        case base_gain_read:
        case prev_local_base_reload:
            gp[edi] = v;
            break;
        case class_flags_read:
            set_low_byte(gp[eax], v);
            break;
        case prev_slot_read:
        case overlap_target_read:
        case prev_target_read:
        case cur_slot_dist_read:
            gp[ecx] = v;
            break;
        case cur_slot_same_read:
            gp[esi] = v;
            break;
        case hold_target_read:
        case overlap_local_out_read:
        case fadein_local_out_read:
        case hold_local_out_read:
        case cur_local_out_read:
            gp[eax] = v;
            break;
        case cur_elapsed_same_read:
        case prev_local_target_sse_read:
            x[3] = scalar(v);
            break;
        case same_fade_in_read:
        case same_fade_out_read:
        case cur_elapsed_overlap_read:
        case overlap_local_base_read:
        case fadein_one_read:
        case prev_hold_read:
        case cur_local_zero_sse_read:
            x[1] = scalar(v);
            break;
        case same_eps_read:
        case overlap_local_target_sse_read:
        case fadein_cur_elapsed_read:
        case fadein_local_target_sse_read:
        case hold_local_target_sse_read:
        case prev_fade_out_read:
        case prev_elapsed_dist_read:
        case prev_local_zero_sse_read:
        case cur_fade_in_read:
        case cur_elapsed_dist_read:
        case cur_local_target_sse_read:
            x[0] = scalar(v);
            break;
        case same_one_read:
        case dist_eps_read:
            x[4] = scalar(v);
            break;
        case overlap_local_zero_sse_read:
        case fadein_local_zero_sse_read:
        case dist_one_read:
            x[2] = scalar(v);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_class_ducking_gain::run(memory, *this, this->gp[ecx]);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class TableChild>
bool bridge(State &s, Reference reference, TableChild table_child) {
    return run_owner(s, 0x129b20u, 0x129dc5u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, TableChild>(v, c, t, table_child);
        });
}
} // namespace halo2::native_sound_class_ducking_gain_detail
