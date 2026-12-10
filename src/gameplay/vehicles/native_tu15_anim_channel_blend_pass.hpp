#pragma once
// Boundary adapter for animation channel blend pass, 288E70
// (native_tu15_anim_channel_blend_pass_systems.hpp).
// ABI: void -> RET 0 (operates on global blend context 0x510F10..0x510FA0).
// HALO2_REFERENCE_ANIM_CHANNEL_BLEND_PASS=1 restores the translated body.
// HALO2_VERIFY_ANIM_CHANNEL_BLEND_PASS=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_anim_channel_blend_pass_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_packed_sse.hpp"
#include <bit>
#include <stdexcept>
#include <utility>
#include <xmmintrin.h>

namespace halo2::native_anim_channel_blend_pass_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_anim_channel_blend_pass;
using Access = logic::anim_channel_blend_pass::Access;
using Outcome = logic::anim_channel_blend_pass::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_ANIM_CHANNEL_BLEND_PASS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_ANIM_CHANNEL_BLEND_PASS"); return v; }
enum Branch : unsigned {
    empty_nodes,
    masks_all_zero,
    blended_channels,
    branch_count,
};
static_assert(unsigned(Outcome::blended_channels) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Anim channel blend pass"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }
inline std::uint32_t sext16(std::uint16_t v) { return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(v))); }

