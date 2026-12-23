#pragma once
// Boundary adapter for AI firing arc classification, 271790.
#include "campaign/ai/native_tu15_ai_object_callbacks_classify_firing_arc_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <cmath>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_classify_firing_arc_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_sum_ss;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_ai_object_callbacks_classify_firing_arc;
using Access = logic::ai_object_callbacks_classify_firing_arc::Access;
using Outcome = logic::ai_object_callbacks_classify_firing_arc::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_CLASSIFY_FIRING_ARC"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_CLASSIFY_FIRING_ARC"); return v; }
enum Branch : unsigned { rejected_zero, inner_arc, outer_ring_downgraded, branch_count };
static_assert(unsigned(Outcome::outer_ring_downgraded) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks classify firing arc"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x271790u, 0x27179eu,
    0x2717a7u, 0x2717aeu, 0x2717b0u, 0x2717b2u, 0x2717b5u, 0x2717b8u, 0x2717bbu, 0x2717beu,
    0x2717c3u, 0x2717c5u, 0x2717c9u, 0x2717ccu,
    0x2717d0u, 0x2717d4u, 0x2717d9u, 0x2717dcu, 0x2717e3u, 0x2717e9u,
    0x2717f9u, 0x271802u, 0x27180au, 0x271817u,
    0x271828u, 0x27182au, 0x27182cu, 0x271831u, 0x271836u,
    0x271839u, 0x27183cu, 0x27183fu,
    0x271843u, 0x271847u, 0x27184bu, 0x27184eu, 0x271855u,
    0x271859u, 0x271861u,
    0x271865u, 0x27186bu, 0x27187au,
    0x271895u, 0x2718a1u, 0x2718adu,
    0x2718cbu, 0x2718dau, 0x2718dfu,
    0x2718e4u, 0x2718edu, 0x271901u, 0x27190au,
    0x27192au, 0x27193bu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::r2_outer_r) + 1u);

