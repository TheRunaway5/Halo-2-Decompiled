#pragma once
// Boundary adapter for AI firing-position weapon range and threat LOS scoring, 268BB0.
#include "campaign/ai/native_tu15_ai_object_callbacks_score_weapon_range_and_los_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_score_weapon_range_and_los_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_sum_ss;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_ai_object_callbacks_score_weapon_range_and_los;
using Access = logic::ai_object_callbacks_score_weapon_range_and_los::Access;
using Outcome = logic::ai_object_callbacks_score_weapon_range_and_los::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_SCORE_WEAPON_RANGE_AND_LOS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_WEAPON_RANGE_AND_LOS"); return v; }
enum Branch : unsigned { no_weapon_info, empty_positions, scored_positions, branch_count };
static_assert(unsigned(Outcome::scored_positions) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks score weapon range and LOS"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x268bb5u, 0x268bc7u,
    0x268bcfu, 0x268bdau, 0x268bdeu,
    0x268beeu,
    0x268bf8u, 0x268bfeu, 0x268c10u,
    0x268c40u, 0x268c4eu, 0x268c51u, 0x268c55u,
    0x268c69u, 0x268c6cu, 0x268c7au, 0x268c7eu,
    0x268c92u, 0x268c9au, 0x268c9fu, 0x268ca5u,
    0x268cb6u,
    0x268ccdu, 0x268cd2u, 0x268cd8u, 0x268cddu,
    0x268ce5u, 0x268cecu,
    0x268d00u, 0x268d05u, 0x268d0bu,
    0x268d12u, 0x268d17u, 0x268d1du,
    0x268d22u,
    0x268d28u, 0x268d36u, 0x268d3au, 0x268d41u, 0x268d47u,
    0x268d60u, 0x268d6bu,
    0x268d79u, 0x268d7cu, 0x268d86u, 0x268d8au,
    0x268d92u, 0x268d9fu, 0x268dadu,
    0x268db5u, 0x268dbdu,
    0x268dcbu, 0x268dd4u, 0x268ddcu, 0x268de2u,
    0x268e00u, 0x268e0cu, 0x268e1bu, 0x268e23u,
    0x268e2eu, 0x268e36u,
    0x268e3au, 0x268e3du, 0x268e41u,
    0x268e4au, 0x268e4eu, 0x268e56u,
    0x268e5au, 0x268e68u, 0x268e72u, 0x268e7au,
    0x268e90u,
    0x268e9au, 0x268e9fu, 0x268ea4u, 0x268ea9u, 0x268eaeu, 0x268eb3u, 0x268eb8u, 0x268ebdu, 0x268ed1u,
    0x268edeu, 0x268ef2u, 0x268efeu,
    0x268f36u, 0x268f3cu, 0x268f42u,
    0x268f48u, 0x268f53u, 0x268f5du, 0x268f63u, 0x268f69u, 0x268f6du,
    0x268f73u, 0x268f7bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::score_ray_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child ch)
        : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return off + this->gp[esp]; }
    static __m128 from_bits(std::uint32_t b) { return _mm_set_ss(std::bit_cast<float>(b)); }
    static long double ext_bits(std::uint32_t b) { return static_cast<long double>(std::bit_cast<float>(b)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm4_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[4])); }
    std::uint32_t xmm6_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[6])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_actor_r: this->gp[ebp] = v; break;
        case Access::obj_tbl_r: this->gp[edi] = v; break;
        case Access::prim_obj_data_r: case Access::actor_tbl_r: case Access::cur_best_r: case Access::arg_arr_r:
            this->gp[ecx] = v; break;
        case Access::prim_obj_ptr_r: case Access::actor_data_r: case Access::wep_obj_data_r: case Access::item_obj_r:
            this->gp[edx] = v; break;
        case Access::prim_obj_tag_r: case Access::actor_group_r: case Access::iter_obj_data_r:
        case Access::wep_obj_ptr_r: case Access::wep_obj_tag_r: case Access::final_best_r:
            this->gp[eax] = v; break;
        case Access::iter_handle_r: this->gp[ebx] = v; break;
        case Access::iter_obj_ptr_r: case Access::iter_obj_parent_r: case Access::arg_ctx_r:
            this->gp[esi] = v; break;
        case Access::iter_obj_flag_r: case Access::item_active_r: case Access::ctx_use_range_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::combat_override_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::combat_mode_r: case Access::arg_count_r: case Access::item_obj_sector_r:
            this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        case Access::ctx_ray_cnt_r:
            this->gp[edx] = (this->gp[edx] & ~0xffffu) | (v & 0xffffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_prologue() {
        this->gp[esp] = this->flags.minus(this->gp[esp], 0x1cu, 4);
        this->push(0x268bb3u, this->gp[ebx]);
        this->push(0x268bb4u, this->gp[ebp]);
    }
    std::uint32_t call_get_primary_weapon(std::uint32_t actor_h) {
        this->push(0x268bb9u, this->gp[esi]);
        this->push(0x268bbau, this->gp[edi]);
        this->gp[eax] = actor_h;
        this->gp[esi] = this->flags.logic(this->gp[esi] ^ this->gp[esi], 4);
        this->call_routed(child, 0x268bbfu, 0x268bc4u, logic::kGetPrimaryWeaponTarget);
        return this->gp[eax];
    }
    bool cmp_neq_neg1(std::uint32_t v) { this->flags.minus(v, 0xffffffffu, 4); return !this->flags.zf; }
    std::uint32_t obj_slot_off(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[eax] = this->gp[eax] * 3u;
        return this->gp[eax] * 4u;
    }
    std::uint32_t call_get_weapon_info_primary(std::uint32_t tag) {
        this->push(0x268be0u, tag);
        this->gp[ecx] = this->gp[ebp];
        this->call_routed(child, 0x268be3u, 0x268be8u, logic::kGetWeaponRangeInfoTarget);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    bool test_and_save_best(std::uint32_t b) {
        this->flags.logic(b & b, 4);
        this->gp[ebx] = b;
        return !this->flags.zf;
    }
    std::uint32_t calc_actor_ptr(std::uint32_t adata, std::uint32_t ah) {
        this->gp[eax] = this->flags.logic(ah & 0xffffu, 4);
        this->gp[eax] = this->flags.product(this->gp[eax], 0x888u);
        this->gp[eax] = this->flags.plus(this->gp[eax], adata, 4);
        return this->gp[eax];
    }
    bool call_init_and_first_iter() {
        this->gp[ebx] = 0x14u + this->gp[esp];
        this->call_routed(child, 0x268c23u, 0x268c28u, logic::kInitUnitIterTarget);
        this->gp[edx] = this->gp[ebx];
        this->call_routed(child, 0x268c2au, 0x268c2fu, logic::kNextUnitIterTarget);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    std::uint32_t obj_slot_off_iter(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[edx] = this->gp[eax] * 3u;
        return this->gp[edx] * 4u;
    }
    bool test_u8_nz(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    std::uint32_t call_find_active_weapon() {
        this->call_routed(child, 0x268c5fu, 0x268c64u, logic::kFindActiveWeaponTarget);
        return this->gp[eax];
    }
    std::uint32_t wep_slot_off(std::uint32_t h) {
        this->gp[eax] = this->flags.logic(h & 0xffffu, 4);
        this->gp[ecx] = this->gp[eax] * 3u;
        return this->gp[ecx] * 4u;
    }
    std::uint32_t call_get_weapon_info_iter(std::uint32_t parent, std::uint32_t wtag) {
        this->flags.minus(parent, 0xffffffffu, 4);
        this->gp[ecx] = parent;
        this->push(0x268c85u, wtag);
        if (this->flags.zf) this->gp[ecx] = this->gp[ebp];
        this->call_routed(child, 0x268c89u, 0x268c8eu, logic::kGetWeaponRangeInfoTarget);
        return this->gp[eax];
    }
    bool test_eax_nz(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    bool test_ecx_nz(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    bool f32_gt(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = from_bits(a);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(b), false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool call_next_iter() {
        this->gp[edx] = 0x14u + this->gp[esp];
        this->call_routed(child, 0x268cadu, 0x268cb2u, logic::kNextUnitIterTarget);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    std::uint32_t set_ebx_best(std::uint32_t b) { this->gp[ebx] = b; return b; }
    std::uint32_t call_get_combat_status() {
        this->gp[ecx] = this->gp[ebp];
        this->call_routed(child, 0x268cc6u, 0x268ccbu, logic::kGetCombatStatusTarget);
        return this->gp[eax];
    }
    void load_xmm0(std::uint32_t v) { this->s.xmm[0] = from_bits(v); }
    void load_xmm1(std::uint32_t v) { this->s.xmm[1] = from_bits(v); }
    bool i8_gt_zero(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void sext_i8_dec(std::uint8_t v) {
        const std::uint16_t se = static_cast<std::uint16_t>(static_cast<std::int16_t>(static_cast<std::int8_t>(v)));
        this->gp[eax] = (this->gp[eax] & ~0xffffu) | se;
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
    }
    int select_combat_mode() {
        const std::int16_t ax = static_cast<std::int16_t>(this->gp[eax] & 0xffffu);
        this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(ax));
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        if (this->flags.zf) return 1;
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        if (this->flags.zf) return 2;
        return 0;
    }
    bool count_le_zero(std::uint16_t cnt) {
        this->flags.logic(cnt & cnt, 2);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }
    std::uint32_t init_pos_loop(std::uint32_t arr, std::uint32_t, std::uint32_t opt_v, std::uint32_t min_v, std::uint16_t cnt) {
        this->s.xmm[7] = _mm_xor_ps(this->s.xmm[7], this->s.xmm[7]);
        this->s.xmm[3] = from_bits(opt_v);
        this->s.xmm[2] = from_bits(min_v);
        this->gp[ecx] = this->flags.plus(arr, 0x54u, 4);
        this->gp[edi] = std::uint32_t(cnt);
        this->gp[ebp] = 2u;
        return this->gp[ecx];
    }
    bool fp_sqrt_and_cmp_max(std::uint32_t dsq, std::uint32_t imax) {
        this->s.fp.push(ext_bits(dsq)); this->s.fp.status &= ~0x200u;
        this->s.xmm[0] = from_bits(imax);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[7], false);
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::root(this->s.fp.st(0));
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t fp_spill_pop() {
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    bool scaled_max_gt_dist(std::uint32_t rsc) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], from_bits(rsc));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void div_and_mul_range_weight(std::uint32_t rw) {
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], from_bits(rw));
    }
    std::uint32_t add_xmm0_to_xmm4(std::uint32_t cur) {
        this->s.xmm[4] = ordered_sum_ss(from_bits(cur), this->s.xmm[0]);
        return xmm4_bits();
    }
    bool opt_gt_zero_and_gt_dist() {
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[7], false);
        if (this->flags.cf || this->flags.zf) return false;
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool min_le_ctx_min(std::uint32_t cmin) {
        this->flags.scalar_compare(this->s.xmm[2], from_bits(cmin), false);
        return this->flags.cf || this->flags.zf;
    }
    void compute_opt_margin(std::uint32_t lmin) {
        this->s.xmm[2] = from_bits(lmin);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[7], false);
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[3], this->s.xmm[1]);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[1] = ordered_difference_ss(this->s.xmm[1], this->s.xmm[2]);
            this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
            if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[1];
        }
    }
    bool margin_gt_slope_max(std::uint32_t smax) {
        this->flags.scalar_compare(this->s.xmm[0], from_bits(smax), false);
        this->s.xmm[1] = this->s.xmm[7];
        return !this->flags.cf && !this->flags.zf;
    }
    bool margin_gt_zero() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[7], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void scale_margin_bonus(std::uint32_t hc, std::uint32_t rw) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], from_bits(hc));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], from_bits(rw));
        this->s.xmm[1] = this->s.xmm[0];
    }
    std::uint32_t add_xmm1_to_xmm0(std::uint32_t cur) {
        this->s.xmm[0] = ordered_sum_ss(from_bits(cur), this->s.xmm[1]);
        return xmm0_bits();
    }
    bool cmp_u16_eq(std::uint16_t a, std::uint16_t b) { this->flags.minus(a, b, 2); return this->flags.zf; }
    std::uint32_t add_f32_xmm0(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = ordered_sum_ss(from_bits(a), from_bits(b));
        return xmm0_bits();
    }
    bool i16_gt_zero(std::uint16_t v) {
        this->flags.minus(v, 0u, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool prep_ray_loop(std::uint16_t rcnt, std::uint32_t mri) {
        this->flags.logic(rcnt & rcnt, 2);
        this->s.xmm[6] = from_bits(mri);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t init_ray_iter(std::uint32_t ctx, std::uint16_t rcnt) {
        this->gp[eax] = 0x290u + ctx;
        this->gp[edx] = std::uint32_t(rcnt);
        return this->gp[eax];
    }
    bool cmp_rty_eq_ebp(std::uint16_t rty) {
        this->flags.minus(rty, this->gp[ebp] & 0xffffu, 2);
        return this->flags.zf;
    }
    bool ray_proj_gt_zero(std::uint32_t px, std::uint32_t pz, std::uint32_t rox, std::uint32_t roz,
                          std::uint32_t rdz, std::uint32_t rdx, std::uint32_t py, std::uint32_t roy, std::uint32_t rdy) {
        this->s.xmm[1] = ordered_difference_ss(from_bits(px), from_bits(rox));
        this->s.xmm[5] = ordered_difference_ss(from_bits(pz), from_bits(roz));
        this->s.xmm[0] = from_bits(rdz);
        this->s.xmm[2] = from_bits(rdx);
        this->s.xmm[4] = ordered_difference_ss(from_bits(py), from_bits(roy));
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[5]);
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[2]);
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[4], from_bits(rdy));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[2]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[7], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void update_min_ray_dist_sq(std::uint32_t rdx2, std::uint32_t rdz2, std::uint32_t rdy2) {
        this->s.xmm[3] = from_bits(rdx2);
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[7], this->s.xmm[0]);
        this->s.xmm[3] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[3], this->s.xmm[2]), this->s.xmm[1]);
        this->s.xmm[1] = ordered_mul_ss(from_bits(rdz2), this->s.xmm[2]);
        this->s.xmm[0] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[2], from_bits(rdy2)), this->s.xmm[4]);
        this->s.xmm[2] = this->s.xmm[0];
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[5]);
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[0] = this->s.xmm[3];
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[2]);
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[0]);
        this->flags.scalar_compare(this->s.xmm[6], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[6] = this->s.xmm[1];
    }
    std::uint32_t advance_ray_iter() {
        this->gp[eax] = this->flags.plus(this->gp[eax], 0x1cu, 4);
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, true);
        return this->gp[eax];
    }
    void restore_opt_min(std::uint32_t ro, std::uint32_t rm) {
        this->s.xmm[3] = from_bits(ro);
        this->s.xmm[2] = from_bits(rm);
    }
    bool ray_min_sq_lt_cap(std::uint32_t rcap, std::uint32_t rpmax) {
        this->s.xmm[1] = from_bits(rcap);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[6], false);
        this->s.xmm[0] = from_bits(rpmax);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t fp_sqrt_mul_pop(std::uint32_t msq, std::uint32_t rps) {
        this->s.fp.push(ext_bits(msq)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::root(this->s.fp.st(0));
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::mul(this->s.fp.st(0), ext_bits(rps));
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    std::uint32_t add_xmm0_to_xmm1(std::uint32_t cur) {
        this->s.xmm[1] = ordered_sum_ss(from_bits(cur), this->s.xmm[0]);
        return xmm1_bits();
    }
    std::uint32_t advance_pos_loop() {
        this->gp[ecx] = this->flags.plus(this->gp[ecx], 0x78u, 4);
        this->gp[edi] = this->flags.increment(this->gp[edi], 4, true);
        return this->gp[ecx];
    }
    bool loop_done() const { return this->flags.zf; }
    void finish() {
        this->gp[edi] = this->pop(0x268f89u);
        this->gp[esi] = this->pop(0x268f8au);
        this->gp[ebp] = this->pop(0x268f8bu);
        this->gp[ebx] = this->pop(0x268f8cu);
        this->gp[esp] = this->flags.plus(this->gp[esp], 0x1cu, 4);
        this->ret(0x268f90u, 16u);
        this->publish(0x268f90u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_score_weapon_range_and_los::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x268bb0u, 0x268f90u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_ai_object_callbacks_score_weapon_range_and_los_detail