inline constexpr std::uint32_t sites[]{
    0x288e79u, 0x288e86u, 0x288e8cu,
    0x288e90u, 0x288e96u, 0x288e9cu, 0x288ea2u,
    0x288eb2u, 0x288eb8u, 0x288ebcu, 0x288ed5u,
    0x288ee9u, 0x288eefu, 0x288f03u,
    0x288f0cu, 0x288f11u, 0x288f14u, 0x288f20u,
    0x288f2cu, 0x288f37u, 0x288f3bu,
    0x288f41u, 0x288f49u, 0x288f4fu,
    0x288f58u, 0x288f5eu,
    0x288f75u, 0x288f7fu,
    0x288fb8u, 0x288fbcu,
    0x288fbfu,
    0x288fc3u, 0x288fc8u, 0x288fcdu, 0x288fd2u,
    0x288fdbu, 0x288fe5u,

    0x288ff1u, 0x288ffbu,
    0x289010u, 0x289016u, 0x28901au, 0x289033u,
    0x289049u, 0x28904fu, 0x289063u,
    0x28906cu, 0x289071u, 0x289074u, 0x289080u,
    0x28908cu, 0x289097u,
    0x2890a1u, 0x2890a7u, 0x2890acu, 0x2890b4u,
    0x2890bcu, 0x2890c4u, 0x2890c9u, 0x2890d1u,
    0x2890d6u, 0x2890dau,
    0x2890dfu, 0x2890e7u, 0x2890ecu, 0x2890f4u, 0x2890f9u,
    0x2890feu, 0x289106u, 0x28910bu, 0x289113u, 0x289118u,
    0x28911du, 0x289122u, 0x289127u, 0x28912cu,
    0x289135u, 0x28913fu,

    0x28914bu, 0x289155u,
    0x289165u, 0x28916bu, 0x28916fu, 0x289188u,
    0x28919bu, 0x2891a1u, 0x2891b5u,
    0x2891bau, 0x2891bfu, 0x2891c2u, 0x2891cau,
    0x2891d2u, 0x2891dfu,
    0x2891e5u, 0x2891edu, 0x2891f2u, 0x2891fau,
    0x2891ffu, 0x289203u,
    0x289208u, 0x28920du, 0x289212u, 0x289217u,
    0x289220u, 0x28922au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_scale_ptr_reload_read) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t esi_val() const { return this->gp[esi]; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }
    void set_xmm0(std::uint32_t b) { this->s.xmm[0] = scalar(b); }

    void prologue(std::uint32_t bytes) {
        this->push(0x288e70u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->gp[esp] = this->flags.logic(this->gp[esp] & 0xfffffff0u, 4);
        this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4);
    }
    bool push_saved_and_cmp_gt_zero(std::uint32_t ncnt) {
        this->push(0x288e7fu, this->gp[ebx]);
        this->push(0x288e80u, this->gp[esi]);
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        this->flags.minus(ncnt, this->gp[esi], 4);
        this->push(0x288e85u, this->gp[edi]);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::pair<std::uint32_t, bool> inc_edi_and_test_byte(std::uint32_t mp, std::uint8_t mb) {
        this->gp[edi] = this->flags.increment(mp, 4, false);
        this->flags.logic(std::uint32_t(mb) & std::uint32_t(mb), 4);
        return {this->gp[edi], !this->flags.zf};
    }
    void advance_esi_skip(std::uint32_t bits) { this->gp[esi] = this->flags.plus(this->gp[esi], bits, 4); }
    std::pair<std::uint32_t, bool> compute_group_end_esi(std::uint32_t bits) {
        this->gp[eax] = this->gp[esi] + bits;
        this->flags.minus(this->gp[eax], this->gp[ecx], 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            this->gp[eax] = this->gp[ecx];
        }
        this->flags.minus(this->gp[esi], this->gp[eax], 4);
        return {this->gp[eax], this->flags.sf != this->flags.of};
    }
    bool is_low_bit_set() {
        this->flags.logic(std::uint8_t(this->gp[edx] & 0xffu) & 1u, 1);
        return !this->flags.zf;
    }
    std::uint32_t prep_node_mask_addr_esi(std::uint32_t nmask) {
        this->gp[ecx] = this->flags.logic(this->gp[esi] & 0x1fu, 4);
        this->gp[ebx] = this->flags.shift(1u, std::uint8_t(this->gp[ecx] & 0xffu), 4);
        this->gp[eax] = this->flags.right(this->gp[esi], 5u, 4, true);
        return nmask + this->gp[eax] * 4u;
    }
    bool test_mask_ebx(std::uint32_t mw) {
        this->flags.logic(mw & this->gp[ebx], 4);
        return !this->flags.zf;
    }
    bool is_mapped_nonneg_eax(std::uint16_t midx) {
        this->gp[eax] = sext16(midx);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->flags.sf == this->flags.of;
    }
    bool is_eax_lt(std::uint32_t dcnt) {
        this->flags.minus(this->gp[eax], dcnt, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t compute_xform_eax(std::uint32_t xbase, std::uint32_t shift) {
        this->gp[eax] = this->flags.shift(this->gp[eax], shift, 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], xbase, 4);
        return this->gp[eax];
    }
    void call_rot_decode(std::uint32_t fn) { this->call_routed(route, 0x288f3bu, 0x288f41u, fn); }
    void set_ebx_sample_buf(std::uint32_t buf) { this->gp[ebx] = buf; }
    void quat_dot_prep(__m128 q0, __m128 q1) {
        this->s.xmm[0] = q0;
        this->s.xmm[7] = q0;
        this->s.xmm[2] = q1;
        this->s.xmm[0] = halo2::native_packed_sse::multiply(this->s.xmm[0], this->s.xmm[2]);
        this->s.xmm[1] = _mm_movehl_ps(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[0] = halo2::native_packed_sse::add(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[1] = _mm_shuffle_ps(this->s.xmm[0], this->s.xmm[0], 85);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[1]);
    }
    void splat_weight_xmm3(std::uint32_t w_r) {
        this->s.xmm[3] = scalar(w_r);
        this->s.xmm[3] = _mm_shuffle_ps(this->s.xmm[3], this->s.xmm[3], 0);
    }
    __m128 quat_nlerp_normalize(__m128 smask) {
        this->s.xmm[0] = _mm_and_ps(this->s.xmm[0], smask);
        this->s.xmm[0] = _mm_shuffle_ps(this->s.xmm[0], this->s.xmm[0], 0);
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[2] = _mm_sub_ps(this->s.xmm[2], this->s.xmm[7]);
        this->s.xmm[2] = halo2::native_packed_sse::multiply(this->s.xmm[2], this->s.xmm[3]);
        this->s.xmm[2] = halo2::native_packed_sse::add(this->s.xmm[2], this->s.xmm[7]);
        this->s.xmm[0] = halo2::native_packed_sse::multiply(this->s.xmm[2], this->s.xmm[2]);
        this->s.xmm[7] = _mm_movehl_ps(this->s.xmm[7], this->s.xmm[0]);
        this->s.xmm[0] = halo2::native_packed_sse::add(this->s.xmm[0], this->s.xmm[7]);
        this->s.xmm[7] = _mm_shuffle_ps(this->s.xmm[0], this->s.xmm[0], 85);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[7]);
        if (!this->s.services.reciprocal_sqrt)
            throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
        const std::uint32_t est = this->s.services.reciprocal_sqrt(scalar_bits(this->s.xmm[0]));
        this->s.xmm[0] = _mm_move_ss(this->s.xmm[0], _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(est))));
        this->s.xmm[0] = _mm_shuffle_ps(this->s.xmm[0], this->s.xmm[0], 0);
        this->s.xmm[2] = halo2::native_packed_sse::multiply(this->s.xmm[2], this->s.xmm[0]);
        return this->s.xmm[2];
    }
    std::uint32_t inc_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.increment(v, 4, false);
        return this->gp[eax];
    }
    std::pair<std::uint32_t, bool> advance_rot_inner() {
        this->gp[edx] = this->flags.right(this->gp[edx], 1u, 4, true);
        this->gp[esi] = this->flags.increment(this->gp[esi], 4, false);
        this->flags.minus(this->gp[esi], this->gp[eax], 4);
        return {this->gp[edx], this->flags.sf != this->flags.of};
    }
    bool more_rot_outer() {
        this->flags.minus(this->gp[esi], this->gp[ecx], 4);
        return this->flags.sf != this->flags.of;
    }

    bool prep_pass2_and_check() {
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        this->flags.logic(this->gp[ecx] & this->gp[ecx], 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool prep_pass3_and_check() { return prep_pass2_and_check(); }
    std::pair<std::uint32_t, bool> inc_esi_and_test_byte(std::uint32_t mp, std::uint8_t mb) {
        this->gp[esi] = this->flags.increment(mp, 4, false);
        this->flags.logic(std::uint32_t(mb) & std::uint32_t(mb), 4);
        return {this->gp[esi], !this->flags.zf};
    }
    void advance_ebx_skip(std::uint32_t bits) { this->gp[ebx] = this->flags.plus(this->gp[ebx], bits, 4); }
    std::pair<std::uint32_t, bool> compute_group_end_ebx(std::uint32_t bits) {
        this->gp[eax] = this->gp[ebx] + bits;
        this->flags.minus(this->gp[eax], this->gp[ecx], 4);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            this->gp[eax] = this->gp[ecx];
        }
        this->flags.minus(this->gp[ebx], this->gp[eax], 4);
        return {this->gp[eax], this->flags.sf != this->flags.of};
    }
    std::uint32_t prep_node_mask_addr_ebx(std::uint32_t nmask) {
        this->gp[ecx] = this->flags.logic(this->gp[ebx] & 0x1fu, 4);
        this->gp[edi] = this->flags.shift(1u, std::uint8_t(this->gp[ecx] & 0xffu), 4);
        this->gp[eax] = this->flags.right(this->gp[ebx], 5u, 4, true);
        return nmask + this->gp[eax] * 4u;
    }
    bool test_mask_edi(std::uint32_t mw) {
        this->flags.logic(mw & this->gp[edi], 4);
        return !this->flags.zf;
    }
    bool is_mapped_nonneg_esi(std::uint16_t midx) {
        this->gp[esi] = sext16(midx);
        this->flags.logic(this->gp[esi] & this->gp[esi], 4);
        return this->flags.sf == this->flags.of;
    }
    bool is_esi_lt(std::uint32_t dcnt) {
        this->flags.minus(this->gp[esi], dcnt, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t compute_xform_esi(std::uint32_t xbase, std::uint32_t shift) {
        this->gp[esi] = this->flags.shift(this->gp[esi], shift, 4);
        this->gp[esi] = this->flags.plus(this->gp[esi], xbase, 4);
        return this->gp[esi];
    }
    void call_trans_decode(std::uint32_t fn) { this->call_routed(route, 0x289097u, 0x28909du, fn); }
    bool is_root_node_ebx() {
        this->flags.logic(this->gp[ebx] & this->gp[ebx], 4);
        return this->flags.zf;
    }
    void mul_root_z(std::uint32_t rzs, std::uint32_t stz) {
        this->s.xmm[0] = _mm_mul_ss(scalar(rzs), scalar(stz));
    }
    void lerp_xmm0(std::uint32_t samp, std::uint32_t dst_sub, std::uint32_t wt, std::uint32_t dst_add) {
        this->s.xmm[0] = _mm_sub_ss(scalar(samp), scalar(dst_sub));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(wt));
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], scalar(dst_add));
    }
    std::uint32_t compute_xform_eax_to_esi(std::uint32_t xbase, std::uint32_t shift) {
        this->gp[eax] = this->flags.shift(this->gp[eax], shift, 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], xbase, 4);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    void call_scale_decode(std::uint32_t fn) { this->call_routed(route, 0x2891dfu, 0x2891e5u, fn); }
    std::pair<std::uint32_t, bool> advance_ebx_inner() {
        this->gp[edx] = this->flags.right(this->gp[edx], 1u, 4, true);
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        this->flags.minus(this->gp[ebx], this->gp[eax], 4);
        return {this->gp[edx], this->flags.sf != this->flags.of};
    }
    bool more_ebx_outer() {
        this->flags.minus(this->gp[ebx], this->gp[ecx], 4);
        return this->flags.sf != this->flags.of;
    }
    void finish() {
        this->gp[edi] = this->pop(0x289236u);
        this->gp[esi] = this->pop(0x289237u);
        this->gp[ebx] = this->pop(0x289238u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0x28923bu);
        this->ret(0x28923cu, 0u);
        this->publish(0x28923cu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == node_count_read || a == rot_ctx_mask_read || a == rot_node_map_ptr_read ||
            a == rot_dst_xforms_read || a == local_ncount_rot_read ||
            a == trans_ctx_mask_read || a == trans_node_map_ptr_read || a == trans_dst_xforms_read ||
            a == local_ncount_trans_read ||
            a == scale_ctx_mask_read || a == scale_node_map_ptr_read || a == scale_dst_xforms_read ||
            a == local_ncount_scale_read)
            this->gp[ecx] = value;
        else if (a == rot_mask_ptr_read || a == rot_node_mask_ptr_read || a == local_rot_ptr_reload_read)
            this->gp[edi] = value;
        else if (a == rot_mask_byte_read || a == local_rot_byte_reload_read ||
                 a == trans_mask_byte_read || a == trans_ctx_root_read || a == local_trans_byte_reload_read ||
                 a == scale_mask_byte_read || a == local_scale_byte_reload_read)
            this->gp[edx] = value;
        else if (a == rot_ctx_map_read || a == local_rot_xform_reload1_read || a == local_rot_xform_reload2_read ||
                 a == rot_cursor_read || a == local_rot_end_reload_read ||
                 a == trans_ctx_map_read || a == trans_cursor_read || a == local_trans_end_reload_read ||
                 a == scale_ctx_map_read || a == scale_cursor_read || a == local_scale_end_reload_read)
            this->gp[eax] = value;
        else if (a == trans_mask_ptr_read || a == trans_node_mask_ptr_read || a == local_trans_ptr_reload_read ||
                 a == scale_mask_ptr_read || a == scale_node_mask_ptr_read || a == local_scale_ptr_reload_read)
            this->gp[esi] = value;
    }
    void loaded_vector(Access, std::uint32_t, __m128) {}
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::anim_channel_blend_pass::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x288e70u, 0x28923cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_anim_channel_blend_pass_detail
