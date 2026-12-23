#pragma once
// Boundary adapter for campaign environment full fog evaluation, 1310F0.
#include "campaign/native_tu15_campaign_environment_evaluate_fog_state_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_environment_evaluate_fog_state_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_campaign_environment_evaluate_fog_state;
using Access = logic::campaign_environment_evaluate_fog_state::Access;
using Outcome = logic::campaign_environment_evaluate_fog_state::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_EVALUATE_FOG_STATE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_EVALUATE_FOG_STATE"); return v; }
enum Branch : unsigned { inactive_or_invalid, evaluated_patchy_only, evaluated_composite_single_or_skip, evaluated_composite_blended, branch_count };
static_assert(unsigned(Outcome::evaluated_composite_blended) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment evaluate fog state"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x1310f2u, 0x131105u, 0x131107u, 0x13110eu, 0x131111u, 0x131119u, 0x13111cu, 0x131128u,
    0x13113eu, 0x13114au, 0x131150u, 0x131152u, 0x131155u, 0x13115au, 0x131163u, 0x131168u,
    0x13117eu, 0x131187u, 0x1311a4u, 0x1311aau,
    0x1311b3u, 0x1311bbu, 0x1311c1u, 0x1311c9u, 0x1311d0u, 0x1311dau,
    0x1311e5u, 0x1311eau, 0x1311ecu, 0x1311efu, 0x1311f2u, 0x1311f5u, 0x1311f9u, 0x1311fcu,
    0x131206u, 0x13121bu, 0x131220u, 0x131231u, 0x13123fu,
    0x131253u, 0x131258u, 0x13125au, 0x13125du, 0x131260u, 0x131263u, 0x131266u, 0x131269u,
    0x131271u, 0x13127fu, 0x13128du,
    0x1312a1u, 0x1312a6u, 0x1312a8u, 0x1312abu, 0x1312aeu, 0x1312b1u, 0x1312b4u, 0x1312b7u,
    0x1312bfu, 0x1312cdu,
    0x1312dfu, 0x1312e4u, 0x1312e9u, 0x1312f4u,
    0x13130fu, 0x131322u, 0x131341u,
    0x131346u, 0x13134bu, 0x13136eu,
    0x131373u, 0x13137cu, 0x13139bu,
    0x1313a0u, 0x1313a5u, 0x1313adu, 0x1313b2u,
    0x1313b7u,
    0x1313bdu,
    0x1313c5u, 0x1313d0u, 0x1313e1u, 0x1313fbu, 0x1313ffu, 0x131403u,
    0x131409u, 0x131419u, 0x13141du, 0x131423u,
    0x131429u, 0x131431u, 0x131439u, 0x131441u,
    0x13144cu, 0x131453u, 0x13145au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::scratch2_w) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    bool direction_backward() const { return (this->s.other_flags & 1024u) != 0u; }
    std::uint8_t al_val() const { return static_cast<std::uint8_t>(this->gp[eax] & 0xffu); }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_pos_r: this->gp[ebp] = v; break;
        case Access::arg_patchy_only_1_r: case Access::inside_spill_r:
            this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu); break;
        case Access::bsp_ptr_r: case Access::scen_ptr_r: case Access::pos_y_r:
        case Access::pl_tag_end_r: case Access::pl_tdef_r:
            this->gp[ecx] = v; break;
        case Access::arg_enabled_r: case Access::arg_patchy_only_2_r: case Access::pt_tflag_r:
            this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu); break;
        case Access::pos_x_r: case Access::bl_c2_r: case Access::a0_end_r: case Access::a1_end_r: case Access::pt_tag_end_r:
            this->gp[eax] = v; break;
        case Access::arg_fwd_r: case Access::bl_c0_r: case Access::bl_c1_r:
        case Access::a0_c0_r: case Access::a0_c1_r: case Access::a1_c0_r: case Access::a1_c1_r:
            this->gp[edi] = v; break;
        case Access::pos_z_r: case Access::a0_c2_r: case Access::a1_c2_r: case Access::tag_table_r: case Access::pt_tdef_r:
            this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_push_ebx_ebp() {
        this->push(0x1310f0u, this->gp[ebx]);
        this->push(0x1310f1u, this->gp[ebp]);
    }
    std::uint32_t save_regs_and_init_clear() {
        this->push(0x1310f6u, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
        this->gp[ebx] = this->gp[ecx];
        this->push(0x1310fbu, this->gp[edi]);
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = 0x48u;
        this->gp[edi] = this->gp[esi];
        return this->gp[esi];
    }
    void step_clear(std::uint32_t next_edi, std::uint32_t rem) {
        this->gp[edi] = next_edi;
        this->gp[ecx] = rem;
    }
    void set_eax_neg1() { this->gp[eax] = this->flags.logic(this->gp[eax] | 0xffffffffu, 4); }
    bool test_ecx_nonzero(std::uint32_t v) { this->flags.logic(v & v, 4); return !this->flags.zf; }
    bool cluster_not_invalid() { this->flags.minus(this->gp[ebx], this->gp[eax], 4); return !this->flags.zf; }
    bool test_al_nonzero(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    void set_edx_pos(std::uint32_t p) { this->gp[edx] = p; }
    void push_esi_edi(std::uint32_t fog, std::uint32_t fwd) {
        this->push(0x131158u, fog);
        this->push(0x131159u, fwd);
    }
    void push_ebx_and_set_ecx_pos(std::uint32_t pos) {
        this->push(0x131160u, this->gp[ebx]);
        this->gp[ecx] = pos;
    }
    void call_evaluate_atm() { this->call_routed(route, 0x13116eu, 0x131173u, logic::kEvaluateAtmTarget); }
    void call_select_planar(std::uint32_t fwd, std::uint32_t pos) {
        this->push(0x131173u, fwd);
        this->push(0x131174u, pos);
        this->gp[eax] = this->gp[ebx];
        this->call_routed(route, 0x131177u, 0x13117cu, logic::kSelectPlanarTarget);
    }
    void set_ecx_fog(std::uint32_t fog) { this->gp[ecx] = fog; }
    void call_clamp_params() { this->call_routed(route, 0x131182u, 0x131187u, logic::kClampParamsTarget); }
    void call_blend_layers(std::uint8_t, std::uint32_t pos) {
        this->push(0x13118bu, this->gp[ebx]);
        this->gp[eax] = pos;
        this->call_routed(route, 0x13118eu, 0x131193u, logic::kBlendLayersTarget);
    }
    void call_clamp_patchy() { this->call_routed(route, 0x131195u, 0x13119au, logic::kClampPatchyTarget); }
    void call_classify_mode() { this->call_routed(route, 0x13119au, 0x13119fu, logic::kClassifyModeTarget); }
    void zero_xmm5_and_copy_mode() {
        this->s.xmm[5] = _mm_xor_ps(this->s.xmm[5], this->s.xmm[5]);
        this->gp[ecx] = this->gp[eax];
    }
    void set_ebx_one() { this->gp[ebx] = 1u; }
    bool one_gt_density(std::uint32_t one, std::uint32_t bd) {
        this->s.xmm[0] = from_bits(one);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(bd), false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool gt_xmm5(std::uint32_t v) {
        this->s.xmm[0] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[5], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void set_eax_one() { this->gp[eax] = this->gp[ebx]; }
    void zero_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    std::uint32_t set_eax_off(std::uint32_t fog, std::uint32_t off) { this->gp[eax] = off + fog; return this->gp[eax]; }
    std::uint32_t set_edx_off(std::uint32_t fog, std::uint32_t off) { this->gp[edx] = off + fog; return this->gp[edx]; }
    bool ucomiss_eq_xmm5(std::uint32_t v) {
        this->s.xmm[0] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[5], true);
        const std::uint8_t ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return !this->flags.pf;
    }
    bool ucomiss_eq_one_init(std::uint32_t v, std::uint32_t one) {
        this->s.xmm[0] = from_bits(v);
        this->s.xmm[3] = from_bits(one);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], true);
        const std::uint8_t ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return !this->flags.pf;
    }
    bool ucomiss_eq_xmm3(std::uint32_t v) {
        this->s.xmm[0] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], true);
        const std::uint8_t ah = static_cast<std::uint8_t>(this->flags.bits() | 2u);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return !this->flags.pf;
    }
    void prepare_mix_weights(std::uint32_t a1d, std::uint32_t a0d, std::uint32_t bw1, std::uint32_t bw2) {
        this->s.xmm[4] = from_bits(a1d);
        this->s.xmm[0] = from_bits(a0d);
        this->s.xmm[6] = from_bits(bw1);
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[3], from_bits(bw2));
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[4]);
        this->s.xmm[6] = ordered_mul_ss(this->s.xmm[6], this->s.xmm[0]);
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
    }
    void clamp_xmm0_unit() {
        this->flags.scalar_compare(this->s.xmm[5], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[0] = this->s.xmm[5];
        } else {
            this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], false);
            if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[3];
        }
    }
    std::uint32_t mix_r_channel(std::uint32_t a1r, std::uint32_t a0r) {
        this->s.xmm[0] = from_bits(a1r);
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[3], this->s.xmm[6]);
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[4]);
        this->s.xmm[4] = ordered_mul_ss(this->s.xmm[1], from_bits(a0r));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[2]);
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[4]);
        clamp_xmm0_unit();
        return xmm0_bits();
    }
    std::uint32_t mix_g_channel(std::uint32_t a1g, std::uint32_t a0g) {
        this->s.xmm[0] = ordered_mul_ss(from_bits(a1g), this->s.xmm[2]);
        this->s.xmm[4] = ordered_mul_ss(from_bits(a0g), this->s.xmm[1]);
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[4]);
        clamp_xmm0_unit();
        return xmm0_bits();
    }
    std::uint32_t mix_b_channel(std::uint32_t a1b, std::uint32_t a0b) {
        this->s.xmm[0] = ordered_mul_ss(from_bits(a1b), this->s.xmm[2]);
        this->s.xmm[2] = ordered_mul_ss(from_bits(a0b), this->s.xmm[1]);
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[2]);
        clamp_xmm0_unit();
        return xmm0_bits();
    }
    bool gt_f32_xmm0(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = from_bits(a);
        this->flags.scalar_compare(this->s.xmm[0], from_bits(b), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void set_xmm0(std::uint32_t v) { this->s.xmm[0] = from_bits(v); }
    std::uint32_t set_xmm0_ret(std::uint32_t v) { this->s.xmm[0] = from_bits(v); return xmm0_bits(); }
    bool cmp_ecx_mode3() { this->flags.minus(this->gp[ecx], 3u, 4); return this->flags.zf; }
    bool not_invalid_ecx(std::uint32_t v) { this->flags.minus(v, 0xffffffffu, 4); return !this->flags.zf; }
    bool not_invalid_eax(std::uint32_t v) { this->flags.minus(v, 0xffffffffu, 4); return !this->flags.zf; }
    std::uint32_t tag_off_ecx(std::uint32_t th) {
        this->gp[ecx] = this->flags.logic(th & 0xffffu, 4);
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 4u, 4);
        return this->gp[ecx];
    }
    std::uint32_t tag_off_eax(std::uint32_t th) {
        this->gp[eax] = this->flags.logic(th & 0xffffu, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], 4u, 4);
        return this->gp[eax];
    }
    bool test_u8_bit0(std::uint8_t tf) {
        this->flags.logic(tf & static_cast<std::uint8_t>(this->gp[ebx] & 0xffu), 1);
        return !this->flags.zf;
    }
    std::uint8_t extract_bit1(std::uint8_t tf) {
        const std::uint8_t sh = static_cast<std::uint8_t>(this->flags.right(tf, 1u, 1, false));
        const std::uint8_t r = static_cast<std::uint8_t>(this->flags.logic(sh & static_cast<std::uint8_t>(this->gp[ebx] & 0xffu), 1));
        this->gp[eax] = (this->gp[eax] & ~0xffu) | r;
        return r;
    }
    void pop_epilog_head() {
        this->gp[edi] = this->pop(0x131449u);
        this->gp[esi] = this->pop(0x13144au);
        this->gp[ebp] = this->pop(0x13144bu);
    }
    void finish() {
        this->gp[ebx] = this->pop(0x131461u);
        this->ret(0x131462u, 16u);
        this->publish(0x131462u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_evaluate_fog_state::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x1310f0u, 0x131462u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_campaign_environment_evaluate_fog_state_detail
