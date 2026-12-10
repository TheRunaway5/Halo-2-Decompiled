#pragma once
// Boundary adapter for unit speech lipsync curve evaluator, 110520
// (native_tu15_unit_speech_lipsync_eval_systems.hpp).
// ABI: EAX = lipsync_packet_ptr, EDX = lipsync_state_ptr,
//      [ESP+4] = playback_time, [ESP+8] = blend_rate, [ESP+0xC] = override_flag -> RET 12.
// HALO2_REFERENCE_UNIT_SPEECH_LIPSYNC_EVAL=1 restores the translated body.
// HALO2_VERIFY_UNIT_SPEECH_LIPSYNC_EVAL=1 records the native run and replays
// the unmodified translated body against it.
#include "campaign/ai/native_tu15_unit_speech_lipsync_eval_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <cmath>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_unit_speech_lipsync_eval_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_unit_speech_lipsync_eval;
using Access = logic::unit_speech_lipsync_eval::Access;
using Outcome = logic::unit_speech_lipsync_eval::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_UNIT_SPEECH_LIPSYNC_EVAL"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_UNIT_SPEECH_LIPSYNC_EVAL"); return v; }
enum Branch : unsigned {
    size_too_small,
    null_curve_block,
    magic_mismatch,
    empty_curve_count,
    evaluated_no_active,
    evaluated_active_only,
    evaluated_with_eviction,
    branch_count,
};
static_assert(unsigned(Outcome::evaluated_with_eviction) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Unit speech lipsync eval"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }
inline long double ext_f32(std::uint32_t bits) { return physics_step_detail::ext(std::bit_cast<float>(bits)); }
inline std::int32_t sext8(std::uint8_t v) { return std::int32_t(std::bit_cast<std::int8_t>(v)); }
inline std::int32_t sext16(std::uint16_t v) { return std::int32_t(std::bit_cast<std::int16_t>(v)); }

inline constexpr std::uint32_t sites[]{
    0x110520u, // arg_time_read
    0x110526u, // state_time_write
    0x11052bu, // packet_size_read
    0x11053du, // packet_block_read
    0x110545u, // local_block_write
    0x11054fu, // block_magic_read
    0x11055bu, // weight_scale_read
    0x110572u, // local_active_zero_write
    0x110580u, 0x110589u, 0x110595u, 0x1105a2u, // unpack 0
    0x1105abu, 0x1105b4u, 0x1105c0u, 0x1105cdu, // unpack 1
    0x1105d6u, 0x1105dfu, 0x1105ebu, 0x1105f8u, // unpack 2
    0x110601u, 0x11060au, 0x110616u, 0x110623u, // unpack 3
    0x11062cu, 0x110635u, 0x110641u, 0x11064eu, // unpack 4
    0x110657u, 0x110660u, 0x11066cu, 0x110679u, // unpack 5
    0x1106acu, 0x1106aeu, 0x1106b4u, // clear_ch
    0x1106b7u, // local_weights_ptr_write
    0x1106bbu, 0x1106bdu, 0x1106c0u, // clear_w
    0x1106c3u, // block_count_read
    0x1106ceu, // local_count_write
    0x1106d2u, // local_keys_base_write
    0x1106dcu, // epsilon_read
    0x1106e4u, 0x1106eau, 0x1106f0u, 0x1106f6u, 0x1106fcu, // hoisted xmm reads
    0x11070bu, // local_desc_ptr_write
    0x11070fu, // local_prev_delta_write
    0x110715u, // loop_reload_time_read
    0x110720u, // loop_desc_ptr_read
    0x110724u, // desc_first_key_read
    0x110728u, // loop_keys_base_read
    0x110732u, // arg_override_read
    0x11073bu, // local_sample_zero_write
    0x110758u, // desc_key_count_read
    0x11077du, // loop_magic_read
    0x110788u, 0x11078fu, 0x110793u, // first key
    0x11079cu, 0x11079fu, 0x1107afu, // last key
    0x1107b8u, 0x1107beu, // local_first/last_val_write
    0x1107c6u, // fallback_last_val_read
    0x1107e4u, // local_sample_last_write
    0x110807u, 0x11080eu, 0x110812u, // search key
    0x110817u, 0x11081fu, // search time write / fallback
    0x110849u, 0x110851u, 0x110856u, // pair k0
    0x11085fu, 0x110864u, 0x11086du, // pair k1
    0x11087eu, 0x110884u, 0x11088au, // local_v0/t1/v1_write
    0x110892u, // fallback_v0_read
    0x1108a8u, // interp_time_read
    0x1108c3u, 0x1108cfu, // hermite 3, 2
    0x1108e3u, // local_s_zero_write
    0x1108ebu, // one_float_read
    0x1108f6u, 0x1108feu, // local_s_one / clamp
    0x110904u, 0x110908u, 0x11090eu, 0x110912u, 0x110916u, // x87 lerp
    0x11091au, // local_sample_interp_write
    0x110920u, // x87_eps_interp_read
    0x11092cu, // local_sample_eps_zero_write
    0x110932u, // reload_first_val_read
    0x110938u, 0x11093cu, 0x110940u, // x87 blend setup
    0x110944u, 0x110947u, 0x11094eu, // x87 blend ops
    0x110951u, 0x110957u, // blend / abs writes
    0x11095bu, // x87_eps_blend_read
    0x11096bu, // local_active_count_read
    0x110974u, 0x11097au, 0x110980u, // insert
    0x110988u, // local_active_count_write
    0x110991u, // local_sample_deg_write
    0x110999u, // local_sample_before_first_write
    0x1109a1u, // max_sentinel_read
    0x1109c0u, 0x1109c5u, 0x1109cbu, 0x1109cbu, 0x1109cfu, 0x1109d6u, 0x1109deu, 0x1109e2u, // min0
    0x1109e8u, 0x1109ecu, 0x1109f2u, 0x1109f2u, 0x1109f6u, 0x1109fdu, 0x110a04u, 0x110a08u, // min1
    0x110a0eu, 0x110a13u, 0x110a19u, 0x110a19u, 0x110a1du, 0x110a24u, 0x110a2bu, 0x110a2fu, // min2
    0x110a35u, 0x110a3au, 0x110a40u, 0x110a40u, 0x110a44u, 0x110a4bu, 0x110a53u, 0x110a57u, // min3
    0x110a5du, 0x110a62u, 0x110a68u, 0x110a68u, 0x110a6cu, 0x110a73u, 0x110a7bu, 0x110a7fu, // min4
    0x110a85u, 0x110a8au, 0x110a90u, 0x110a90u, 0x110a94u, 0x110a9bu, 0x110aa3u, 0x110aa7u, // min5
    0x110abfu, 0x110acau, 0x110ad0u, 0x110ad6u, // replace
    0x110addu, 0x110ae1u, 0x110aebu, // next curve
    0x110af5u, 0x110afdu, 0x110b01u, // quant setup
    0x110b10u, 0x110b17u, 0x110b21u, 0x110b24u, 0x110b2au, 0x110b4du, // quant loop
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::state_weight_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t eax_val() const { return this->gp[eax]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t edx_val() const { return this->gp[edx]; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }
    std::uint32_t ebp_val() const { return this->gp[ebp]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }

    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return scalar_bits(this->s.xmm[1]); }
    std::uint32_t xmm2_bits() const { return scalar_bits(this->s.xmm[2]); }
    std::uint32_t xmm7_bits() const { return scalar_bits(this->s.xmm[7]); }
    void set_xmm0(std::uint32_t b) { this->s.xmm[0] = scalar(b); }
    void set_xmm1(std::uint32_t b) { this->s.xmm[1] = scalar(b); }
    void set_xmm2(std::uint32_t b) { this->s.xmm[2] = scalar(b); }
    void set_xmm3(std::uint32_t b) { this->s.xmm[3] = scalar(b); }
    void set_xmm4(std::uint32_t b) { this->s.xmm[4] = scalar(b); }
    void set_xmm5(std::uint32_t b) { this->s.xmm[5] = scalar(b); }
    void set_xmm6(std::uint32_t b) { this->s.xmm[6] = scalar(b); }
    void set_xmm7(std::uint32_t b) { this->s.xmm[7] = scalar(b); }

    void alloc_frame(std::uint32_t bytes) { this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4); }
    bool is_size_too_small(std::uint32_t pkt_size, std::uint32_t min_bytes) {
        this->flags.minus(pkt_size, min_bytes, 4);
        return this->flags.cf || this->flags.zf;
    }
    void push_ebx() { this->push(0x11053cu, this->gp[ebx]); }
    void push_ebp_zero() {
        this->push(0x110540u, this->gp[ebp]);
        this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4);
    }
    bool cmp_block_null(std::uint32_t blk) {
        this->flags.minus(blk, this->gp[ebp], 4);
        return this->flags.zf;
    }
    bool is_magic_mismatch(std::uint16_t magic, std::uint16_t expected) {
        this->flags.minus(magic, expected, 2);
        return !this->flags.zf;
    }
    void push_edi() { this->push(0x110563u, this->gp[edi]); }
    void setup_prev_zero_fill(std::uint32_t cnt) {
        this->gp[ecx] = cnt;
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[edi] = this->gp[esp] + 0xb4u;
    }
    void rep_stosd_at(std::uint32_t pc) {
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
        while (this->gp[ecx]) {
            this->store(pc, this->gp[edi], 4, this->gp[eax]);
            this->gp[edi] += delta;
            --this->gp[ecx];
        }
    }
    void rep_stosd_prev() { rep_stosd_at(0x110576u); }
    void push_esi() { this->push(0x110578u, this->gp[esi]); }

    bool check_channel_nonneg(std::uint8_t ch8) {
        this->gp[ecx] = std::uint32_t(sext8(ch8));
        this->flags.minus(this->gp[ecx], this->gp[ebp], 4);
        return this->flags.sf == this->flags.of;
    }
    bool check_channel_in_bounds(std::uint16_t cnt16, std::uint32_t max_prev) {
        this->gp[esi] = std::uint32_t(sext16(cnt16));
        this->flags.minus(this->gp[ecx], this->gp[esi], 4);
        if (this->flags.sf == this->flags.of) return false;
        this->flags.minus(this->gp[ecx], max_prev, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t scale_prior_weight(std::uint8_t w8) {
        this->gp[esi] = std::uint32_t(sext8(w8));
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], std::int32_t(this->gp[esi]));
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        return xmm1_bits();
    }
    bool advance_unpack_group(std::uint32_t limit) {
        this->gp[eax] = this->flags.plus(this->gp[eax], 6u, 4);
        this->flags.minus(this->gp[eax], limit, 4);
        return this->flags.sf != this->flags.of;
    }

    void rep_stosd_top_arrays(std::uint32_t cnt) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = cnt;
        this->gp[edi] = this->gp[esp] + 0x88u;
        rep_stosd_at(0x11069cu);
        this->gp[ecx] = cnt;
        this->gp[edi] = this->gp[esp] + 0x58u;
        rep_stosd_at(0x1106a7u);
    }
    std::uint32_t set_ecx_state_channels(std::uint32_t addr) {
        this->gp[ecx] = addr;
        return addr;
    }
    std::uint32_t advance_edx_state_weights(std::uint32_t off) {
        this->gp[edx] = this->flags.plus(this->gp[edx], off, 4);
        return this->gp[edx];
    }
    bool setup_curve_loop_bounds(std::uint32_t blk, std::uint16_t cnt16) {
        this->gp[ecx] = std::uint32_t(sext16(cnt16));
        this->flags.minus(this->gp[ecx], this->gp[ebp], 4);
        this->gp[eax] = blk + 0x10u;
        this->gp[edx] = this->gp[eax] + this->gp[ecx] * 4u;
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void compute_prev_delta() {
        this->gp[ecx] = this->gp[esp] + 0xb8u;
        this->gp[ecx] = this->flags.minus(this->gp[ecx], this->gp[eax], 4);
    }

    std::uint32_t prepare_curve_keys(std::uint32_t keys_base, std::uint16_t first_key) {
        this->gp[ecx] = std::uint32_t(sext16(first_key));
        this->gp[edx] = keys_base;
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->gp[ecx] = this->gp[edx] + this->gp[ecx] * 4u;
        return this->gp[ecx];
    }
    bool test_byte_nonzero(std::uint8_t b) {
        this->gp[edx] = (this->gp[edx] & ~0xffu) | b;
        this->flags.logic(b & b, 1);
        return !this->flags.zf;
    }
    bool eval_override_suppression(bool ovr_nz, std::uint32_t c0, std::uint32_t c1, std::uint32_t c2) {
        if (ovr_nz) {
            this->flags.minus(this->gp[ebp], c0, 4);
            bool hit = this->flags.zf;
            if (!hit) {
                this->flags.minus(this->gp[ebp], c1, 4);
                hit = this->flags.zf;
            }
            if (!hit) {
                this->flags.minus(this->gp[ebp], c2, 4);
                hit = this->flags.zf;
            }
            if (hit) {
                this->gp[edx] = (this->gp[edx] & ~0xffu) | 1u;
                return true;
            }
        }
        const std::uint8_t dl = std::uint8_t(this->gp[edx] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(dl ^ dl, 1));
        this->gp[edx] = (this->gp[edx] & ~0xffu) | z;
        return false;
    }
    bool should_eval_curve(std::uint16_t kcnt, bool suppressed) {
        this->gp[eax] = (this->gp[eax] & ~0xffffu) | kcnt;
        this->flags.logic(kcnt & kcnt, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) return false;
        const std::uint8_t dl = std::uint8_t(this->gp[edx] & 0xffu);
        this->flags.logic(dl & dl, 1);
        return !suppressed && this->flags.zf;
    }
    std::uint32_t compute_last_key_ptr(std::uint32_t keys_ptr, std::uint16_t kcnt) {
        this->flags.minus(kcnt, 1u, 2);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            this->gp[edx] = std::uint32_t(sext16(kcnt));
            this->gp[edx] = keys_ptr + this->gp[edx] * 4u - 4u;
        } else {
            this->gp[edx] = keys_ptr;
        }
        return this->gp[edx];
    }
    bool is_magic_equal_di(std::uint16_t magic, std::uint16_t expected) {
        this->gp[edi] = (this->gp[edi] & ~0xffffu) | magic;
        this->flags.minus(magic, expected, 2);
        return this->flags.zf;
    }
    bool check_di_magic(std::uint16_t expected) {
        this->flags.minus(std::uint16_t(this->gp[edi] & 0xffffu), expected, 2);
        return this->flags.zf;
    }
    void cvtsi_xmm5(std::uint16_t v) {
        this->gp[esi] = std::uint32_t(sext16(v));
        this->s.xmm[5] = _mm_cvtsi32_ss(this->s.xmm[5], std::int32_t(this->gp[esi]));
    }
    void scale_first_key(std::uint32_t ts, std::uint16_t kv0) {
        this->gp[esi] = std::uint32_t(sext16(kv0));
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[5], scalar(ts));
        this->s.xmm[1] = _mm_cvtsi32_ss(this->s.xmm[1], std::int32_t(this->gp[esi]));
    }
    void cvtsi_xmm0_and_scale_first_val(std::uint16_t kv1, std::uint16_t kt1) {
        this->gp[esi] = std::uint32_t(sext16(kt1));
        this->gp[edx] = std::uint32_t(sext16(kv1));
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::int32_t(this->gp[edx]));
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[4]);
        this->s.xmm[6] = _mm_cvtsi32_ss(this->s.xmm[6], std::int32_t(this->gp[esi]));
    }
    void scale_last_key(std::uint32_t ts) {
        this->s.xmm[6] = _mm_mul_ss(this->s.xmm[6], scalar(ts));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[4]);
    }
    bool before_or_single_key(std::uint16_t kcnt) {
        this->flags.scalar_compare(this->s.xmm[5], this->s.xmm[7], false);
        if (!this->flags.cf) return true;
        this->flags.minus(kcnt, 1u, 2);
        return this->flags.zf;
    }
    bool at_or_after_last_key() {
        this->flags.scalar_compare(this->s.xmm[7], this->s.xmm[6], false);
        return !this->flags.cf;
    }
    bool begin_key_search(std::uint16_t kcnt, std::uint32_t keys_ptr) {
        this->gp[eax] = std::uint32_t(sext16(kcnt));
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        this->gp[esi] = keys_ptr;
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void cvtsi_xmm0_ebx(std::uint16_t kt) {
        this->gp[ebx] = std::uint32_t(sext16(kt));
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::int32_t(this->gp[ebx]));
    }
    void mul_xmm0_ts(std::uint32_t ts) {
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(ts));
    }
    bool step_key_search_found() {
        this->gp[esi] = this->flags.plus(this->gp[esi], 4u, 4);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[7], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool step_key_search_continue() {
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, false);
        this->flags.minus(this->gp[edx], this->gp[eax], 4);
        return this->flags.sf != this->flags.of;
    }
    bool has_prev_key_index() {
        this->gp[eax] = this->gp[edx] - 1u;
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    void cvtsi_xmm3(std::uint16_t k0t) {
        this->gp[edx] = std::uint32_t(sext16(k0t));
        this->s.xmm[3] = _mm_cvtsi32_ss(this->s.xmm[3], std::int32_t(this->gp[edx]));
    }
    void scale_k0(std::uint32_t ts, std::uint16_t k0v) {
        this->gp[edx] = std::uint32_t(sext16(k0v));
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], scalar(ts));
        this->s.xmm[7] = _mm_cvtsi32_ss(this->s.xmm[7], std::int32_t(this->gp[edx]));
    }
    void cvtsi_xmm2(std::uint16_t k1t) {
        this->gp[edx] = std::uint32_t(sext16(k1t));
        this->s.xmm[2] = _mm_cvtsi32_ss(this->s.xmm[2], std::int32_t(this->gp[edx]));
    }
    void scale_k1(std::uint32_t ts, std::uint16_t k1v) {
        this->gp[eax] = std::uint32_t(sext16(k1v));
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], scalar(ts));
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], std::int32_t(this->gp[eax]));
        this->s.xmm[7] = _mm_mul_ss(this->s.xmm[7], this->s.xmm[4]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[4]);
    }
    bool is_dt_degenerate() {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[3]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        return this->flags.cf || this->flags.zf;
    }
    void compute_u_and_u2(std::uint32_t t_now) {
        this->s.xmm[1] = _mm_sub_ss(scalar(t_now), this->s.xmm[3]);
        this->s.xmm[1] = _mm_div_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[2] = this->s.xmm[0];
    }
    void mul_hermite_3(std::uint32_t c3) {
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], scalar(c3));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[1]);
    }
    bool finish_hermite_and_below_zero(std::uint32_t c2) {
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(c2));
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[0]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool compare_s_le_one(std::uint32_t one_b) {
        this->s.xmm[0] = scalar(one_b);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        return this->flags.cf || this->flags.zf;
    }

    void x87_push_f32(std::uint32_t b) {
        this->s.fp.push(ext_f32(b));
        this->s.fp.status &= ~0x200u;
    }
    void x87_sub_f32(std::uint32_t b) { this->s.fp.st(0) = physics_step_detail::sub(this->s.fp.st(0), ext_f32(b)); }
    void x87_mul_f32(std::uint32_t b) { this->s.fp.st(0) = physics_step_detail::mul(this->s.fp.st(0), ext_f32(b)); }
    void x87_add_f32(std::uint32_t b) { this->s.fp.st(0) = physics_step_detail::add(this->s.fp.st(0), ext_f32(b)); }
    std::uint32_t x87_spill_nopop() { return native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status); }
    std::uint32_t x87_spill_pop() {
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    void x87_fabs() {
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
        this->s.fp.status &= ~0x200u;
    }
    bool x87_eps_gt_top(std::uint32_t eps_b) {
        this->s.fp.push(ext_f32(eps_b));
        this->s.fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }

    bool has_free_active_slot(std::uint32_t active_n, std::uint32_t max_active) {
        this->flags.minus(active_n, max_active, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t inc_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.increment(v, 4, false);
        return this->gp[eax];
    }

    void begin_min_scan(std::uint32_t sentinel, std::uint32_t mask) {
        this->s.xmm[0] = scalar(sentinel);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->gp[ecx] = 2u;
        this->gp[eax] = this->gp[esp] + 0x5cu;
        this->gp[esi] = mask;
    }
    std::uint32_t mask_abs(std::uint32_t v) { return this->flags.logic(v & this->gp[esi], 4); }
    bool is_xmm0_gt(std::uint32_t cmpv) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(cmpv), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void set_min_idx(std::uint32_t disp) { this->gp[edx] = this->gp[ecx] + disp; }
    bool advance_min_scan(std::uint32_t limit) {
        this->gp[ecx] = this->flags.plus(this->gp[ecx], 6u, 4);
        this->gp[edi] = this->gp[ecx] - 2u;
        this->gp[eax] = this->flags.plus(this->gp[eax], 0x18u, 4);
        this->flags.minus(this->gp[edi], limit, 4);
        return this->flags.sf != this->flags.of;
    }
    bool is_cur_abs_gt_min(std::uint32_t cur_abs) {
        this->s.xmm[7] = scalar(cur_abs);
        this->flags.scalar_compare(this->s.xmm[7], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }

    std::pair<std::uint32_t, bool> advance_curve_loop(std::uint32_t cur_desc, std::uint32_t total) {
        this->gp[ebp] = this->flags.increment(this->gp[ebp], 4, false);
        this->gp[ecx] = this->flags.plus(cur_desc, 4u, 4);
        this->flags.minus(this->gp[ebp], total, 4);
        return {this->gp[ecx], this->flags.sf != this->flags.of};
    }

    bool has_active_to_quantize(std::uint32_t cnt) {
        this->flags.logic(cnt & cnt, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void begin_quantize_loop(std::uint32_t w_out, std::uint32_t qscale, std::uint32_t cnt) {
        this->gp[ecx] = w_out;
        this->s.xmm[1] = scalar(qscale);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->gp[esi] = cnt;
    }
    void scale_quant_weight(std::uint8_t ch, std::uint32_t wf) {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | ch;
        this->s.xmm[0] = _mm_mul_ss(scalar(wf), this->s.xmm[1]);
    }
    std::uint8_t clamp_quant_byte(std::uint32_t qtmp, std::uint32_t min_v, std::uint32_t max_v) {
        this->s.xmm[0] = scalar(qtmp);
        this->gp[eax] = std::uint32_t(_mm_cvttss_si32(this->s.xmm[0]));
        this->flags.minus(this->gp[eax], min_v, 4);
        if (this->flags.sf != this->flags.of) {
            this->gp[eax] = min_v;
        } else {
            this->flags.minus(this->gp[eax], max_v, 4);
            if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
                this->gp[eax] = max_v;
            }
        }
        this->gp[edx] = this->flags.plus(this->gp[edx], 4u, 4);
        return std::uint8_t(this->gp[eax] & 0xffu);
    }
    bool advance_quantize_loop() {
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, true);
        return !this->flags.zf;
    }

    void finish_early() {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::frame_bytes, 4);
        this->ret(0x110b5du, logic::ret_pop_bytes);
        this->publish(0x110b5du);
    }
    void finish_ebx_ebp() {
        this->gp[ebp] = this->pop(0x110b55u);
        this->gp[ebx] = this->pop(0x110b56u);
        finish_early();
    }
    void finish_all() {
        this->gp[esi] = this->pop(0x110b53u);
        this->gp[edi] = this->pop(0x110b54u);
        finish_ebx_ebp();
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == packet_size_read || a == local_prev_delta_reload_read || a == next_desc_read || a == quant_weights_ptr_read)
            this->gp[ecx] = value;
        else if (a == packet_block_read || a == search_block_reload_read)
            this->gp[ebx] = value;
        else if (a == loop_desc_ptr_read || a == local_desc_reload_read || a == local_active_count_read ||
                 a == next_count_read || a == quant_count_read)
            this->gp[eax] = value;
        else if (a == loop_keys_base_read)
            this->gp[edx] = value;
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::unit_speech_lipsync_eval::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x110520u, 0x110b5du, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_unit_speech_lipsync_eval_detail
