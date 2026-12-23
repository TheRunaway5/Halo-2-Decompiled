#pragma once
// Boundary adapter for AI firing position distance-band scoring, 268880.
#include "campaign/ai/native_tu15_ai_object_callbacks_score_positions_by_distance_bands_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_score_positions_by_distance_bands_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_tu15_leaves::ordered_sum_ss;
namespace logic = halo2::native_ai_object_callbacks_score_positions_by_distance_bands;
using Access = logic::ai_object_callbacks_score_positions_by_distance_bands::Access;
using Outcome = logic::ai_object_callbacks_score_positions_by_distance_bands::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_SCORE_POSITIONS_BY_DISTANCE_BANDS"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_SCORE_POSITIONS_BY_DISTANCE_BANDS"); return v; }
enum Branch : unsigned { empty_count, scored_positions, branch_count };
static_assert(unsigned(Outcome::scored_positions) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks score positions by distance bands"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x268880u, 0x26888eu, 0x268895u, 0x26889du, 0x2688a5u, 0x2688b0u, 0x2688c0u,
    0x2688cbu, 0x2688d0u, 0x2688dau, 0x2688e3u, 0x2688e8u, 0x2688ecu, 0x2688f1u,
    0x2688fcu, 0x268901u, 0x268909u, 0x268919u, 0x268922u, 0x268927u, 0x268931u,
    0x26893du, 0x268948u, 0x268954u, 0x26895au, 0x26895fu, 0x268962u, 0x268968u,
    0x26896bu, 0x268970u, 0x268974u, 0x268983u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pos_score2_w) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[Register::esp] + off; }
    static __m128 from_bits(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
    std::uint32_t xmm1_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[1])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        if (a == Access::arg_count_r) this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (v & 0xffffu);
        else if (a == Access::arg_arr_r) this->gp[eax] = v;
        else if (a == Access::arg_ctx_r) this->gp[ecx] = v;
        else if (a == Access::pos_active_r || a == Access::ctx_flag618_r) this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (v & 0xffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    bool count_positive(std::uint16_t cnt) {
        this->flags.logic(cnt & cnt, 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    std::uint32_t init_loop(std::uint32_t arr, std::uint32_t rc, std::uint32_t w1, std::uint32_t w2, std::uint16_t cnt) {
        this->s.xmm[2] = _mm_xor_ps(this->s.xmm[2], this->s.xmm[2]);
        this->s.xmm[4] = from_bits(rc);
        this->s.xmm[3] = from_bits(w1);
        this->s.xmm[5] = from_bits(w2);
        this->gp[edx] = cnt;
        this->gp[eax] = this->flags.plus(arr, 0x18u, 4);
        this->push(0x2688b7u, this->gp[ebx]);
        return this->gp[eax];
    }
    bool is_nz_bl(std::uint8_t v) { this->flags.logic(v & v, 1); return !this->flags.zf; }
    bool cmp_min_le_dist(std::uint32_t m1, std::uint32_t d1) {
        this->s.xmm[1] = from_bits(m1);
        this->flags.scalar_compare(this->s.xmm[1], from_bits(d1), false);
        this->s.xmm[0] = this->s.xmm[2];
        return this->flags.cf || this->flags.zf;
    }
    bool cmp_mid_gt_dist(std::uint32_t m2, std::uint32_t d2) {
        this->s.xmm[1] = ordered_mul_ss(from_bits(m2), this->s.xmm[4]);
        this->flags.scalar_compare(this->s.xmm[1], from_bits(d2), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void compute_near_ramp(std::uint32_t d3, std::uint32_t m3, std::uint32_t m4) {
        this->s.xmm[0] = ordered_difference_ss(from_bits(d3), from_bits(m3));
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], from_bits(m4));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[3]);
    }
    bool cmp_max_gt_dist(std::uint32_t mx, std::uint32_t d4) {
        this->s.xmm[6] = from_bits(mx);
        this->flags.scalar_compare(this->s.xmm[6], from_bits(d4), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void compute_far_ramp(std::uint32_t d5) {
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[6], from_bits(d5));
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[6] = ordered_difference_ss(this->s.xmm[6], this->s.xmm[1]);
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], this->s.xmm[6]);
    }
    std::uint32_t add_xmm0_to_xmm1(std::uint32_t sc1) {
        this->s.xmm[1] = ordered_sum_ss(from_bits(sc1), this->s.xmm[0]);
        return xmm1_bits();
    }
    bool cmp_sq_gt_dsq(std::uint32_t bound, std::uint32_t dsq) {
        this->s.xmm[0] = from_bits(bound);
        this->s.xmm[6] = ordered_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->flags.scalar_compare(this->s.xmm[6], from_bits(dsq), false);
        return !this->flags.cf && !this->flags.zf;
    }
    void set_xmm0_zero() { this->s.xmm[0] = this->s.xmm[2]; }
    void set_xmm0_w2() { this->s.xmm[0] = this->s.xmm[5]; }
    void set_xmm0(std::uint32_t v) { this->s.xmm[0] = from_bits(v); }
    std::uint32_t fp_sqrt_ramp(std::uint32_t dsq, std::uint32_t lo2, std::uint32_t w2, std::uint32_t hi2, std::uint32_t lo3) {
        using namespace physics_world_runtime_detail;
        auto &fp = this->s.fp;
        fp.push(ext(std::bit_cast<float>(dsq))); fp.status &= ~0x200u;
        fp.st(0) = root(fp.st(0));
        fp.st(0) = sub(fp.st(0), ext(std::bit_cast<float>(lo2)));
        fp.st(0) = mul(fp.st(0), ext(std::bit_cast<float>(w2)));
        fp.push(ext(std::bit_cast<float>(hi2))); fp.status &= ~0x200u;
        fp.st(0) = sub(fp.st(0), ext(std::bit_cast<float>(lo3)));
        fp.st(1) = divide(fp.st(1), fp.st(0)); fp.pop();
        const std::uint32_t out = native_tu15_x87::single_spill(fp.st(0), fp.status);
        fp.pop();
        return out;
    }
    std::uint32_t add_xmm0_to_current_xmm1() {
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[0]);
        return xmm1_bits();
    }
    std::uint32_t step_loop(std::uint32_t cur) {
        this->gp[eax] = this->flags.plus(cur, logic::kFiringPosStride, 4);
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, true);
        return this->gp[eax];
    }
    bool loop_more() const { return !this->flags.zf; }
    void finish_loop() {
        this->gp[ebx] = this->pop(0x268992u);
        this->ret(0x268993u, 16u);
        this->publish(0x268993u);
    }
    void finish_early() {
        this->ret(0x268993u, 16u);
        this->publish(0x268993u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_score_positions_by_distance_bands::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x268880u, 0x268993u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_score_positions_by_distance_bands_detail
