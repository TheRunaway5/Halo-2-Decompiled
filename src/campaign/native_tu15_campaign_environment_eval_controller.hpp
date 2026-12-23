#pragma once
// Boundary adapter for recursive environment controller curve evaluation, 137AC0.
#include "campaign/native_tu15_campaign_environment_eval_controller_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_campaign_environment_eval_controller_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_campaign_environment_eval_controller;
using Access = logic::campaign_environment_eval_controller::Access;
using Outcome = logic::campaign_environment_eval_controller::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_CAMPAIGN_ENVIRONMENT_EVAL_CONTROLLER"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_CAMPAIGN_ENVIRONMENT_EVAL_CONTROLLER"); return v; }
enum Branch : unsigned { null_ctrl, evaluated_scalar, skipped_grandparent, evaluated_range_raw, evaluated_range_lerp, branch_count };
static_assert(unsigned(Outcome::evaluated_range_lerp) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Campaign environment eval controller"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x137ac0u, 0x137acau, 0x137adfu, 0x137ae5u, 0x137aeau, 0x137af2u, 0x137afeu, 0x137b05u,
    0x137b11u, 0x137b31u, 0x137b3du, 0x137b4cu, 0x137b5eu, 0x137b69u, 0x137b75u, 0x137b7bu,
    0x137b7fu, 0x137b83u, 0x137b89u, 0x137b8cu, 0x137b90u, 0x137b9bu, 0x137ba0u, 0x137ba7u,
    0x137bccu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::arg_input_scalar_r) + 1u);

