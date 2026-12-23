#pragma once
// Boundary adapter for campaign environment planar fog selection, 1329B0.
#include "campaign/native_tu15_campaign_environment_select_planar_fog_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_environment_select_planar_fog_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_campaign_environment_select_planar_fog;
using Access = logic::campaign_environment_select_planar_fog::Access;
using Outcome = logic::campaign_environment_select_planar_fog::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_SELECT_PLANAR_FOG"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_SELECT_PLANAR_FOG"); return v; }
enum Branch : unsigned { no_planar_fog, planar_from_plane_palette, planar_from_cluster_volume, planar_with_override_blend, branch_count };
static_assert(unsigned(Outcome::planar_with_override_blend) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment select planar fog"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1329b1u, 0x1329bdu, 0x1329c2u, 0x1329c5u, 0x1329cau, 0x1329d8u, 0x1329dau, 0x1329ddu,
    0x1329e0u, 0x1329e3u, 0x1329e6u, 0x1329ebu, 0x1329f0u, 0x1329f5u, 0x1329feu, 0x132a03u,
    0x132a0eu, 0x132a13u, 0x132a19u, 0x132a25u, 0x132a2bu, 0x132a2eu, 0x132a3cu, 0x132a4du,
    0x132a59u, 0x132a6au, 0x132a70u, 0x132a74u, 0x132a76u, 0x132a79u, 0x132a7cu, 0x132a7fu,
    0x132a82u, 0x132a87u, 0x132a8au, 0x132a92u, 0x132ab9u, 0x132abcu, 0x132ac9u, 0x132ad9u,
    0x132addu, 0x132ae1u, 0x132ae5u, 0x132aedu, 0x132af5u, 0x132afau, 0x132affu, 0x132b04u,
    0x132b0du, 0x132b12u, 0x132b1au, 0x132b24u, 0x132b29u, 0x132b3au, 0x132b46u, 0x132b4cu,
    0x132b57u, 0x132b5fu, 0x132b61u, 0x132b64u, 0x132b67u, 0x132b6au, 0x132b6du, 0x132b70u,
    0x132b76u, 0x132b79u, 0x132b7fu, 0x132b82u, 0x132b88u, 0x132b8bu, 0x132b91u, 0x132b94u,
    0x132b9au, 0x132ba0u, 0x132ba5u, 0x132bb7u, 0x132bc1u, 0x132bc5u, 0x132bc7u, 0x132bcfu,
    0x132bd6u, 0x132bd8u, 0x132bdbu, 0x132bdeu, 0x132be1u, 0x132be8u, 0x132bf0u, 0x132bf8u,
    0x132bffu, 0x132c04u, 0x132c0au, 0x132c11u, 0x132c1cu, 0x132c29u, 0x132c31u, 0x132c3du,
    0x132c45u, 0x132c4du, 0x132c55u, 0x132c61u, 0x132c69u, 0x132c71u, 0x132c79u, 0x132c85u,
    0x132c8du, 0x132c95u, 0x132c9du, 0x132ca9u, 0x132cb1u, 0x132cb9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::has_plane_ov_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t fog_ptr() const { return this->gp[esi]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::bsp_ptr_1_r: case Access::bsp_ptr_2_r: case Access::scen_ptr_r:
        case Access::pal_tag_handle_r: case Access::atm_tag_handle_r:
        case Access::tag_col2_r: case Access::tag_start_r: case Access::tag_end_r:
        case Access::tag_dens_r: case Access::tag_tlo_r: case Access::tag_thi_r:
        case Access::arg_fwd2_r: case Access::fwd2_z_r:
            this->gp[ecx] = v; break;
        case Access::cluster_planar_idx_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::arg_fwd_r: case Access::fwd_z_r: case Access::bsp_planar_tbl_r:
        case Access::pal_p3_r: case Access::tag_table_ptr_r: case Access::fwd2_x_r: case Access::fwd2_y_r:
            this->gp[edx] = v; break;
        case Access::local_inside_copy_r: case Access::has_plane_check_r:
            this->gp[edx] = (this->gp[edx] & ~0xffu) | (v & 0xffu); break;
        case Access::fwd_x_r: case Access::fwd_y_r: case Access::scen_pal_base_r:
        case Access::pal_p0_r: case Access::pal_p1_r: case Access::pal_p2_r:
            this->gp[ebx] = v; break;
        case Access::tag_flags_r:
            this->gp[ebx] = (this->gp[ebx] & ~0xffffu) | (v & 0xffffu); break;
        case Access::local_under_check_r:
            this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (v & 0xffu); break;
        case Access::arg_pos_r: case Access::tag_col0_r: case Access::tag_col1_r:
            this->gp[ebp] = v; break;
        case Access::tag_def_ptr_r:
            this->gp[eax] = v; break;
        case Access::cluster_atm_idx_r: case Access::local_ret_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_push_ecx() { this->push(0x1329b0u, this->gp[ecx]); }
    std::uint32_t mul_cluster_stride() { this->gp[eax] = this->flags.product(this->gp[eax], 0xb0u); return this->gp[eax]; }
    void push_ebx() { this->push(0x1329c1u, this->gp[ebx]); }
    void push_ebp() { this->push(0x1329c4u, this->gp[ebp]); }
    void push_edi() { this->push(0x1329c9u, this->gp[edi]); }
    std::uint32_t add_cluster_base(std::uint32_t off, std::uint32_t base) {
        this->gp[eax] = this->flags.plus(off, base, 4);
        return this->gp[eax];
    }
    std::uint32_t set_edi_ecx_plane(std::uint32_t fog) {
        this->gp[edi] = 0xf4u + fog;
        this->gp[ecx] = this->gp[edi];
        return this->gp[edi];
    }
    std::uint32_t dot_plane_and_zero_xmm1(std::uint32_t pnz, std::uint32_t posz, std::uint32_t pny,
                                          std::uint32_t posy, std::uint32_t posx, std::uint32_t pnx) {
        this->s.xmm[0] = ordered_mul_ss(from_bits(pnz), from_bits(posz));
        this->s.xmm[1] = ordered_mul_ss(from_bits(pny), from_bits(posy));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[1] = ordered_mul_ss(from_bits(posx), from_bits(pnx));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        return xmm0_bits();
    }
    bool cmp_idx_not_ff(std::uint8_t idx) {
        this->flags.minus(idx, 0xffu, 1);
        return !this->flags.zf;
    }
    void set_bl_one() { this->gp[ebx] = (this->gp[ebx] & ~0xffu) | 1u; }
    std::uint32_t sign_extend_idx(std::uint8_t idx) {
        this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int8_t>(idx)));
        return this->gp[eax];
    }
    std::uint32_t test_scen_and_plane_entry(std::uint32_t scen, std::uint32_t ptbl, std::uint32_t sx) {
        this->flags.logic(scen & scen, 4);
        this->gp[eax] = sx + sx * 2u;
        this->gp[edx] = ptbl + this->gp[eax] * 8u;
        return this->gp[edx];
    }
    std::uint32_t sign_extend_pal_idx(std::uint16_t v) {
        this->gp[eax] = static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(v)));
        return this->gp[eax];
    }
    bool pal_idx_nonneg(std::uint32_t idx) {
        this->flags.logic(idx & idx, 4);
        return this->flags.sf == this->flags.of;
    }
    bool pal_idx_in_range(std::uint32_t idx, std::uint32_t cnt) {
        this->flags.minus(idx, cnt, 4);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t compute_pal_ptr(std::uint32_t idx, std::uint32_t base) {
        this->gp[eax] = this->flags.shift(idx, 4u, 4);
        this->gp[eax] = this->flags.plus(this->gp[eax], base, 4);
        return this->gp[eax];
    }
    std::uint32_t advance_pentry(std::uint32_t pentry) {
        this->gp[edx] = this->flags.plus(pentry, 4u, 4);
        return this->gp[edx];
    }
    void set_eax_edi(std::uint32_t p) { this->gp[eax] = p; }
    bool check_atm_idx(std::uint8_t aidx) {
        this->flags.minus(aidx, 0xffu, 1);
        if (this->flags.zf) return false;
        this->flags.logic(aidx & aidx, 1);
        return !this->flags.sf;
    }
    std::uint32_t call_resolve_palette(std::uint8_t aidx) {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | aidx;
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & 0x7fu, 4);
        this->call_routed(route, 0x132aacu, 0x132ab1u, logic::kResolveFogPaletteTarget);
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return this->gp[eax];
    }
    bool tag_not_invalid(std::uint32_t th) {
        this->flags.minus(th, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    std::uint32_t compute_tag_off(std::uint32_t th) {
        this->gp[eax] = this->flags.logic(th & 0xffffu, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }
    bool test_dl_nonzero(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool test_dl_zero(std::uint8_t v) { this->flags.logic(v & v, 1); return this->flags.zf; }
    bool is_below_plane(std::uint32_t pnz, std::uint32_t pz, std::uint32_t pny, std::uint32_t py,
                        std::uint32_t px, std::uint32_t pnx, std::uint32_t pd) {
        this->s.xmm[0] = ordered_mul_ss(from_bits(pnz), from_bits(pz));
        this->s.xmm[2] = ordered_mul_ss(from_bits(pny), from_bits(py));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[2]);
        this->s.xmm[2] = ordered_mul_ss(from_bits(px), from_bits(pnx));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[2]);
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[0], from_bits(pd));
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool flag_bit4_set(std::uint16_t f) { this->flags.logic((f & 0xffu) & 0x10u, 1); return !this->flags.zf; }
    bool flag_bit5_set(std::uint16_t f) { this->flags.logic((f & 0xffu) & 0x20u, 1); return !this->flags.zf; }
    bool is_zero_bl(std::uint8_t v) { this->flags.logic(v & v, 1); return this->flags.zf; }
    std::uint32_t init_min_op_and_col_src(std::uint32_t min_op, std::uint32_t tdef) {
        this->s.xmm[0] = from_bits(min_op);
        this->gp[ecx] = 0x24u + tdef;
        return this->gp[ecx];
    }
    std::uint32_t set_ebx_col_dst(std::uint32_t fog) { this->gp[ebx] = 0xa0u + fog; return this->gp[ebx]; }
    bool cmp_min_op_le(std::uint32_t op0) {
        this->flags.scalar_compare(this->s.xmm[0], from_bits(op0), false);
        return this->flags.cf || this->flags.zf;
    }
    void clamp_op_one(std::uint32_t op1, std::uint32_t one) {
        this->s.xmm[2] = from_bits(op1);
        this->s.xmm[0] = from_bits(one);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[0], false);
        if (this->flags.cf || this->flags.zf) this->s.xmm[0] = this->s.xmm[2];
    }
    bool cmp_ps_gt_pe(std::uint32_t ps, std::uint32_t pe) {
        this->s.xmm[0] = from_bits(ps);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(pe), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void set_xmm0(std::uint32_t v) { this->s.xmm[0] = from_bits(v); }
    bool cmp_gt_f32(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = from_bits(a);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(b), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void cmp_blend_gt_zero(std::uint32_t b) {
        this->s.xmm[0] = from_bits(b);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
    }
    bool pop_saved_and_check_blend(std::uint8_t) {
        this->gp[edi] = this->pop(0x132c20u);
        this->gp[ebp] = this->pop(0x132c21u);
        this->gp[ebx] = this->pop(0x132c22u);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t lerp_xmm0(std::uint32_t ov, std::uint32_t cur1, std::uint32_t cur2) {
        this->s.xmm[1] = ordered_difference_ss(from_bits(ov), from_bits(cur1));
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], from_bits(cur2));
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    void finish() {
        this->gp[ecx] = this->pop(0x132cc0u);
        this->ret(0x132cc1u, 8u);
        this->publish(0x132cc1u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_select_planar_fog::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1329b0u, 0x132cc1u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_campaign_environment_select_planar_fog_detail