template<class State>
struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return off + this->gp[esp]; }
    std::uint32_t dir_ptr() const { return this->gp[edi]; }
    std::uint32_t tgt_ptr() const { return this->gp[edx]; }
    std::uint32_t orig_ptr() const { return this->gp[esi]; }
    static __m128 from_bits(std::uint32_t b) { return _mm_set_ss(std::bit_cast<float>(b)); }
    static long double ext_bits(std::uint32_t b) { return static_cast<long double>(std::bit_cast<float>(b)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm4_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[4])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_out_vec_r: case Access::reload_out_vec_r: this->gp[eax] = v; break;
        case Access::zero_vec_ptr_r: case Access::zero_z_r: case Access::dir_x_r: case Access::dir_y_r: this->gp[ebx] = v; break;
        case Access::zero_x_r: case Access::zero_y_r: this->gp[ebp] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t enter_frame(std::uint32_t) {
        this->s.xmm[4] = _mm_xor_ps(this->s.xmm[4], this->s.xmm[4]);
        this->gp[esp] = this->flags.minus(this->gp[esp], 0xcu, 4);
        return this->gp[ecx];
    }
    bool test_ecx_nonzero() {
        this->flags.logic(this->gp[ecx] & this->gp[ecx], 4);
        return !this->flags.zf;
    }
    bool test_eax_and_push_ebx() {
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        this->push(0x2717a4u, this->gp[ebx]);
        return !this->flags.zf;
    }
    void push_ebp() { this->push(0x2717adu, this->gp[ebp]); }
    void pop_ebp() { this->gp[ebp] = this->pop(0x2717c2u); }

    void fp_square_dy_and_pop_ebx(std::uint32_t y1, std::uint32_t y2) {
        this->s.fp.push(ext_bits(y1)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::mul(this->s.fp.st(0), ext_bits(y2));
        this->gp[ebx] = this->pop(0x2717d8u);
    }
    std::uint32_t fp_hypot_2d_keep(std::uint32_t x1, std::uint32_t x2) {
        this->s.fp.push(ext_bits(x1)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::mul(this->s.fp.st(0), ext_bits(x2));
        this->s.fp.st(1) = halo2::physics_world_runtime_detail::add(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::root(this->s.fp.st(0));
        return native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
    }
    bool fp_abs_lt_eps_pop(std::uint32_t eps) {
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0)); this->s.fp.status &= ~0x200u;
        this->s.fp.push(ext_bits(eps)); this->s.fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.st(0) = this->s.fp.st(0); this->s.fp.status &= ~0x200u; this->s.fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }
    void cmp_len_gt_zero(std::uint32_t v) {
        this->s.xmm[1] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[4], false);
    }
    void prep_inv_len_and_y(std::uint32_t one, std::uint32_t ny) {
        this->s.xmm[0] = from_bits(one);
        this->s.xmm[3] = from_bits(ny);
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[2] = this->s.xmm[0];
    }
    bool scale_dir_and_len_le_zero(std::uint32_t nx) {
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], from_bits(nx));
        this->s.xmm[3] = ordered_mul_ss(this->s.xmm[3], this->s.xmm[0]);
        return this->flags.cf || this->flags.zf;
    }
    void fp_sub_x(std::uint32_t tx, std::uint32_t ox) {
        this->s.fp.push(ext_bits(tx)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::sub(this->s.fp.st(0), ext_bits(ox));
    }
    std::uint32_t sub_z_and_spill_x(std::uint32_t tz, std::uint32_t oz) {
        this->s.xmm[6] = ordered_difference_ss(from_bits(tz), from_bits(oz));
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    std::uint32_t fp_sub_y_spill(std::uint32_t ty, std::uint32_t oy) {
        this->s.fp.push(ext_bits(ty)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::sub(this->s.fp.st(0), ext_bits(oy));
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    std::uint32_t fp_hypot_2d_pop(std::uint32_t y1, std::uint32_t y2, std::uint32_t x1, std::uint32_t x2) {
        this->s.fp.push(ext_bits(y1)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::mul(this->s.fp.st(0), ext_bits(y2));
        this->s.fp.push(ext_bits(x1)); this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::mul(this->s.fp.st(0), ext_bits(x2));
        this->s.fp.st(1) = halo2::physics_world_runtime_detail::add(this->s.fp.st(1), this->s.fp.st(0));
        this->s.fp.pop();
        this->s.fp.st(0) = halo2::physics_world_runtime_detail::root(this->s.fp.st(0));
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    void load_xmm0(std::uint32_t v) { this->s.xmm[0] = from_bits(v); }
    void dot_step1(std::uint32_t dy, std::uint32_t cos_c) {
        this->s.xmm[5] = from_bits(dy);
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], from_bits(cos_c));
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[5], this->s.xmm[3]);
    }
    bool dot_le_cone(std::uint32_t dx) {
        this->s.xmm[3] = from_bits(dx);
        this->s.xmm[7] = ordered_mul_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[7]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return this->flags.cf || this->flags.zf;
    }
    bool test_eax_nonzero() {
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }
    void compute_perp_vec(std::uint32_t py, std::uint32_t px, std::uint32_t pz) {
        this->s.xmm[2] = from_bits(py);
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[4], this->s.xmm[1]);
        this->s.xmm[1] = ordered_sum_ss(ordered_mul_ss(from_bits(px), this->s.xmm[0]), this->s.xmm[3]);
        this->s.xmm[3] = from_bits(pz);
        this->s.xmm[2] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[2], this->s.xmm[0]), this->s.xmm[5]);
        this->s.xmm[3] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[3], this->s.xmm[0]), this->s.xmm[6]);
    }
    std::uint32_t neg_xmm1() {
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[4], this->s.xmm[1]);
        return xmm0_bits();
    }
    std::uint32_t neg_xmm2_and_xmm3() {
        this->s.xmm[0] = ordered_difference_ss(this->s.xmm[4], this->s.xmm[2]);
        this->s.xmm[4] = ordered_difference_ss(this->s.xmm[4], this->s.xmm[3]);
        return xmm0_bits();
    }
    bool cmp_xmm3_gt(std::uint32_t v) {
        this->flags.scalar_compare(this->s.xmm[3], from_bits(v), false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool cmp_gt_xmm3(std::uint32_t v) {
        this->s.xmm[0] = from_bits(v);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[3], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void set_eax_val(std::uint32_t v) { this->gp[eax] = v; }
    bool r2_lt_inner(std::uint32_t r2_in) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[2]);
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[1] = from_bits(r2_in);
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[2]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool r2_ge_outer(std::uint32_t r2_out) {
        this->s.xmm[1] = from_bits(r2_out);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return this->flags.cf || this->flags.zf;
    }
    void finish_outer_one() {
        this->gp[eax] = 1u;
        this->gp[esp] = this->flags.plus(this->gp[esp], 0xcu, 4);
        this->ret(0x271950u, 4u);
        this->publish(0x271950u);
    }
    void finish_zero() {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[esp] = this->flags.plus(this->gp[esp], 0xcu, 4);
        this->ret(0x271958u, 4u);
        this->publish(0x271958u);
    }
    void finish_keep() {
        this->gp[esp] = this->flags.plus(this->gp[esp], 0xcu, 4);
        this->ret(0x271958u, 4u);
        this->publish(0x271958u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_classify_firing_arc::run(memory, *this)));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x271790u, 0x271958u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_ai_object_callbacks_classify_firing_arc_detail