template<class State, class Route>
struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_idx_r: case Access::arg_input_rec_r1: this->gp[eax] = v; break;
        case Access::bank_ptr_r: this->gp[ebx] = v; break;
        case Access::scenario_ptr_r: case Access::ctrl_count_r: case Access::arg_input_range_r: case Access::parent_val_r: this->gp[edx] = v; break;
        case Access::entries_ptr_r: case Access::curve_data_ptr_r: this->gp[edi] = v; break;
        case Access::parent_idx_r: this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        case Access::parent_idx_reload_r: this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(v)))); break;
        case Access::arg_input_rec_r2: this->s.xmm[0] = from_bits(v); break;
        case Access::arg_input_scalar_r: this->gp[ecx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_and_push_ebx(std::uint32_t idx) {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->gp[ecx] = idx;
        this->push(0x137ac9u, this->gp[ebx]);
    }
    std::uint32_t compute_ctrl_ptr(std::uint32_t idx, std::uint32_t bank) {
        this->gp[ecx] = this->flags.shift(idx, 5u, 4);
        this->gp[ecx] = 4u + this->gp[ecx] + bank;
        return this->gp[ecx];
    }
    bool is_zero32(std::uint32_t v) { this->flags.logic(v & v, 4); return this->flags.zf; }
    void finish_null() {
        this->gp[ebx] = this->pop(0x137bddu);
        this->ret(0x137bdeu, 8u);
        this->publish(0x137bdeu);
    }
    std::uint32_t add_accum_and_push_esi_edi(std::uint32_t accum, std::uint32_t in_val) {
        this->s.xmm[1] = ordered_sum_ss(from_bits(accum), from_bits(in_val));
        this->push(0x137af0u, this->gp[esi]);
        this->push(0x137af1u, this->gp[edi]);
        return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1]));
    }
    std::uint32_t compute_desc(std::uint32_t entries, std::uint32_t idx) {
        this->gp[eax] = idx + idx * 2u;
        this->gp[esi] = entries + this->gp[eax] * 8u;
        return this->gp[esi];
    }
    bool test_pidx16(std::uint16_t raw) {
        this->flags.logic(std::uint32_t(raw) & std::uint32_t(raw), 2);
        return this->flags.sf != this->flags.of;
    }
    std::uint32_t clear_ecx_zero() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        return 0u;
    }
    std::uint32_t clamp_pidx(std::uint16_t raw, std::uint32_t cnt) {
        this->gp[ecx] = cnt - 1u;
        this->gp[edx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw)));
        this->flags.minus(this->gp[edx], this->gp[ecx], 4);
        if (!(!this->flags.zf && (this->flags.sf == this->flags.of))) {
            this->gp[ecx] = this->gp[edx];
        }
        return this->gp[ecx];
    }
    bool pidx_matches_clamped(std::uint16_t raw, std::uint32_t clamped) {
        this->gp[eax] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw)));
        this->flags.minus(clamped, this->gp[eax], 4);
        return this->flags.zf;
    }
    std::uint32_t pdesc_mul3() {
        this->gp[ecx] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[ecx];
    }
    bool is_neg_one16(std::uint16_t v) { this->flags.minus(v, 0xffffu, 2); return this->flags.zf; }
    void call_range_curve(std::uint32_t curve_addr, std::uint32_t in_r) {
        this->push(0x137b41u, 0u);
        this->gp[edi] = curve_addr;
        this->push(0x137b46u, in_r);
        this->call_routed(route, 0x137b47u, 0x137b4cu, logic::kEvalRangeCurveTarget);
    }
    std::uint32_t compute_parent_ctrl(std::uint16_t raw, std::uint32_t bank) {
        const std::uint32_t se = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(raw)));
        this->gp[eax] = se;
        this->s.xmm[3] = _mm_xor_ps(this->s.xmm[3], this->s.xmm[3]);
        this->gp[ecx] = this->flags.shift(se, 5u, 4);
        this->gp[ecx] = 4u + this->gp[ecx] + bank;
        return this->gp[ecx];
    }
    void set_xmm0_zero() { this->s.xmm[0] = this->s.xmm[3]; }
    void call_self_recursive(std::uint32_t pval) {
        this->push(0x137b6bu, pval);
        this->push(0x137b6cu, this->gp[eax]);
        this->call_routed(route, 0x137b6du, 0x137b72u, logic::kEvalControllerSelfTarget);
        this->s.xmm[3] = _mm_xor_ps(this->s.xmm[3], this->s.xmm[3]);
    }
    bool test_curve_flags(std::uint8_t fl) { this->flags.logic(std::uint32_t(fl) & 0xf0u, 1); return !this->flags.zf; }
    void mul_xmm0(std::uint32_t v) { this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], from_bits(v)); }
    bool cmp_zero_vs_xmm0() {
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[0], false);
        return this->flags.cf || this->flags.zf;
    }
    void load_range_bounds(std::uint32_t cmin, std::uint32_t cmax) {
        this->s.xmm[2] = from_bits(cmin);
        this->s.xmm[1] = from_bits(cmax);
    }
    void clamp_xmm0_to_xmm3() { this->s.xmm[0] = this->s.xmm[3]; }
    void clamp_xmm0_to_one(std::uint32_t one) {
        this->s.xmm[3] = from_bits(one);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], false);
        if (!this->flags.cf && !this->flags.zf) this->s.xmm[0] = this->s.xmm[3];
    }
    void lerp_and_finish() {
        this->gp[edi] = this->pop(0x137bb7u);
        this->s.xmm[1] = ordered_difference_ss(this->s.xmm[1], this->s.xmm[2]);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->gp[esi] = this->pop(0x137bc0u);
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[2]);
        this->s.xmm[0] = this->s.xmm[1];
        this->gp[ebx] = this->pop(0x137bc8u);
        this->ret(0x137bc9u, 8u);
        this->publish(0x137bc9u);
    }
    void call_scalar_curve(std::uint32_t curve_addr, std::uint32_t in_s) {
        this->push(0x137bd0u, 0u);
        this->push(0x137bd2u, in_s);
        this->gp[eax] = curve_addr;
        this->call_routed(route, 0x137bd6u, 0x137bdbu, logic::kEvalScalarCurveTarget);
    }
    void finish_pops() {
        this->gp[edi] = this->pop(0x137bdbu);
        this->gp[esi] = this->pop(0x137bdcu);
        this->gp[ebx] = this->pop(0x137bddu);
        this->ret(0x137bdeu, 8u);
        this->publish(0x137bdeu);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::campaign_environment_eval_controller::run(memory, *this)));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x137ac0u, 0x137bdeu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_campaign_environment_eval_controller_detail
