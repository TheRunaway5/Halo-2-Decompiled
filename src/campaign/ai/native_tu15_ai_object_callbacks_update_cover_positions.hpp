#pragma once
// Boundary adapter for AI cover position projection and edge offset update, 268140.
#include "campaign/ai/native_tu15_ai_object_callbacks_update_cover_positions_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_update_cover_positions_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_sum_ss;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_ai_object_callbacks_update_cover_positions;
using Access = logic::ai_object_callbacks_update_cover_positions::Access;
using Outcome = logic::ai_object_callbacks_update_cover_positions::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_UPDATE_COVER_POSITIONS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_UPDATE_COVER_POSITIONS"); return v; }
enum Branch : unsigned { disabled_or_empty, processed_positions, branch_count };
static_assert(unsigned(Outcome::processed_positions) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks update cover positions"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x268140u, 0x268144u, 0x268152u, 0x268162u, 0x26816eu,
    0x268172u, 0x26817du, 0x268180u, 0x26818au,
    0x268194u, 0x268199u, 0x2681a7u,
    0x2681b5u, 0x2681bdu, 0x2681c2u, 0x2681d0u,
    0x2681d6u, 0x2681e6u,
    0x2681ecu, 0x2681fbu,
    0x26820eu, 0x26821au, 0x268229u, 0x268231u,
    0x26823cu, 0x268262u,
    0x26838au, 0x26838eu,
    0x268399u, 0x26839du, 0x2683a5u,
    0x2683afu, 0x2683b1u, 0x2683b5u, 0x2683b8u, 0x2683bbu,
    0x2683c1u, 0x2683c5u, 0x2683cfu, 0x2683d3u, 0x2683d9u,
    0x2683e2u, 0x268421u,
    0x2683eeu, 0x2683ffu, 0x268402u, 0x268415u, 0x268418u,
    0x26826eu, 0x268272u, 0x268277u, 0x268283u,
    0x268287u, 0x26828eu, 0x268290u, 0x268294u, 0x268297u, 0x26829bu,
    0x26829eu, 0x2682a5u, 0x2682a7u, 0x2682abu, 0x2682aeu, 0x2682b2u,
    0x2682b5u,
    0x2682c0u, 0x2682c4u, 0x2682d2u,
    0x2682f0u, 0x2682f8u, 0x2682feu, 0x268307u, 0x26830du, 0x268322u, 0x268330u,
    0x268342u, 0x268348u, 0x26834eu,
    0x268361u, 0x268379u, 0x26837fu,
    0x268429u, 0x268441u, 0x268447u,
    0x26844du,
    0x268453u, 0x268456u,
    0x268467u, 0x26846fu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::loop_cnt_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child ch)
        : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return off + this->gp[esp]; }
    std::uint32_t ebp_val() const { return this->gp[ebp]; }
    static __m128 from_bits(std::uint32_t b) { return _mm_set_ss(std::bit_cast<float>(b)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm2_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])); }
    std::uint32_t xmm3_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[3])); }
    std::uint32_t xmm4_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[4])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_ctx_init_r: case Access::bsp_ptr_r: case Access::obj_sector_r:
        case Access::ray_edge_idx_r: case Access::static_ctx_r: case Access::static_arr_r:
        case Access::apply_obj_r: case Access::loop_cnt_r:
            this->gp[eax] = v; break;
        case Access::ctx_enabled_r: case Access::bsp_nav_cnt_r: case Access::nav_edges_ptr_r:
        case Access::item_obj_reload_r: case Access::st_nz_r: case Access::pos_x_r:
        case Access::pos_y_r: case Access::pos_z_r: case Access::nrm_x_r: case Access::nrm_y_r:
        case Access::nrm_z_r: case Access::peek_ctx_r:
            if (a == Access::ctx_enabled_r) this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu);
            else this->gp[ecx] = v;
            break;
        case Access::arg_count_r: case Access::st_obj_tag1_r: case Access::st_obj_tag2_r: case Access::apply_obj_tag_r:
            this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        case Access::arg_arr_r: this->gp[ebp] = v; break;
        case Access::item_active_r: case Access::ray_hit_flag_r: case Access::proj_clamp_kind_r: case Access::st_kind_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::item_obj_r: case Access::st_obj_reload_r: this->gp[edx] = v; break;
        case Access::bsp_nav_ptr_r: this->gp[edi] = v; break;
        case Access::item_static_idx_r:
            this->gp[ecx] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(v))); break;
        case Access::st_nx_r: case Access::st_ny_r: this->gp[esi] = v; break;
        case Access::ctx_allow_peek_r:
            this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        case Access::ctx_mode_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool enter_and_check_enabled(std::uint8_t en) {
        this->gp[esp] = this->flags.minus(this->gp[esp], 0x54u, 4);
        this->flags.logic(en & en, 1);
        return !this->flags.zf;
    }
    bool count_le_zero(std::uint16_t cnt) {
        this->flags.logic(cnt & cnt, 2);
        return this->flags.zf || (this->flags.sf != this->flags.of);
    }
    void push_ebx_ebp() {
        this->push(0x268160u, this->gp[ebx]);
        this->push(0x268161u, this->gp[ebp]);
    }
    std::uint32_t init_loop_regs(std::uint32_t arr, std::uint16_t cnt) {
        this->gp[ecx] = std::uint32_t(cnt);
        this->push(0x268169u, this->gp[esi]);
        this->push(0x26816au, this->gp[edi]);
        this->gp[ebp] = this->flags.plus(arr, 0x44u, 4);
        return this->gp[ebp];
    }
    bool test_u8_nz(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool test_u8_mask(std::uint8_t v, std::uint8_t m) { this->flags.logic(v & m, 1); return !this->flags.zf; }
    bool test_i32_gt_zero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool test_edi_nz(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    bool test_eax_nz(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }

    void ray_prep_x(std::uint32_t rsc, std::uint32_t dx, std::uint32_t) {
        this->s.xmm[0] = from_bits(rsc);
        this->s.xmm[1] = from_bits(dx);
        this->push(0x2681c5u, 0u);
        this->push(0x2681c7u, 0x3eb33333u);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
    }
    void ray_prep_y(std::uint32_t dy) {
        this->s.xmm[1] = from_bits(dy);
        this->gp[ecx] = 0x3cu + this->gp[esp];
        this->push(0x2681dfu, this->gp[ecx]);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->push(0x2681e4u, 0xffffffffu);
    }
    void ray_prep_z(std::uint32_t dz, std::uint32_t obj, std::uint32_t nptr) {
        this->s.xmm[1] = from_bits(dz);
        this->push(0x2681f1u, obj);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->push(0x2681f6u, nptr);
        this->gp[esi] = 0x58u + this->gp[esp];
    }
    bool call_nav_raycast() {
        this->call_routed(child, 0x268201u, 0x268206u, logic::kNavRaycastTarget);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool cmp_eax_neq_ffff(std::uint32_t v) { this->flags.minus(v, 0xffffu, 4); return !this->flags.zf; }
    std::uint32_t shift_edge_idx(std::uint32_t eidx) {
        this->gp[edx] = this->flags.shift(eidx, 4u, 4);
        return this->gp[edx];
    }
    bool call_project_to_nav_edge(std::uint32_t obj, std::uint32_t nptr) {
        this->gp[edx] = 0x70u + this->gp[esp]; this->push(0x268243u, this->gp[edx]);
        this->gp[edx] = 0x14u + this->gp[esp]; this->push(0x268248u, this->gp[edx]);
        this->gp[edx] = 0x30u + this->gp[esp]; this->push(0x26824du, this->gp[edx]);
        this->gp[edx] = 0x40u + this->gp[esp]; this->push(0x268252u, this->gp[edx]);
        this->push(0x268253u, obj);
        this->push(0x268254u, nptr);
        this->call_routed(child, 0x268255u, 0x26825au, logic::kProjectToNavEdgeTarget);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }

    std::uint32_t calc_static_entry(std::uint32_t sarr, std::uint16_t, std::uint32_t sdz, std::uint32_t sdx) {
        this->s.xmm[0] = from_bits(sdz);
        this->gp[ecx] = this->flags.product(this->gp[ecx], 0x70u);
        this->s.xmm[1] = from_bits(sdx);
        this->gp[eax] = this->flags.plus(sarr, this->gp[ecx], 4);
        return this->gp[eax];
    }
    std::uint32_t set_ecx_off(std::uint32_t base, std::uint32_t off) {
        this->gp[ecx] = off + base;
        return this->gp[ecx];
    }
    void mul_xmm1_nx(std::uint32_t nx) { this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], from_bits(nx)); }
    void mul_add_xmm0_nz(std::uint32_t nz) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], from_bits(nz));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[1]);
    }
    bool static_dot_le_min(std::uint32_t ny, std::uint32_t sdy, std::uint32_t dmin) {
        this->s.xmm[1] = ordered_mul_ss(from_bits(ny), from_bits(sdy));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(dmin), false);
        return this->flags.cf || this->flags.zf;
    }
    bool call_get_static_pos(std::uint16_t) {
        this->gp[ebx] = 0x28u + this->gp[esp];
        this->call_routed(child, 0x2683f6u, 0x2683fbu, logic::kGetStaticPosTarget);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool call_get_static_facing(std::uint16_t) {
        this->gp[edi] = 0x10u + this->gp[esp];
        this->gp[ebx] = this->gp[edi];
        this->call_routed(child, 0x26840cu, 0x268411u, logic::kGetStaticFacingTarget);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }

    std::uint16_t prep_commit_cover(std::uint8_t kfl2, std::uint32_t cur_sc, std::uint32_t sbon, std::uint8_t ck) {
        this->flags.logic(kfl2 & 0x80u, 1);
        this->s.xmm[0] = ordered_sum_ss(from_bits(cur_sc), from_bits(sbon));
        const std::uint16_t se = static_cast<std::uint16_t>(static_cast<std::int16_t>(static_cast<std::int8_t>(ck)));
        this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | se;
        return se;
    }
    std::uint32_t set_edx_off(std::uint32_t base, std::uint32_t off) { this->gp[edx] = off + base; return this->gp[edx]; }
    bool flags_nz_bit7() const { return !this->flags.zf; }
    bool mode_is_0_or_3(std::uint16_t md) {
        this->flags.logic(md & md, 2);
        if (this->flags.zf) return true;
        this->flags.minus(md, 3u, 2);
        return this->flags.zf;
    }
    bool al_is_1_or_2() {
        const std::uint8_t al = static_cast<std::uint8_t>(this->gp[eax]);
        this->flags.minus(al, 1u, 1);
        if (this->flags.zf) return true;
        this->flags.minus(al, 2u, 1);
        return this->flags.zf;
    }
    bool compute_pullback_and_dec1(std::uint32_t pb, std::uint32_t pnx, std::uint32_t pny,
                                   std::uint32_t ppx, std::uint32_t pnz, std::uint32_t ppy, std::uint32_t ppz) {
        this->s.xmm[5] = from_bits(pb);
        this->s.xmm[1] = from_bits(pnx);
        this->s.xmm[4] = from_bits(pny);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[2] = from_bits(ppx);
        this->s.xmm[6] = from_bits(pnz);
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[0], this->s.xmm[4]);
        this->s.xmm[3] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[5]);
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[2], this->s.xmm[3]);
        this->s.xmm[3] = from_bits(ppy);
        this->s.xmm[4] = ordered_mul_ss(this->s.xmm[4], this->s.xmm[5]);
        this->s.xmm[3] = ordered_difference_ss(this->s.xmm[3], this->s.xmm[4]);
        this->s.xmm[4] = from_bits(ppz);
        const std::int8_t al = static_cast<std::int8_t>(this->gp[eax] & 0xffu);
        this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(al));
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        this->s.xmm[6] = ordered_mul_ss(this->s.xmm[6], this->s.xmm[5]);
        this->s.xmm[4] = ordered_difference_ss(this->s.xmm[4], this->s.xmm[6]);
        return this->flags.zf;
    }
    bool dec2_is_zero() {
        this->gp[eax] = this->flags.increment(this->gp[eax], 4, true);
        return this->flags.zf;
    }
    void apply_lateral_add(std::uint32_t ls) {
        this->s.xmm[5] = from_bits(ls);
        this->s.xmm[0] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[0], this->s.xmm[5]), this->s.xmm[2]);
        this->s.xmm[1] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[1], this->s.xmm[5]), this->s.xmm[3]);
    }
    void apply_lateral_sub(std::uint32_t ls) {
        this->s.xmm[5] = from_bits(ls);
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[5]);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[5]);
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[3] = ordered_difference_ss(this->s.xmm[3], this->s.xmm[1]);
    }
    void call_apply_cover_offset(std::uint16_t, std::uint32_t item) {
        this->gp[edx] = 0x1cu + this->gp[esp];
        this->gp[edi] = item - 0x38u;
        this->push(0x268461u, this->gp[edx]);
        this->call_routed(child, 0x268462u, 0x268467u, logic::kApplyCoverOffsetTarget);
    }
    std::uint32_t advance_loop(std::uint32_t lc) {
        this->gp[ebp] = this->flags.plus(this->gp[ebp], 0x78u, 4);
        this->gp[eax] = this->flags.increment(lc, 4, true);
        return this->gp[eax];
    }
    bool loop_done() const { return this->flags.zf; }
    void finish_loop() {
        this->gp[edi] = this->pop(0x268479u);
        this->gp[esi] = this->pop(0x26847au);
        this->gp[ebp] = this->pop(0x26847bu);
        this->gp[ebx] = this->pop(0x26847cu);
        finish_early();
    }
    void finish_early() {
        this->gp[esp] = this->flags.plus(this->gp[esp], 0x54u, 4);
        this->ret(0x268480u, 16u);
        this->publish(0x268480u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_update_cover_positions::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x268140u, 0x268480u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_ai_object_callbacks_update_cover_positions_detail
