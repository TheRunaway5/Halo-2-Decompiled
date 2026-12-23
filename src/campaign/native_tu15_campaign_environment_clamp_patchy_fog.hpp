#pragma once
// Boundary adapter for campaign environment patchy fog parameter clamp, 1336C0.
#include "campaign/native_tu15_campaign_environment_clamp_patchy_fog_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_environment_clamp_patchy_fog_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_campaign_environment_clamp_patchy_fog;
using Access = logic::campaign_environment_clamp_patchy_fog::Access;
using Outcome = logic::campaign_environment_clamp_patchy_fog::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_CLAMP_PATCHY_FOG"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_CLAMP_PATCHY_FOG"); return v; }
enum Branch : unsigned { clamped_active, reset_default, branch_count };
static_assert(unsigned(Outcome::reset_default) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment clamp patchy fog"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1336c0u, 0x1336cau, 0x1336d2u, 0x1336e3u,
    0x1336f7u, 0x1336fbu, 0x13370au, 0x133717u,
    0x13371cu, 0x133720u, 0x13372cu, 0x133739u,
    0x13373eu, 0x133742u, 0x13374eu, 0x13375bu,
    0x133760u, 0x133764u, 0x133770u, 0x13377du,
    0x133782u, 0x133789u, 0x133795u, 0x1337a5u,
    0x1337adu, 0x1337b4u, 0x1337c3u, 0x1337d3u,
    0x1337dbu, 0x1337e2u, 0x1337f1u, 0x133801u,
    0x133809u, 0x133810u, 0x13381fu,
    0x133832u, 0x13383eu, 0x133845u, 0x13384fu,
    0x133857u, 0x13385eu, 0x133868u,
    0x133875u,
    0x13387du,
    0x13388eu,
    0x13389au, 0x13389fu,
    0x1338a1u, 0x1338a4u,
    0x1338a7u, 0x1338aau,
    0x1338adu, 0x1338b2u,
    0x1338b4u, 0x1338b7u,
    0x1338bau, 0x1338beu,
    0x1338c1u, 0x1338c9u, 0x1338d1u, 0x1338d9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::zero_dend_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t fog_ptr() const { return this->gp[ecx]; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }
    std::uint32_t xmm2_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])); }
    std::uint32_t xmm3_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[3])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::def_col_ptr_r: case Access::def_b_hi_r: this->gp[eax] = v; break;
        case Access::def_r_lo_r: case Access::def_g_lo_r: this->gp[edi] = v; break;
        case Access::def_b_lo_r: case Access::def_r_hi_r: case Access::def_g_hi_r: this->gp[esi] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool tag_is_valid(std::uint32_t th) {
        this->flags.minus(th, 0xffffffffu, 4);
        return !this->flags.zf;
    }
    bool gt_eps_init(std::uint32_t v, std::uint32_t eps) {
        this->s.xmm[0] = from_bits(v);
        this->s.xmm[4] = from_bits(eps);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool gt_xmm4(std::uint32_t v) {
        this->s.xmm[0] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void zero_xmm1() { this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]); }
    void cmp_zero_and_load_one(std::uint32_t v, std::uint32_t one) {
        this->flags.scalar_compare(this->s.xmm[1], from_bits(v), false);
        this->s.xmm[3] = from_bits(one);
    }
    void cmp_zero_only(std::uint32_t v) {
        this->flags.scalar_compare(this->s.xmm[1], from_bits(v), false);
    }
    bool flags_le_zero() const { return this->flags.cf || this->flags.zf; }
    void set_xmm0_xmm1() { this->s.xmm[0] = this->s.xmm[1]; }
    bool cmp_gt_one(std::uint32_t v) {
        this->s.xmm[0] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], false);
        this->s.xmm[0] = this->s.xmm[3];
        return !this->flags.cf && !this->flags.zf;
    }
    void set_xmm0(std::uint32_t v) { this->s.xmm[0] = from_bits(v); }
    void cmp_xmm0_mem(std::uint32_t v) {
        this->flags.scalar_compare(this->s.xmm[0], from_bits(v), false);
    }
    void set_xmm2_xmm0() { this->s.xmm[2] = this->s.xmm[0]; }
    void clamp_dmin_to_one(std::uint32_t dm) {
        this->s.xmm[0] = from_bits(dm);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], false);
        this->s.xmm[2] = this->s.xmm[3];
        if (this->flags.cf || this->flags.zf) this->s.xmm[2] = this->s.xmm[0];
    }
    void add_eps_and_cmp_dend(std::uint32_t ds, std::uint32_t de) {
        this->s.xmm[0] = ordered_sum_ss(from_bits(ds), this->s.xmm[4]);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(de), false);
    }
    bool cmp_xmm2_gt(std::uint32_t mth) {
        this->flags.scalar_compare(this->s.xmm[2], from_bits(mth), false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool ucomiss_eq_zero(std::uint32_t v) {
        this->s.xmm[0] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], true);
        const std::uint8_t ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return !this->flags.pf;
    }
    std::uint32_t enter_reset_copy(std::uint32_t def_base) {
        this->push(0x133893u, this->gp[esi]);
        this->gp[eax] = this->flags.plus(def_base, 4u, 4);
        this->push(0x133897u, this->gp[edi]);
        this->gp[esi] = this->gp[eax];
        return this->gp[esi];
    }
    std::uint32_t set_edx_off(std::uint32_t fog, std::uint32_t off) {
        this->gp[edx] = off + fog;
        return this->gp[edx];
    }
    void pop_edi_reset() { this->gp[edi] = this->pop(0x1338bdu); }
    void finish_reset() {
        this->gp[esi] = this->pop(0x1338e1u);
        this->ret(0x1338e2u, 0u);
        this->publish(0x1338e2u);
    }
    void finish_no_reset() {
        this->ret(0x1338e2u, 0u);
        this->publish(0x1338e2u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_clamp_patchy_fog::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1336c0u, 0x1338e2u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_environment_clamp_patchy_fog_detail
