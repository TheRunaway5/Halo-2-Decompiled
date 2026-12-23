#pragma once
// Boundary adapter for resolving position, velocity, and clamped scale for a sound emitter, 230B10.
#include "rendering/effects/native_tu15_effect_particle_frame_init_particle_emitter_sound_params_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>

namespace halo2::native_effect_particle_frame_init_particle_emitter_sound_params_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx16;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_effect_particle_frame_init_particle_emitter_sound_params;
using Access = logic::effect_particle_frame_init_particle_emitter_sound_params::Access;
using Outcome = logic::effect_particle_frame_init_particle_emitter_sound_params::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_EFFECT_PARTICLE_FRAME_INIT_PARTICLE_EMITTER_SOUND_PARAMS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_EFFECT_PARTICLE_FRAME_INIT_PARTICLE_EMITTER_SOUND_PARAMS"); return v; }
enum Branch : unsigned { marker_hit, marker_fallback, fallback_pos_only, single_node_pos, dual_node_averaged, branch_count };
static_assert(unsigned(Outcome::dual_node_averaged) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Effect particle frame init_particle_emitter_sound_params"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x230b16u, 0x230b1du, 0x230b23u, 0x230b27u, 0x230b2fu, 0x230b36u, 0x230b42u, 0x230b48u, 0x230b58u, 0x230b5cu,
    0x230b60u, 0x230b66u, 0x230b6du, 0x230b72u, 0x230b77u,
    0x230b9cu, 0x230ba3u, 0x230bacu, 0x230baeu, 0x230bb5u, 0x230bb8u,
    0x230bbdu, 0x230bc7u,
    0x230bd6u, 0x230bdfu, 0x230be8u, 0x230bebu, 0x230bf0u, 0x230bf2u, 0x230bf5u, 0x230bf8u, 0x230bfbu,
    0x230bfeu, 0x230c02u, 0x230c06u, 0x230c09u, 0x230c0du, 0x230c18u, 0x230c1fu,
    0x230c2fu, 0x230c33u, 0x230c35u, 0x230c38u, 0x230c3bu, 0x230c3eu, 0x230c41u, 0x230c48u,
    0x230c52u, 0x230c55u, 0x230c60u, 0x230c6cu,
    0x230c86u, 0x230c92u, 0x230c96u, 0x230c99u, 0x230ca1u, 0x230ca7u, 0x230cacu, 0x230cb0u,
    0x230cb6u, 0x230cbbu, 0x230cc1u, 0x230cc3u, 0x230cc9u, 0x230ccdu, 0x230cd0u,
    0x230cd5u, 0x230cefu, 0x230cfbu, 0x230cffu, 0x230d02u, 0x230d07u, 0x230d0cu, 0x230d14u,
    0x230d1au, 0x230d20u, 0x230d22u, 0x230d28u, 0x230d2cu, 0x230d32u, 0x230d36u, 0x230d39u, 0x230d3cu,
    0x230d43u, 0x230d49u, 0x230d4fu, 0x230d5du, 0x230d69u, 0x230d71u, 0x230d77u, 0x230d7du,
    0x230d8fu, 0x230d94u, 0x230d99u,
    0x230da3u, 0x230dcbu, 0x230dd1u, 0x230dd5u, 0x230dd8u, 0x230ddbu, 0x230de0u,
    0x230de8u, 0x230debu, 0x230df0u,
    0x230dfau, 0x230e07u, 0x230e0eu, 0x230e1bu, 0x230e25u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_scale_raw_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child &child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child &ch) : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::emitter_tbl_r:
        case Access::marker_x_r:
        case Access::marker_z_r:
        case Access::vel_x_r:
        case Access::vel_y_r:
        case Access::obj_loc0_r:
        case Access::n1_arr_r:
        case Access::n1_tx_reload_r:
        case Access::n1_tz_reload_r:
        case Access::n2_entry_r:
        case Access::n2_ty_reload_r:
        case Access::single_tx_r:
        case Access::arg2_one_r: this->gp[edx] = v; break;
        case Access::obj_tbl_r:
        case Access::obj_data_r:
        case Access::fb_pos_x_r:
        case Access::fb_pos_y_r: this->gp[ebx] = v; break;
        case Access::arg1_out_r: this->gp[ebp] = v; break;
        case Access::arg0_emitter_r:
        case Access::reload_emitter_r: this->gp[esi] = v; break;
        case Access::node_h_a_r:
        case Access::emitter_data_r:
        case Access::obj_ptr_r:
        case Access::marker_y_r:
        case Access::fallback_obj_h_r:
        case Access::obj_ptr_reload_r:
        case Access::obj_loc1_r:
        case Access::fb_pos_z_r:
        case Access::node_h_a_dual_r:
        case Access::n1_entry_r:
        case Access::n1_body_r:
        case Access::n1_ty_reload_r:
        case Access::n2_body_r:
        case Access::single_arr_r:
        case Access::single_body_r:
        case Access::arg2_raw_r: this->gp[eax] = v; break;
        case Access::use_marker_r:
        case Access::n1_type_r:
        case Access::n2_flag_check_r: set_low_byte(this->gp[eax], v); break;
        case Access::node_obj_h_r:
        case Access::default_vel_ptr_r:
        case Access::vel_z_r:
        case Access::arg2_zero_r:
        case Access::emitter_data_dual_r:
        case Access::n2_arr_r:
        case Access::n2_tx_reload_r:
        case Access::n2_tz_reload_r:
        case Access::single_entry_r: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}
    std::uint32_t sp_off(std::uint32_t disp) const { return this->gp[esp] + disp; }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t reg_xmm_bits(unsigned idx) const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[idx])); }
    std::uint32_t node_a_ptr() const { return this->gp[edi]; }
    std::uint32_t out_ptr() const { return this->gp[ebp]; }
    std::uint32_t eax_x4() const { return this->gp[eax] * 4u; }
    void alloc_frame() { this->gp[esp] = this->flags.minus(this->gp[esp], logic::kFrameSize, 4); }
    void push_ebx() { this->push(0x230b1cu, this->gp[ebx]); }
    void push_ebp() { this->push(0x230b26u, this->gp[ebp]); }
    void push_esi() { this->push(0x230b2eu, this->gp[esi]); }
    std::uint32_t mask_and_push_edi(std::uint32_t nh_a) {
        this->gp[eax] = this->flags.logic(nh_a & 0xffffu, 4);
        this->push(0x230b3eu, this->gp[edi]);
        this->gp[edi] = this->gp[eax] + this->gp[eax] * 4u;
        return this->gp[edi];
    }
    std::uint32_t shift_node_offset(std::uint32_t n_idx) {
        this->gp[edi] = this->flags.shift(n_idx, 5u, 4);
        return this->gp[edi];
    }
    std::uint32_t finalize_node_a_and_obj_off(std::uint32_t n_off, std::uint32_t edata, std::uint32_t obj_h) {
        this->gp[edi] = this->flags.plus(n_off, edata, 4);
        this->gp[eax] = obj_h;
        this->gp[eax] = this->flags.logic(this->gp[eax] & 0xffffu, 4);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[edi];
    }
    bool is_scale_select_3(std::uint8_t sel) {
        this->flags.minus(sel, 3u, 1);
        return this->flags.zf;
    }
    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(bits)); }
    bool test_use_marker(std::uint8_t m) {
        this->flags.logic(m & m, 1);
        return !this->flags.zf;
    }
    bool call_query_marker() {
        this->push(0x230b83u, 1u);
        this->push(0x230b85u, logic::kMarkerNameTag);
        this->push(0x230b8au, this->gp[ecx]);
        set_low_byte(this->gp[ecx], this->flags.logic((this->gp[ecx] & 0xffu) ^ (this->gp[ecx] & 0xffu), 1));
        this->gp[ebx] = this->gp[esp] + 0x40u;
        this->call_routed(child, 0x230b91u, 0x230b96u, logic::kQueryMarkerTarget);
        this->flags.minus(this->gp[eax] & 0xffffu, 1u, 2);
        return this->flags.zf;
    }
    void set_ecx_out() { this->gp[ecx] = this->gp[ebp]; }
    void set_eax_out() { this->gp[eax] = this->gp[ebp]; }
    void call_fallback_origin() {
        this->gp[esi] = this->gp[ebp];
        this->call_routed(child, 0x230bc2u, 0x230bc7u, logic::kFallbackOriginTarget);
    }
    std::uint32_t select_fallback_pos(std::uint32_t em) {
        this->gp[eax] = em + offsetof(logic::EmitterState, fallback_pos_x);
        return this->gp[eax];
    }
    bool mode_count_positive(std::uint16_t mc) {
        this->flags.minus(mc, 0u, 2);
        return !(this->flags.zf || (this->flags.sf != this->flags.of));
    }
    bool is_invalid_handle(std::uint32_t h) {
        this->flags.minus(h, logic::kInvalidHandle, 4);
        return this->flags.zf;
    }
    bool node_type_le_3(std::uint8_t nt) {
        this->flags.minus(nt, 3u, 1);
        return !(!this->flags.zf && (this->flags.sf == this->flags.of));
    }
    bool last_le_3() const { return !(!this->flags.zf && (this->flags.sf == this->flags.of)); }
    bool call_resolve_node_valid(std::uint32_t node, std::uint32_t pc, std::uint32_t next) {
        this->gp[ecx] = node;
        this->call_routed(child, pc, next, logic::kResolveNodeIdxTarget);
        this->flags.minus(this->gp[eax] & 0xffffu, 0xffffu, 2);
        return !this->flags.zf;
    }
    std::uint16_t call_resolve_node_raw(std::uint32_t node, std::uint32_t pc, std::uint32_t next) {
        this->gp[ecx] = node;
        this->call_routed(child, pc, next, logic::kResolveNodeIdxTarget);
        return static_cast<std::uint16_t>(this->gp[eax] & 0xffffu);
    }
    std::uint32_t call_resolve_node_scaled(std::uint32_t node, std::uint32_t pc, std::uint32_t next) {
        this->gp[ecx] = node;
        this->call_routed(child, pc, next, logic::kResolveNodeIdxTarget);
        this->gp[eax] = sx16(this->gp[eax] & 0xffffu);
        this->gp[edx] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[edx];
    }
    std::uint32_t shift_edx_5(std::uint32_t v) {
        this->gp[edx] = this->flags.shift(v, 5u, 4);
        return this->gp[edx];
    }
    void set_xmm01_and_add_70(std::uint32_t tz, std::uint32_t ty) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(tz));
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(ty));
        this->gp[eax] = this->flags.plus(this->gp[eax], 0x70u, 4);
    }
    std::uint32_t compute_n2_pre(std::uint32_t nh_a2) {
        this->gp[eax] = this->flags.logic(nh_a2 & 0xffffu, 4);
        this->gp[esi] = this->gp[eax] + this->gp[eax] * 4u;
        return this->gp[esi];
    }
    std::uint32_t finalize_n2_and_check_n1(std::uint32_t n2_off, std::uint32_t edata2, std::uint8_t n1_t) {
        this->gp[esi] = this->flags.shift(n2_off, 5u, 4);
        set_low_byte(this->gp[ebx], this->flags.logic((this->gp[ebx] & 0xffu) ^ (this->gp[ebx] & 0xffu), 1));
        this->gp[esi] = this->flags.plus(this->gp[esi], edata2, 4);
        this->flags.minus(n1_t, 3u, 1);
        return this->gp[esi];
    }
    std::uint32_t scale_idx_ecx(std::uint16_t idx) {
        this->gp[eax] = sx16(idx);
        this->gp[ecx] = this->gp[eax] + this->gp[eax] * 2u;
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 5u, 4);
        return this->gp[ecx];
    }
    std::uint32_t set_xmm0_and_add_70(std::uint32_t tx) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(tx));
        this->gp[eax] = this->flags.plus(this->gp[eax], 0x70u, 4);
        return this->gp[eax];
    }
    void set_bl_one() { set_low_byte(this->gp[ebx], 1u); }
    std::uint32_t scale_idx_eax(std::uint16_t idx) {
        this->gp[eax] = sx16(idx);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        this->gp[eax] = this->flags.shift(this->gp[eax], 5u, 4);
        return this->gp[eax];
    }
    void set_xmm210_and_add_70(std::uint32_t tx, std::uint32_t ty, std::uint32_t tz) {
        this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(tx));
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(ty));
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(tz));
        this->gp[eax] = this->flags.plus(this->gp[eax], 0x70u, 4);
    }
    void set_xmm012(std::uint32_t sz, std::uint32_t sy, std::uint32_t sx) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(sz));
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(sy));
        this->s.xmm[2] = _mm_set_ss(std::bit_cast<float>(sx));
    }
    bool test_bl() {
        const std::uint32_t bl = this->gp[ebx] & 0xffu;
        this->flags.logic(bl & bl, 1);
        return !this->flags.zf;
    }
    bool test_byte_al(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf;
    }
    void sse_average_nodes(std::uint32_t half, std::uint32_t ax, std::uint32_t ay, std::uint32_t az) {
        this->s.xmm[3] = _mm_set_ss(std::bit_cast<float>(half));
        this->s.xmm[2] = _mm_add_ss(this->s.xmm[2], _mm_set_ss(std::bit_cast<float>(ax)));
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], _mm_set_ss(std::bit_cast<float>(ay)));
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], _mm_set_ss(std::bit_cast<float>(az)));
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[3]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[3]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[3]);
    }
    std::uint32_t call_encode_normal() {
        this->gp[eax] = this->gp[esi] + offsetof(logic::EmitterState, normal_x);
        this->call_routed(child, 0x230bd1u, 0x230bd6u, logic::kEncodeNormalTarget);
        return this->gp[eax];
    }
    void zero_xmm0() { this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]); }
    bool compare_zero_vs_scale(std::uint32_t rscale) {
        this->s.xmm[1] = _mm_set_ss(std::bit_cast<float>(rscale));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !(this->flags.cf || this->flags.zf);
    }
    std::uint32_t select_out_vel(std::uint32_t out_now) {
        this->gp[eax] = out_now + offsetof(logic::SoundParamsOut, vel_x);
        return this->gp[eax];
    }
    void pop_edi() { this->gp[edi] = this->pop(0x230c05u); }
    void pop_esi() { this->gp[esi] = this->pop(0x230c0cu); }
    void pop_ebp_ebx() {
        this->gp[ebp] = this->pop(0x230c10u);
        this->gp[ebx] = this->pop(0x230c11u);
    }
    bool compare_scale_gt_one(std::uint32_t one) {
        this->s.xmm[0] = _mm_set_ss(std::bit_cast<float>(one));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !(this->flags.cf || this->flags.zf);
    }
    void copy_xmm0_from_xmm1() { this->s.xmm[0] = this->s.xmm[1]; }
    void finish_at(std::uint32_t ret_pc) {
        this->gp[esp] = this->flags.plus(this->gp[esp], logic::kFrameSize, 4);
        this->ret(ret_pc, 12u);
        this->publish(ret_pc);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::effect_particle_frame_init_particle_emitter_sound_params::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x230b10u, 0x230e2fu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_effect_particle_frame_init_particle_emitter_sound_params_detail
