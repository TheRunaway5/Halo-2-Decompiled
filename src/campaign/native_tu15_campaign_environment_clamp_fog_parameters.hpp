#pragma once
// Boundary adapter for campaign environment fog parameter clamp/sanitize, 132CD0.
#include "campaign/native_tu15_campaign_environment_clamp_fog_parameters_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_environment_clamp_fog_parameters_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_campaign_environment_clamp_fog_parameters;
using Access = logic::campaign_environment_clamp_fog_parameters::Access;
using Outcome = logic::campaign_environment_clamp_fog_parameters::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_CLAMP_FOG_PARAMETERS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_CLAMP_FOG_PARAMETERS"); return v; }
enum Branch : unsigned { all_inactive, partial_active, all_active, branch_count };
static_assert(unsigned(Outcome::all_active) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment clamp fog parameters"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x132cd0u, 0x132cddu, 0x132ce6u, 0x132cefu,
    0x132cf7u, 0x132cfcu, 0x132d07u, 0x132d0fu,
    0x132d1du, 0x132d28u, 0x132d35u,
    0x132d3au, 0x132d3eu, 0x132d4au, 0x132d57u,
    0x132d5cu, 0x132d60u, 0x132d6cu, 0x132d79u,
    0x132d7eu,
    0x132d83u, 0x132d8cu, 0x132d92u, 0x132d97u,
    0x132d9cu, 0x132da6u, 0x132dadu,
    0x132db2u, 0x132db7u,
    0x132dcbu, 0x132dd0u, 0x132dd2u, 0x132dd5u, 0x132dd8u, 0x132ddbu, 0x132ddeu, 0x132de3u,
    0x132de8u,
    0x132df6u, 0x132e01u, 0x132e0eu,
    0x132e13u, 0x132e17u, 0x132e23u, 0x132e30u,
    0x132e35u, 0x132e39u, 0x132e45u, 0x132e52u,
    0x132e57u,
    0x132e5cu, 0x132e65u, 0x132e6bu, 0x132e70u,
    0x132e75u, 0x132e7fu, 0x132e86u,
    0x132e8bu,
    0x132e9cu, 0x132ea1u, 0x132ea3u, 0x132ea6u, 0x132ea9u, 0x132eacu, 0x132eafu, 0x132eb4u,
    0x132eb9u,
    0x132ecau, 0x132ed8u, 0x132ee8u,
    0x132ef0u, 0x132ef7u, 0x132f06u, 0x132f16u,
    0x132f1eu, 0x132f25u, 0x132f34u, 0x132f44u,
    0x132f4cu, 0x132f53u, 0x132f60u,
    0x132f68u, 0x132f6fu, 0x132f7cu,
    0x132f84u, 0x132f8cu,
    0x132f96u, 0x132fa2u, 0x132faau, 0x132fb2u, 0x132fbau,
    0x132fc2u, 0x132fcfu, 0x132fd9u,
    0x132fe1u,
    0x132ff5u, 0x132ffdu, 0x132fffu, 0x133002u, 0x133005u, 0x133008u,
    0x13300bu, 0x133013u, 0x13301bu, 0x133023u,
    0x13302bu,
    0x133037u, 0x133042u, 0x13304fu,
    0x133054u, 0x133058u, 0x133064u, 0x133071u,
    0x133076u, 0x13307au, 0x133086u, 0x133093u,
    0x133098u,
    0x13309du, 0x1330a7u, 0x1330aeu,
    0x1330b3u,
    0x1330c4u, 0x1330c9u, 0x1330cbu, 0x1330ceu, 0x1330d1u, 0x1330d4u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::sk_def2_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t fog_ptr() const { return this->gp[ecx]; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm2_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::override_mask_r: case Access::a0_def2_r: case Access::a1_def2_r: case Access::pl_def2_r:
        case Access::sk_def0_r: case Access::sk_def1_r:
            this->gp[eax] = v; break;
        case Access::def_col_ptr_r: case Access::sk_def2_r:
            this->gp[edx] = v; break;
        case Access::a0_def0_r: case Access::a0_def1_r: case Access::a1_def0_r: case Access::a1_def1_r:
        case Access::pl_def0_r: case Access::pl_def1_r:
            this->gp[edi] = v; break;
        case Access::pl_ov_flag_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void zero_xmm0() { this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]); }
    bool mask_bit(std::uint32_t mask, std::uint32_t bit) {
        this->flags.logic((mask & 0xffu) & bit, 1);
        return !this->flags.zf;
    }
    bool init_consts_and_gt_eps(std::uint32_t d, std::uint32_t eps, std::uint32_t one, std::uint32_t mth) {
        this->s.xmm[1] = from_bits(d);
        this->s.xmm[3] = from_bits(eps);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        this->s.xmm[2] = from_bits(one);
        this->s.xmm[4] = from_bits(mth);
        return !this->flags.cf && !this->flags.zf;
    }
    bool gt_eps(std::uint32_t d) {
        this->s.xmm[1] = from_bits(d);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool gt_eps_and_pop_saved(std::uint32_t d) {
        this->s.xmm[1] = from_bits(d);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[3], false);
        this->gp[edi] = this->pop(0x133033u);
        this->gp[esi] = this->pop(0x133034u);
        return !this->flags.cf && !this->flags.zf;
    }
    void cmp_xmm0_mem(std::uint32_t v) { this->flags.scalar_compare(this->s.xmm[0], from_bits(v), false); }
    bool flags_le() const { return this->flags.cf || this->flags.zf; }
    void set_xmm1_xmm0() { this->s.xmm[1] = this->s.xmm[0]; }
    bool cmp_xmm1_gt_one(std::uint32_t v) {
        this->s.xmm[1] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], false);
        this->s.xmm[1] = this->s.xmm[2];
        return !this->flags.cf && !this->flags.zf;
    }
    void set_xmm1(std::uint32_t v) { this->s.xmm[1] = from_bits(v); }
    bool add_eps_and_cmp_lt_end(std::uint32_t st, std::uint32_t en) {
        this->s.xmm[1] = ordered_sum_ss(from_bits(st), this->s.xmm[3]);
        this->flags.scalar_compare(this->s.xmm[1], from_bits(en), false);
        return this->flags.cf || this->flags.zf;
    }
    bool gt_max_thresh(std::uint32_t d) {
        this->s.xmm[1] = from_bits(d);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[4], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool ucomiss_eq_zero(std::uint32_t v) {
        this->s.xmm[1] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], true);
        const std::uint8_t ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return !this->flags.pf;
    }
    bool ucomiss_eq_zero_and_push(std::uint32_t v) {
        const bool eq = ucomiss_eq_zero(v);
        this->push(0x132dc4u, this->gp[esi]);
        this->push(0x132dc5u, this->gp[edi]);
        return eq;
    }
    std::uint32_t set_eax_def(std::uint32_t base) { this->gp[eax] = 4u + base; return this->gp[eax]; }
    std::uint32_t set_esi_off(std::uint32_t fog, std::uint32_t off) { this->gp[esi] = off + fog; return this->gp[esi]; }
    void cmp_xmm3_mem(std::uint32_t v) { this->flags.scalar_compare(this->s.xmm[3], from_bits(v), false); }
    bool set_xmm1_xmm3_and_check_le() {
        this->s.xmm[1] = this->s.xmm[3];
        return this->flags.cf || this->flags.zf;
    }
    bool is_zero_u8_al(std::uint8_t v) {
        this->flags.logic(v & v, 1);
        return this->flags.zf;
    }
    void mul_xmm1_bits(std::uint32_t sc) { this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], from_bits(sc)); }
    std::uint32_t advance_edx_def() { this->gp[edx] = this->flags.plus(this->gp[edx], 4u, 4); return this->gp[edx]; }
    std::uint32_t advance_ecx_sky() { this->gp[ecx] = this->flags.plus(this->gp[ecx], 0x4cu, 4); return this->gp[ecx]; }
    void finish() {
        this->ret(0x1330d7u, 0u);
        this->publish(0x1330d7u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_clamp_fog_parameters::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x132cd0u, 0x1330d7u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_environment_clamp_fog_parameters_detail
