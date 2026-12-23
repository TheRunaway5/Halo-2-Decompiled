#pragma once
// Boundary adapter for AI cover threat arc and target range scoring, 268FA0.
#include "campaign/ai/native_tu15_ai_object_callbacks_score_cover_and_threats_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_score_cover_and_threats_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_sum_ss;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_ai_object_callbacks_score_cover_and_threats;
using Access = logic::ai_object_callbacks_score_cover_and_threats::Access;
using Outcome = logic::ai_object_callbacks_score_cover_and_threats::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_SCORE_COVER_AND_THREATS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_COVER_AND_THREATS"); return v; }
enum Branch : unsigned { skipped_flag, evaluated_no_threats, evaluated_with_threats, branch_count };
static_assert(unsigned(Outcome::evaluated_with_threats) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks score cover and threats"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x268fa3u, 0x268fa9u, 0x268fadu, 0x268fc1u, 0x268fc5u,
    0x268fc9u, 0x268fceu,
    0x268fd9u, 0x268fe1u, 0x268feau,
    0x269000u, 0x269005u, 0x26900du,
    0x26901du, 0x269023u, 0x269028u, 0x26902du, 0x269035u,
    0x269045u, 0x26904eu, 0x269058u,
    0x269066u, 0x26906au, 0x269080u, 0x269087u, 0x26908cu, 0x269091u, 0x2690acu, 0x2690b1u,
    0x2690bcu, 0x2690c0u, 0x2690ccu, 0x2690d2u, 0x2690e4u,
    0x2690f2u, 0x2690f8u, 0x26910cu, 0x26911du,
    0x269128u, 0x269137u, 0x26913du, 0x269148u, 0x26914cu,
    0x269153u, 0x269157u, 0x269168u,
    0x26917fu, 0x26918bu, 0x26918fu, 0x269195u,
    0x2691a7u, 0x2691abu, 0x2691b1u,
    0x2691c0u, 0x2691c7u, 0x2691cau, 0x2691d2u, 0x2691d9u, 0x2691dcu, 0x2691e0u, 0x2691e2u,
    0x2691feu, 0x269202u, 0x26920cu, 0x269226u, 0x269236u, 0x26923bu,
    0x26924au, 0x26924fu,
    0x269255u, 0x26926bu, 0x269275u, 0x269279u,
    0x269280u, 0x269288u, 0x26928cu, 0x269290u,
    0x26929au, 0x2692a1u, 0x2692a9u,
    0x2692c1u, 0x2692cbu,
    0x2692f4u, 0x2692fau, 0x269305u,
    0x26930bu, 0x269317u, 0x26931eu, 0x26932au, 0x269331u,
    0x26933au, 0x26933eu, 0x269351u, 0x269358u,
    0x26935cu, 0x269362u, 0x269366u, 0x26936bu,
    0x269378u, 0x26938du, 0x269397u, 0x2693a1u, 0x2693afu, 0x2693b9u,
    0x2693c1u, 0x2693c9u, 0x2693d0u,
    0x2693dfu, 0x2693e9u,
    0x2693f1u, 0x2693fbu,
    0x269405u, 0x269409u,
    0x269420u, 0x26942eu, 0x269432u, 0x269437u,
    0x269441u, 0x269448u,
    0x26944du, 0x26945au, 0x269465u, 0x269472u, 0x26947eu, 0x269492u,
    0x26949au, 0x2694a2u, 0x2694a6u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::s3_loop_cnt_upd_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child ch)
        : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return off + this->gp[esp]; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    static __m128 from_bits(std::uint32_t b) { return _mm_set_ss(std::bit_cast<float>(b)); }
    static long double ext_bits(std::uint32_t b) { return static_cast<long double>(std::bit_cast<float>(b)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm2_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::actor_tbl_r: case Access::s2_prop_tbl_r: case Access::s2_squad_flags_r:
        case Access::s2_obj_tbl_r: case Access::s3_arg_arr_r: case Access::s3_ctx_sec_r: case Access::s3_item_rel_r:
            this->gp[ecx] = v; break;
        case Access::actor_data_r: case Access::s2_actor_r: case Access::s2_prop_data_r: case Access::s2_scen_r:
        case Access::s2_obj_data_r: case Access::s3_actor3_r: case Access::s3_tag_tbl_r:
            this->gp[edx] = v; break;
        case Access::arg_actor_h_r: this->gp[ebx] = v; break;
        case Access::arg_ctx_r: case Access::s2_prop_obj2_r: case Access::s2_reload_ctx_r: case Access::s3_ctx_rel_r:
            this->gp[edi] = v; break;
        case Access::ctx_skip_flag_r: case Access::ctx_use_wep_r: case Access::s3_item_act_r:
        case Access::s3_ctx_sec_en_r: case Access::s3_had_tgt_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::s1_item_act_r: case Access::s2_item_act_r:
            this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        case Access::arg_count_r: case Access::s3_thr_type2_r:
            this->gp[ebp] = (this->gp[ebp] & ~0xffffu) | (v & 0xffffu); break;
        case Access::s1_arg_arr_r: case Access::s2_prop_h_r: case Access::s2_prop_obj_r: case Access::s2_obj_ptr_r:
        case Access::s2_actor2_r: case Access::s2_arg_arr_r: case Access::s3_t1_final_r: case Access::s3_t0_final_r:
        case Access::s3_t2_final_r: case Access::s3_char_tag_r: case Access::s3_tag_ptr_r: case Access::s3_char_parent_r:
        case Access::s3_char_blk_r: case Access::s3_loop_cnt_r:
            this->gp[eax] = v; break;
        case Access::s2_squad_idx_r: case Access::s3_thr_type_r:
            this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        case Access::s2_squads_r: this->gp[esi] = v; break;
        case Access::s2_obj_team_r:
            this->gp[esi] = (this->gp[esi] & ~0xffffu) | (v & 0xffffu); break;
        case Access::s2_actor_team_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_prologue() { this->gp[esp] = this->flags.minus(this->gp[esp], 0x24u, 4); }
    void push_ebx() { this->push(0x268facu, this->gp[ebx]); }
    std::uint32_t calc_actor_and_push_edi(std::uint32_t adata, std::uint32_t ah) {
        this->gp[eax] = this->flags.logic(ah & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], 0x888u);
        this->gp[eax] = this->flags.plus(this->gp[eax], adata, 4);
        this->push(0x268fc0u, this->gp[edi]);
        return this->gp[eax];
    }
    bool test_u8_nz(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool test_u8_mask(std::uint8_t v, std::uint8_t m) { this->flags.logic(v & m, 1); return !this->flags.zf; }
    bool test_eax_nz(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    bool cmp_neq_neg1(std::uint32_t v) { this->flags.minus(v, 0xffffffffu, 4); return !this->flags.zf; }
    bool cmp_u16_neq_ffff(std::uint16_t v) { this->flags.minus(v, 0xffffu, 2); return !this->flags.zf; }
    bool flags_zf() const { return this->flags.zf; }

    void prep_sec1_and_push_ebp(std::uint8_t uw, std::uint32_t bwt) {
        this->flags.logic(uw & uw, 1);
        this->s.xmm[0] = from_bits(bwt);
        this->push(0x268fe9u, this->gp[ebp]);
    }
    bool push_esi_and_init_wt() {
        this->push(0x268fefu, this->gp[esi]);
        this->s.xmm[2] = this->s.xmm[0];
        return !this->flags.zf;
    }
    std::uint32_t call_get_weapon_info() {
        this->gp[esi] = this->gp[ebx];
        this->call_routed(child, 0x268ff7u, 0x268ffcu, logic::kGetWeaponInfoTarget);
        return this->gp[eax];
    }
    bool dist_gt_scaled_range(std::uint32_t wr1, std::uint32_t rlim, std::uint32_t cdist) {
        this->s.xmm[1] = ordered_mul_ss(from_bits(wr1), from_bits(rlim));
        this->s.xmm[3] = from_bits(cdist);
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool dist_gt_range(std::uint32_t wr2) {
        this->s.xmm[1] = this->s.xmm[3];
        this->flags.scalar_compare(this->s.xmm[1], from_bits(wr2), false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool compute_wep_weight_le_min(std::uint32_t wr3, std::uint32_t wr4, std::uint32_t rfac, std::uint32_t one, std::uint32_t mwc) {
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[1], from_bits(wr3));
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], from_bits(wr4));
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], from_bits(rfac));
        this->s.xmm[2] = ordered_mul_ss(ordered_difference_ss(from_bits(one), this->s.xmm[1]), this->s.xmm[0]);
        this->flags.scalar_compare(this->s.xmm[2], from_bits(mwc), false);
        return this->flags.cf || this->flags.zf;
    }
    void load_xmm2(std::uint32_t v) { this->s.xmm[2] = from_bits(v); }
    void load_xmm0(std::uint32_t v) { this->s.xmm[0] = from_bits(v); }
    void load_xmm1(std::uint32_t v) { this->s.xmm[1] = from_bits(v); }
    void zero_xmm0() { this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]); }
    bool wt_le_eps(std::uint32_t ew) {
        this->flags.scalar_compare(this->s.xmm[2], from_bits(ew), false);
        return this->flags.cf || this->flags.zf;
    }
    bool bp_gt_zero() {
        const std::uint16_t bp = static_cast<std::uint16_t>(this->gp[ebp]);
        this->flags.logic(bp & bp, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t init_s1_loop(std::uint32_t arr, std::uint32_t one) {
        this->s.xmm[4] = from_bits(one);
        this->s.xmm[3] = _mm_xor_ps(this->s.xmm[3], this->s.xmm[3]);
        this->gp[eax] = this->flags.plus(arr, 0x18u, 4);
        this->gp[ecx] = this->gp[ebp] & 0xffffu;
        return this->gp[eax];
    }
    bool f32_gt_load_xmm0(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = from_bits(a);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(b), false);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t s1_add_score(std::uint32_t d2, std::uint32_t sc) {
        this->s.xmm[1] = _mm_div_ss(from_bits(d2), this->s.xmm[0]);
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[4], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[3];
        this->s.xmm[0] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[0], this->s.xmm[2]), from_bits(sc));
        return xmm0_bits();
    }
    std::uint32_t advance_s1_loop() {
        this->gp[eax] = this->flags.plus(this->gp[eax], 0x78u, 4);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        return this->gp[eax];
    }
    bool loop_done() const { return this->flags.zf; }

    std::uint32_t calc_prop_ptr(std::uint32_t pdata, std::uint32_t ph) {
        this->gp[eax] = this->flags.logic(ph & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], 0x98u);
        this->gp[eax] = this->flags.plus(this->gp[eax], pdata, 4);
        this->gp[edi] = this->gp[eax];
        return this->gp[edi];
    }
    std::uint32_t calc_squad_ptr(std::uint32_t sqs, std::uint16_t sqi) {
        this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(sqi)));
        this->gp[eax] = this->flags.product(this->gp[eax], 0x7cu);
        this->gp[eax] = this->flags.plus(this->gp[eax], sqs, 4);
        return this->gp[eax];
    }
    std::uint32_t obj_slot_off(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[eax] = this->gp[eax] * 3u;
        return this->gp[eax] * 4u;
    }
    bool call_check_prop_vis(std::uint16_t, std::uint16_t) {
        this->call_routed(child, 0x26915bu, 0x269160u, logic::kCheckPropVisTarget);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    void call_get_unit_bounds(std::uint32_t pobj) {
        this->gp[esi] = 0x38u + this->gp[esp];
        this->gp[edx] = 0x40u + this->gp[esp];
        this->gp[eax] = pobj;
        this->gp[ecx] = this->gp[ebx];
        this->call_routed(child, 0x26917au, 0x26917fu, logic::kGetUnitBoundsTarget);
    }
    std::uint32_t fp_sqrt_prep_center(std::uint32_t sq, std::uint32_t pobj) {
        this->s.fp.push(ext_bits(sq)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::root(this->s.fp.st(0));
        this->gp[esi] = 0x28u + this->gp[esp];
        this->gp[eax] = pobj;
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    std::uint32_t fp_sqrt_pop(std::uint32_t sq) {
        this->s.fp.push(ext_bits(sq)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::root(this->s.fp.st(0));
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    void call_get_obj_center() { this->call_routed(child, 0x269199u, 0x26919eu, logic::kGetObjCenterTarget); }
    std::uint32_t init_s2_loop(std::uint32_t arr, std::uint32_t rmax, std::uint32_t rmin) {
        this->s.xmm[2] = from_bits(rmax);
        this->s.xmm[3] = from_bits(rmin);
        this->gp[eax] = this->flags.plus(arr, 0x14u, 4);
        this->gp[ecx] = this->gp[ebp] & 0xffffu;
        return this->gp[eax];
    }
    void fp_push_px(std::uint32_t px) {
        this->publish(0x2691c7u);
        this->s.fp.push(ext_bits(px)); this->s.fp.status &= ~0x200u;
    }
    void fp_sub_tx_and_bw(std::uint32_t bw, std::uint32_t tx) {
        this->s.xmm[4] = from_bits(bw);
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::sub(this->s.fp.st(0), ext_bits(tx));
        this->s.xmm[0] = this->s.xmm[4];
    }
    void fp_push_py(std::uint32_t py) {
        this->publish(0x2691d9u);
        this->s.fp.push(ext_bits(py)); this->s.fp.status &= ~0x200u;
    }
    void fp_sub_ty(std::uint32_t ty) {
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::sub(this->s.fp.st(0), ext_bits(ty));
    }
    void fp_push_pz(std::uint32_t pz) {
        this->publish(0x2691e0u);
        this->s.fp.push(ext_bits(pz)); this->s.fp.status &= ~0x200u;
    }
    std::uint32_t fp_sub_tz_and_hypot_keep(std::uint32_t tz) {
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::sub(this->s.fp.st(0), ext_bits(tz));
        this->publish(0x2691e6u);
        this->s.fp.push(this->s.fp.st(0)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::mul(this->s.fp.st(0), this->s.fp.st(1));
        this->publish(0x2691eau);
        this->s.fp.push(this->s.fp.st(2)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::mul(this->s.fp.st(0), this->s.fp.st(3));
        this->s.fp.st(1) = halo2::physics_world_runtime_detail::add(this->s.fp.st(1), this->s.fp.st(0)); this->s.fp.pop();
        this->publish(0x2691f0u);
        this->s.fp.push(this->s.fp.st(3)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::mul(this->s.fp.st(0), this->s.fp.st(4));
        this->s.fp.st(1) = halo2::physics_world_runtime_detail::add(this->s.fp.st(1), this->s.fp.st(0)); this->s.fp.pop();
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::root(this->s.fp.st(0));
        this->s.fp.st(3) = this->s.fp.st(0); this->s.fp.status &= ~0x200u; this->s.fp.pop();
        this->s.fp.st(0) = this->s.fp.st(0); this->s.fp.status &= ~0x200u; this->s.fp.pop();
        this->s.fp.st(0) = this->s.fp.st(0); this->s.fp.status &= ~0x200u; this->s.fp.pop();
        return native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
    }
    bool fp_cmp_rmax_gt_dist_pop(std::uint32_t rmax) {
        this->s.fp.push(ext_bits(rmax)); this->s.fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.st(0) = this->s.fp.st(0); this->s.fp.status &= ~0x200u; this->s.fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }
    bool xmm3_gt_dist(std::uint32_t d) {
        this->s.xmm[1] = from_bits(d);
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void lerp_s2_bonus(std::uint32_t one) {
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[1], this->s.xmm[2]);
        this->s.xmm[1] = _mm_div_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[0] = ordered_mul_ss(ordered_difference_ss(from_bits(one), this->s.xmm[1]), this->s.xmm[4]);
    }
    std::uint32_t add_to_xmm0(std::uint32_t sc) {
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], from_bits(sc));
        return xmm0_bits();
    }
    std::uint32_t advance_s2_loop() {
        this->gp[eax] = this->flags.plus(this->gp[eax], 0x78u, 4);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        return this->gp[eax];
    }

    void clear_ebx() { this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4); }
    bool i16_gt_ebx(std::uint16_t v) {
        this->flags.minus(v, this->gp[ebx] & 0xffffu, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool bp_gt_ebx() {
        this->flags.minus(this->gp[ebp] & 0xffffu, this->gp[ebx] & 0xffffu, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t init_s3_outer(std::uint32_t arr) {
        this->gp[edx] = this->gp[ebp] & 0xffffu;
        this->gp[ecx] = this->flags.plus(arr, 0x54u, 4);
        return this->gp[ecx];
    }
    bool test_u8_and_set_edx_pos(std::uint8_t act, std::uint32_t item) {
        this->flags.logic(act & act, 1);
        this->gp[edx] = item - 0x48u;
        return !this->flags.zf;
    }
    bool prep_s3_inner(std::uint16_t tcnt, std::uint32_t mdi) {
        this->flags.minus(tcnt, this->gp[ebx] & 0xffffu, 2);
        this->s.xmm[1] = from_bits(mdi);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t calc_thr_entry(std::uint32_t ctx) {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        const std::int16_t bx = static_cast<std::int16_t>(this->gp[ebx] & 0xffffu);
        this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(bx));
        this->gp[eax] = this->flags.product(this->gp[eax], 0x1cu);
        this->gp[ebp] = this->gp[eax] + ctx;
        return this->gp[ebp];
    }
    bool test_thr_type_0_or_1(std::uint16_t tty) {
        this->flags.logic(tty & tty, 2);
        if (this->flags.zf) return true;
        this->flags.minus(tty, 1u, 2);
        return this->flags.zf;
    }
    std::uint32_t call_classify_arc_primary(std::uint32_t entry) {
        this->gp[esi] = 0x280u + entry;
        this->push(0x2692e3u, 0u);
        this->gp[edi] = 0x28cu + entry;
        this->gp[ecx] = 0x24u + this->gp[esp];
        this->call_routed(child, 0x2692efu, 0x2692f4u, logic::kClassifyArcTarget);
        return this->gp[eax];
    }
    bool f32_gt_xmm1_xmm0(std::uint32_t md, std::uint32_t ad) {
        this->s.xmm[0] = from_bits(ad);
        this->s.xmm[1] = from_bits(md);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool test_u16_zero(std::uint16_t v) { this->flags.logic(v & v, 2); return this->flags.zf; }
    bool cmp_u16_eq1(std::uint16_t v) { this->flags.minus(v, 1u, 2); return this->flags.zf; }
    bool i16_le(std::uint16_t a, std::uint16_t b) {
        this->flags.minus(a, b, 2);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }
    std::uint32_t call_classify_arc_secondary() {
        this->push(0x269345u, 0u);
        this->gp[edi] = 0x34u + this->gp[edx];
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->call_routed(child, 0x26934cu, 0x269351u, logic::kClassifyArcTarget);
        return this->gp[eax];
    }
    void inc_ebx() { this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false); }
    bool bx_lt_i16(std::uint16_t tcnt) {
        this->flags.minus(this->gp[ebx] & 0xffffu, tcnt, 2);
        return this->flags.sf != this->flags.of;
    }
    bool i16_ge(std::uint16_t a, std::uint16_t b) {
        this->flags.minus(a, b, 2);
        return this->flags.sf == this->flags.of;
    }
    std::uint32_t add_to_xmm0_save_xmm2(std::uint32_t sc) {
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], from_bits(sc));
        this->s.xmm[2] = this->s.xmm[0];
        return xmm0_bits();
    }
    bool test_u8_and_add_xmm2(std::uint8_t ht) {
        this->flags.logic(ht & ht, 1);
        this->s.xmm[2] = ordered_sum_ss(this->s.xmm[2], this->s.xmm[0]);
        return !this->flags.zf;
    }
    std::uint32_t tag_slot_off(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }
    bool i32_gt_ebx(std::uint32_t v) {
        this->flags.minus(v, this->gp[ebx], 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool cmp_neq_ebx(std::uint32_t v) { this->flags.minus(v, this->gp[ebx], 4); return !this->flags.zf; }
    bool f32_gt_xmm0_xmm1(std::uint32_t v) {
        this->s.xmm[0] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool cmp_xmm1_gt_xmm4(std::uint32_t v) {
        this->s.xmm[4] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[4], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void set_xmm3_xmm0(std::uint32_t v) { this->s.xmm[3] = from_bits(v); this->s.xmm[0] = this->s.xmm[3]; }
    void lerp_prox_bonus(std::uint32_t one, std::uint32_t psc) {
        this->s.xmm[0] = from_bits(one);
        this->s.xmm[1] = ordered_mul_ss(ordered_difference_ss(this->s.xmm[1], this->s.xmm[4]), from_bits(psc));
        this->s.xmm[0] = ordered_mul_ss(ordered_difference_ss(this->s.xmm[0], this->s.xmm[1]), this->s.xmm[3]);
    }
    std::uint32_t add_xmm0_to_xmm2() {
        this->s.xmm[2] = ordered_sum_ss(this->s.xmm[2], this->s.xmm[0]);
        return xmm2_bits();
    }
    std::uint32_t advance_s3_outer(std::uint32_t lc) {
        this->gp[ecx] = this->flags.plus(this->gp[ecx], 0x78u, 4);
        this->gp[eax] = this->flags.increment(lc, 4, true);
        return this->gp[eax];
    }
    void finish_full() {
        this->gp[esi] = this->pop(0x2694b0u);
        this->gp[ebp] = this->pop(0x2694b1u);
        finish_early();
    }
    void finish_early() {
        this->gp[edi] = this->pop(0x2694b2u);
        this->gp[ebx] = this->pop(0x2694b3u);
        this->gp[esp] = this->flags.plus(this->gp[esp], 0x24u, 4);
        this->ret(0x2694b7u, 16u);
        this->publish(0x2694b7u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_score_cover_and_threats::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x268fa0u, 0x2694b7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_ai_object_callbacks_score_cover_and_threats_detail
