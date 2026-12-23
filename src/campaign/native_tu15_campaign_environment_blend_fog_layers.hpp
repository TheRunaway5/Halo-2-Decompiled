#pragma once
// Boundary adapter for campaign environment planar/patchy/sky fog layer blend, 1330E0.
#include "campaign/native_tu15_campaign_environment_blend_fog_layers_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_environment_blend_fog_layers_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_campaign_environment_blend_fog_layers;
using Access = logic::campaign_environment_blend_fog_layers::Access;
using Outcome = logic::campaign_environment_blend_fog_layers::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_BLEND_FOG_LAYERS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_BLEND_FOG_LAYERS"); return v; }
enum Branch : unsigned { no_planar_sky_only, planar_inside_blended, planar_outside_blended, planar_outside_occluded, branch_count };
static_assert(unsigned(Outcome::planar_outside_occluded) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment blend fog layers"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1330e0u, 0x1330eeu, 0x1330f6u, 0x1330feu,
    0x133113u, 0x13311bu, 0x133123u,
    0x133130u, 0x133138u, 0x13313du, 0x133145u, 0x13314eu, 0x133156u, 0x13315eu, 0x133166u,
    0x13316eu, 0x133199u, 0x1331a0u, 0x1331adu, 0x1331b5u, 0x1331bcu, 0x1331c4u, 0x1331d7u,
    0x1331e1u, 0x1331e6u, 0x1331f6u, 0x1331feu, 0x133206u,
    0x13320eu, 0x13321du, 0x13322bu, 0x13322fu, 0x13323au,
    0x13323du, 0x133248u, 0x133258u,
    0x13328bu, 0x13328fu, 0x133298u, 0x13329du,
    0x1332a2u, 0x1332a7u, 0x1332b0u, 0x1332b5u,
    0x1332bau, 0x1332bfu, 0x1332c8u, 0x1332cdu,
    0x1332d2u, 0x1332d7u, 0x1332e0u, 0x1332e5u,
    0x1332eau, 0x1332efu, 0x1332fbu, 0x133303u,
    0x13330bu, 0x133310u, 0x13331cu, 0x133324u,
    0x13332cu, 0x133331u, 0x133339u, 0x133341u, 0x133349u,
    0x133351u, 0x133356u, 0x133362u, 0x13336au,
    0x133372u, 0x133377u, 0x133383u, 0x13338bu,
    0x133393u, 0x133398u, 0x1333a4u, 0x1333acu,
    0x1333b6u, 0x1333b9u,
    0x1333bcu, 0x1333c4u, 0x1333ccu, 0x1333d4u, 0x1333dcu,
    0x1333e6u, 0x1333eeu, 0x1333f6u, 0x1333feu,
    0x133406u, 0x13341bu, 0x13342du, 0x13343au, 0x133442u, 0x13344cu,
    0x133456u, 0x133460u, 0x133486u, 0x133498u,
    0x1334a2u,
    0x1334aau, 0x1334b2u, 0x1334cfu,
    0x1334e0u, 0x1334ebu,
    0x133517u, 0x133523u,
    0x133549u, 0x13354eu, 0x133553u, 0x133579u,
    0x13357eu, 0x13358au, 0x1335a9u,
    0x1335b1u, 0x1335fbu, 0x133603u,
    0x13360fu, 0x13361au,
    0x13362au, 0x133645u,
    0x13364au, 0x133665u,
    0x13366au, 0x133685u,
    0x13368au, 0x1336aeu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_d_final_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t fog_ptr() const { return this->gp[esi]; }
    std::uint32_t pos_ptr() const { return this->gp[eax]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm2_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])); }
    std::uint32_t xmm3_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[3])); }
    std::uint32_t xmm4_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[4])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_cluster_r: case Access::tag_table_r: case Access::patchy_ov_cnt_r:
            this->gp[ecx] = v; break;
        case Access::planar_tag_call_r:
            this->gp[edi] = v; break;
        case Access::planar_tag_ov_r: case Access::tag_def_r: case Access::patchy_ov_ptr_r:
            this->gp[eax] = v; break;
        case Access::planar_ov_flag_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::ov_patchy_tag_r:
            this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool init_and_check_planar(std::uint32_t pd, std::uint32_t eps, std::uint32_t mth, std::uint32_t one) {
        this->s.xmm[1] = from_bits(pd);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        this->s.xmm[6] = from_bits(eps);
        this->s.xmm[7] = from_bits(mth);
        this->s.xmm[3] = from_bits(one);
        return !this->flags.cf && !this->flags.zf;
    }
    bool is_inside_cl() {
        const std::uint8_t cl = static_cast<std::uint8_t>(this->gp[ecx] & 0xffu);
        this->flags.logic(cl & cl, 1);
        return !this->flags.zf;
    }
    std::uint32_t neg_f32_xmm1(std::uint32_t pe) {
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[0], from_bits(pe));
        return xmm1_bits();
    }
    std::uint32_t compute_signed_dist(std::uint32_t pnz, std::uint32_t pz, std::uint32_t pny, std::uint32_t py,
                                      std::uint32_t pnx, std::uint32_t px, std::uint32_t pld) {
        this->s.xmm[1] = ordered_mul_ss(from_bits(pnz), from_bits(pz));
        this->s.xmm[2] = ordered_mul_ss(from_bits(pny), from_bits(py));
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[2]);
        this->s.xmm[2] = ordered_mul_ss(from_bits(pnx), from_bits(px));
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[2]);
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[1], from_bits(pld));
        return xmm1_bits();
    }
    void compute_depth_clamped(std::uint32_t pe) {
        this->s.xmm[1] = _mm_div_ss(this->s.xmm[1], from_bits(pe));
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[0], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[2] = this->s.xmm[0];
            return;
        }
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[3], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[2] = this->s.xmm[3];
            return;
        }
        this->flags.scalar_compare(this->s.xmm[6], this->s.xmm[2], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[2] = this->s.xmm[0];
            return;
        }
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[7], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[2] = this->s.xmm[3];
        }
    }
    void cmp_zero_mem(std::uint32_t v) { this->flags.scalar_compare(this->s.xmm[0], from_bits(v), false); }
    bool set_xmm1_xmm0_and_check_le() { this->s.xmm[1] = this->s.xmm[0]; return this->flags.cf || this->flags.zf; }
    void set_xmm1(std::uint32_t v) { this->s.xmm[1] = from_bits(v); }
    std::uint32_t set_xmm1_ret(std::uint32_t v) { this->s.xmm[1] = from_bits(v); return xmm1_bits(); }
    bool compute_attenuation_and_check_sd_neg(std::uint32_t sd2, std::uint32_t op, std::uint32_t pst) {
        this->flags.scalar_compare(this->s.xmm[0], from_bits(sd2), false);
        this->s.xmm[2] = _mm_div_ss(from_bits(op), from_bits(pst));
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[0], this->s.xmm[2]);
        return !this->flags.cf && !this->flags.zf;
    }
    void push_edi() { this->push(0x1331e5u, this->gp[edi]); }
    bool call_cluster_has_fog_plane(std::uint32_t, std::uint32_t) {
        this->call_routed(route, 0x1331ecu, 0x1331f1u, logic::kClusterHasFogPlaneTarget);
        const std::uint8_t al = static_cast<std::uint8_t>(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        this->gp[edi] = this->pop(0x1331f3u);
        return !this->flags.zf;
    }
    bool not_invalid_eax(std::uint32_t v) { this->flags.minus(v, 0xffffffffu, 4); return !this->flags.zf; }
    std::uint32_t compute_tag_off(std::uint32_t th) {
        this->gp[eax] = this->flags.logic(th & 0xffffu, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }
    bool gt_zero_i32(std::uint32_t c) {
        this->flags.logic(c & c, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void cmp_xmm0_mem(std::uint32_t v) { this->flags.scalar_compare(this->s.xmm[0], from_bits(v), false); }
    bool flags_le() const { return this->flags.cf || this->flags.zf; }
    bool flags_gt() const { return !this->flags.cf && !this->flags.zf; }
    bool flags_zf() const { return this->flags.zf; }
    void set_xmm2_xmm0() { this->s.xmm[2] = this->s.xmm[0]; }
    void set_xmm4_xmm0() { this->s.xmm[4] = this->s.xmm[0]; }
    void clamp_ov_start(std::uint32_t st1) {
        this->s.xmm[1] = from_bits(st1);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[7], false);
        this->s.xmm[2] = this->s.xmm[7];
        if (this->flags.cf || this->flags.zf) this->s.xmm[2] = this->s.xmm[1];
    }
    bool compute_ov_weight_positive(std::uint32_t dep) {
        this->s.xmm[1] = ordered_difference_ss(from_bits(dep), this->s.xmm[2]);
        this->s.xmm[4] = ordered_difference_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[1] = _mm_div_ss(this->s.xmm[1], this->s.xmm[4]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) return false;
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[1] = this->s.xmm[3];
            return true;
        }
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void sub_xmm2(std::uint32_t sv, std::uint32_t dv1) {
        this->s.xmm[2] = ordered_difference_ss(from_bits(sv), from_bits(dv1));
    }
    void cmp_invalid_mem(std::uint32_t pth) { this->flags.minus(pth, 0xffffffffu, 4); }
    std::uint32_t mul_xmm1_add(std::uint32_t dv2) {
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[2] = ordered_sum_ss(this->s.xmm[2], from_bits(dv2));
        return xmm2_bits();
    }
    bool test_al_nonzero(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    std::uint32_t fma_atten(std::uint32_t ob, std::uint32_t oa, std::uint32_t at0) {
        this->s.xmm[1] = ordered_mul_ss(from_bits(ob), from_bits(oa));
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], from_bits(at0));
        return xmm1_bits();
    }
    void clamp_tlo_nonneg(std::uint32_t tlo) {
        this->s.xmm[1] = from_bits(tlo);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        this->s.xmm[4] = (!this->flags.cf && !this->flags.zf) ? this->s.xmm[1] : this->s.xmm[0];
    }
    void clamp_thi_above_tlo(std::uint32_t thi) {
        this->s.xmm[1] = from_bits(thi);
        this->s.xmm[2] = ordered_sum_ss(this->s.xmm[4], this->s.xmm[6]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
    }
    void finish_clamp_thi() {
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[2] = this->s.xmm[1];
    }
    void cmp_gt_zero(std::uint32_t v) {
        this->s.xmm[1] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
    }
    bool cmp_gt_zero_ret(std::uint32_t v) {
        cmp_gt_zero(v);
        return !this->flags.cf && !this->flags.zf;
    }
    bool compute_trans_alpha_low(std::uint32_t sd) {
        this->s.xmm[1] = ordered_difference_ss(from_bits(sd), this->s.xmm[4]);
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[2], this->s.xmm[4]);
        this->s.xmm[1] = _mm_div_ss(this->s.xmm[1], this->s.xmm[2]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) { this->s.xmm[1] = this->s.xmm[0]; return true; }
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        if (!this->flags.cf && !this->flags.zf) { this->s.xmm[1] = this->s.xmm[3]; return false; }
        this->flags.scalar_compare(this->s.xmm[6], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) { this->s.xmm[1] = this->s.xmm[0]; return true; }
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[7], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[1] = this->s.xmm[3];
        return false;
    }
    void compute_clamped_planar_weight(std::uint32_t dep, std::uint32_t pd) {
        this->s.xmm[1] = ordered_mul_ss(from_bits(dep), from_bits(pd));
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[5] = this->s.xmm[0];
        } else {
            this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
            this->s.xmm[5] = this->s.xmm[3];
            if (this->flags.cf || this->flags.zf) this->s.xmm[5] = this->s.xmm[1];
        }
    }
    void clamp_xmm4_one(std::uint32_t v) {
        this->s.xmm[1] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        this->s.xmm[4] = this->s.xmm[3];
        if (this->flags.cf || this->flags.zf) this->s.xmm[4] = this->s.xmm[1];
    }
    void clamp_xmm2_one(std::uint32_t v) {
        this->s.xmm[1] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        this->s.xmm[2] = this->s.xmm[3];
        if (this->flags.cf || this->flags.zf) this->s.xmm[2] = this->s.xmm[1];
    }
    void compute_inv_planar_weight() {
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[3], this->s.xmm[5]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[1] = this->s.xmm[0];
        } else {
            this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[3], false);
            this->s.xmm[1] = this->s.xmm[3];
            if (this->flags.cf || this->flags.zf) this->s.xmm[1] = this->s.xmm[2];
        }
    }
    void clamp_xmm1_unit() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[1] = this->s.xmm[0];
        } else {
            this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
            if (!this->flags.cf && !this->flags.zf) this->s.xmm[1] = this->s.xmm[3];
        }
    }
    void blend_channel_r(std::uint32_t sr, std::uint32_t pr) {
        this->s.xmm[7] = from_bits(sr);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[4]);
        this->s.xmm[4] = this->s.xmm[1];
        this->s.xmm[1] = ordered_mul_ss(from_bits(pr), this->s.xmm[5]);
        this->s.xmm[7] = ordered_mul_ss(this->s.xmm[7], this->s.xmm[4]);
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[7]);
        clamp_xmm1_unit();
    }
    void set_xmm7(std::uint32_t v) { this->s.xmm[7] = from_bits(v); }
    std::uint32_t blend_channel_g(std::uint32_t pg) {
        this->s.xmm[1] = ordered_mul_ss(from_bits(pg), this->s.xmm[5]);
        this->s.xmm[7] = ordered_mul_ss(this->s.xmm[7], this->s.xmm[4]);
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[7]);
        clamp_xmm1_unit();
        return xmm1_bits();
    }
    std::uint32_t blend_channel_b(std::uint32_t pb, std::uint32_t sb) {
        this->s.xmm[1] = ordered_mul_ss(from_bits(pb), this->s.xmm[5]);
        this->s.xmm[5] = ordered_mul_ss(from_bits(sb), this->s.xmm[4]);
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[5]);
        clamp_xmm1_unit();
        return xmm1_bits();
    }
    int compute_composite_density(std::uint32_t sd) {
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[3], from_bits(sd));
        clamp_xmm1_unit();
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[2] = this->s.xmm[0];
        } else {
            this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[3], false);
            if (!this->flags.cf && !this->flags.zf) this->s.xmm[2] = this->s.xmm[3];
        }
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[3], this->s.xmm[2]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) { this->s.xmm[1] = this->s.xmm[0]; return 0; }
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        if (!this->flags.cf && !this->flags.zf) return 2;
        this->flags.scalar_compare(this->s.xmm[6], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) { this->s.xmm[1] = this->s.xmm[0]; return 0; }
        return 1;
    }
    void snap_density_one_if_gt(std::uint32_t mt2) {
        this->flags.scalar_compare(this->s.xmm[1], from_bits(mt2), false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[1] = this->s.xmm[3];
    }
    void set_xmm1_xmm3() { this->s.xmm[1] = this->s.xmm[3]; }
    std::uint32_t scale_clamp_unit(std::uint32_t c) {
        this->s.xmm[1] = ordered_mul_ss(from_bits(c), this->s.xmm[2]);
        clamp_xmm1_unit();
        return xmm1_bits();
    }
    bool clamp_sky_density_final(std::uint32_t sd) {
        this->s.xmm[1] = from_bits(sd);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) { this->s.xmm[1] = this->s.xmm[0]; return true; }
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        if (!this->flags.cf && !this->flags.zf) { this->s.xmm[1] = this->s.xmm[3]; return false; }
        this->flags.scalar_compare(this->s.xmm[6], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) { this->s.xmm[1] = this->s.xmm[0]; return true; }
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[7], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[1] = this->s.xmm[3];
        return false;
    }
    void finish_early() { this->ret(0x133600u, 4u); this->publish(0x133600u); }
    void finish_late() { this->ret(0x1336b3u, 4u); this->publish(0x1336b3u); }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_blend_fog_layers::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1330e0u, 0x1336b3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_campaign_environment_blend_fog_layers_detail
