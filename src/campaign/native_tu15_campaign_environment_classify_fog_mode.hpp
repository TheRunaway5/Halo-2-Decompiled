#pragma once
// Boundary adapter for campaign environment fog mode classification, 1338F0.
#include "campaign/native_tu15_campaign_environment_classify_fog_mode_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_environment_classify_fog_mode_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_campaign_environment_classify_fog_mode;
using Access = logic::campaign_environment_classify_fog_mode::Access;
using Outcome = logic::campaign_environment_classify_fog_mode::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_CLASSIFY_FOG_MODE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_CLASSIFY_FOG_MODE"); return v; }
enum Branch : unsigned { none_active, atmospheric_only, sky_only, planar_direct, promoted_primary, promoted_secondary, branch_count };
static_assert(unsigned(Outcome::promoted_secondary) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment classify fog mode"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1338f0u, 0x133904u, 0x13390cu, 0x133926u, 0x13393bu, 0x13394bu, 0x13395du, 0x133972u,
    0x13397au, 0x133985u, 0x13398fu, 0x133999u, 0x1339b2u, 0x1339bau, 0x1339cau, 0x1339cfu,
    0x1339d1u, 0x1339d4u, 0x1339d7u, 0x1339dau, 0x1339ddu, 0x1339e3u, 0x1339e6u, 0x1339ecu,
    0x1339efu, 0x1339fau, 0x1339ffu, 0x133a0fu, 0x133a14u, 0x133a16u, 0x133a19u, 0x133a1cu,
    0x133a1fu, 0x133a22u, 0x133a28u, 0x133a2bu, 0x133a31u, 0x133a34u, 0x133a3fu, 0x133a43u,
    0x133a4bu, 0x133a53u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::reset_planar_trans_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t fog_ptr() const { return this->gp[ecx]; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm2_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[2])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::p0_col_x_r: case Access::p0_col_y_r: case Access::p1_col_x_r: case Access::p1_col_y_r:
            this->gp[edi] = v; break;
        case Access::p0_col_z_r: case Access::p0_dens_r: case Access::p0_atten_r: case Access::p0_start_r:
        case Access::p1_col_z_r: case Access::p1_dens_r: case Access::p1_atten_r: case Access::p1_start_r:
            this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool init_zero_and_gt_zero(std::uint32_t pd) {
        this->s.xmm[1] = from_bits(pd);
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool gt_zero(std::uint32_t v) {
        this->s.xmm[1] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool ucomiss_eq_one_and_edx3(std::uint32_t depth, std::uint32_t one) {
        this->s.xmm[1] = from_bits(depth);
        this->s.xmm[2] = from_bits(one);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], true);
        const std::uint8_t ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        this->gp[edx] = 3u;
        return !this->flags.pf; // true means equal (did not take jp L133a5d)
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
        this->push(0x133947u, this->gp[esi]);
        this->push(0x133948u, this->gp[edi]);
        return eq;
    }
    bool ucomiss_eq_xmm2(std::uint32_t v) {
        this->s.xmm[1] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[2], true);
        const std::uint8_t ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return !this->flags.pf;
    }
    bool cmp_gt_xmm1(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[1] = from_bits(a);
        this->flags.scalar_compare(this->s.xmm[1], from_bits(b), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void set_xmm1(std::uint32_t v) { this->s.xmm[1] = from_bits(v); }
    bool cmp_lt_xmm3_xmm1(std::uint32_t v) {
        this->s.xmm[3] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[1], false);
        return this->flags.cf;
    }
    std::uint32_t set_edx_planar(std::uint32_t fog) { this->gp[edx] = 0xa0u + fog; return this->gp[edx]; }
    std::uint32_t set_esi_atm0(std::uint32_t fog) { this->gp[esi] = 0x1cu + fog; return this->gp[esi]; }
    std::uint32_t set_esi_atm1(std::uint32_t fog) { this->gp[esi] = 0x34u + fog; return this->gp[esi]; }
    void set_eax_const(std::uint32_t v) { this->gp[eax] = v; }
    void pop_edi_before_reset() { this->gp[edi] = this->pop(0x133a42u); }
    void finish_promoted() {
        this->gp[esi] = this->pop(0x133a5bu);
        this->ret(0x133a5cu, 0u);
        this->publish(0x133a5cu);
    }
    void finish_ret_edx_unpushed() {
        this->gp[eax] = this->gp[edx];
        this->ret(0x133a5fu, 0u);
        this->publish(0x133a5fu);
    }
    void finish_ret_edx_pushed() {
        this->gp[edi] = this->pop(0x133a60u);
        this->gp[eax] = this->gp[edx];
        this->gp[esi] = this->pop(0x133a63u);
        this->ret(0x133a64u, 0u);
        this->publish(0x133a64u);
    }
    void finish_ret_const(std::uint32_t v, std::uint32_t ret_pc) {
        this->gp[eax] = v;
        this->ret(ret_pc, 0u);
        this->publish(ret_pc);
    }
    void finish_ret_zero() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->ret(0x1339abu, 0u);
        this->publish(0x1339abu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_classify_fog_mode::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x1338f0u, 0x133a64u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_campaign_environment_classify_fog_mode_detail
