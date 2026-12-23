#pragma once
// Boundary adapter for particle swarm flocking step loop, 2C3840
// (native_tu15_particle_swarm_step_flocking_systems.hpp).
// ABI: EDX = owner_ctx, stdcall [esp+4]=def*, [esp+8]=target*, [esp+12]=head_handle, [esp+16]=dt -> RET 16.
// HALO2_REFERENCE_PARTICLE_SWARM_STEP_FLOCKING=1 restores the translated body.
// HALO2_VERIFY_PARTICLE_SWARM_STEP_FLOCKING=1 records the native run and replays
// the unmodified translated body against it.
#include "rendering/effects/native_tu15_particle_swarm_step_flocking_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "rendering/effects/native_tu15_particle_curve.hpp"
#include "rendering/effects/native_tu15_frame_swarm_inputs.hpp"
#include <bit>
#include <stdexcept>
#include <xmmintrin.h>

namespace halo2::native_particle_swarm_step_flocking_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_particle_swarm_step_flocking;
using Access = logic::particle_swarm_step_flocking::Access;
using Outcome = logic::particle_swarm_step_flocking::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_PARTICLE_SWARM_STEP_FLOCKING"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_PARTICLE_SWARM_STEP_FLOCKING"); return v; }
enum Branch : unsigned {
    empty_list,
    stepped_in_range,
    stepped_clamped_max_speed,
    stepped_clamped_min_speed,
    branch_count,
};
static_assert(unsigned(Outcome::stepped_clamped_min_speed) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Particle swarm step flocking"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x2c3847u, 0x2c384fu, 0x2c3856u, 0x2c385cu,
    0x2c3867u, 0x2c386eu, 0x2c3875u, 0x2c387cu, 0x2c3887u, 0x2c388eu,
    0x2c3895u, 0x2c38acu, 0x2c38b8u,
    0x2c38c7u, 0x2c38ceu, 0x2c38d2u,
    0x2c38e0u, 0x2c38e5u, 0x2c38e8u, 0x2c38feu, 0x2c390du, 0x2c3914u,
    0x2c391bu, 0x2c391eu, 0x2c392au, 0x2c3932u,
    0x2c394bu, 0x2c3952u, 0x2c3957u, 0x2c395eu,
    0x2c396bu, 0x2c397du, 0x2c3987u, 0x2c3992u, 0x2c399cu, 0x2c39a9u,
    0x2c39b2u, 0x2c39b8u, 0x2c39beu,
    0x2c39c6u, 0x2c39d2u, 0x2c39dau, 0x2c39edu, 0x2c39f7u, 0x2c3a04u,
    0x2c3a15u, 0x2c3a28u, 0x2c3a3fu,
    0x2c3a46u, 0x2c3a4bu, 0x2c3a50u, 0x2c3a55u, 0x2c3a5au, 0x2c3a5fu,
    0x2c3a81u, 0x2c3a87u, 0x2c3a92u, 0x2c3a96u, 0x2c3aa7u,
    0x2c3aafu, 0x2c3ab5u, 0x2c3abbu, 0x2c3ac1u,
    0x2c3addu, 0x2c3ae7u, 0x2c3af1u, 0x2c3af7u, 0x2c3afdu, 0x2c3b03u,
    0x2c3b09u, 0x2c3b20u,
    0x2c3b2au, 0x2c3b33u, 0x2c3b39u, 0x2c3b3fu, 0x2c3b71u,
    0x2c3b77u, 0x2c3b7du, 0x2c3b89u, 0x2c3b8du,
    0x2c3ba1u, 0x2c3ba7u, 0x2c3badu, 0x2c3bb3u,
    0x2c3be0u, 0x2c3bedu, 0x2c3befu, 0x2c3bf3u, 0x2c3bf6u, 0x2c3bf9u,
    0x2c3c03u, 0x2c3c07u, 0x2c3c0du, 0x2c3c11u,
    0x2c3c1fu, 0x2c3c27u, 0x2c3c2bu, 0x2c3c34u, 0x2c3c39u, 0x2c3c42u,
    0x2c3c47u, 0x2c3c56u, 0x2c3c5au, 0x2c3c63u, 0x2c3c68u, 0x2c3c71u,
    0x2c3c76u, 0x2c3c7eu, 0x2c3c82u, 0x2c3c8bu, 0x2c3c90u, 0x2c3c99u,
    0x2c3c9eu, 0x2c3cafu, 0x2c3cbbu,
    0x2c3cd1u, 0x2c3cd6u, 0x2c3cdbu,
    0x2c3d02u, 0x2c3d08u, 0x2c3d0eu, 0x2c3d14u,
    0x2c3d1au, 0x2c3d22u, 0x2c3d26u, 0x2c3d34u, 0x2c3d2fu, 0x2c3d3du,
    0x2c3d42u, 0x2c3d4au, 0x2c3d4eu, 0x2c3d57u, 0x2c3d5cu,
    0x2c3d6au,
    0x2c3d80u, 0x2c3d85u, 0x2c3d8au,
    0x2c3db1u, 0x2c3db7u, 0x2c3dbdu, 0x2c3dc3u,
    0x2c3dc9u, 0x2c3dd1u, 0x2c3dd8u, 0x2c3dddu, 0x2c3de2u, 0x2c3de7u,
    0x2c3decu, 0x2c3df4u, 0x2c3df8u, 0x2c3e01u, 0x2c3e06u, 0x2c3e0fu,
    0x2c3e14u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::loop_check_next_read) + 1u);

template<class State, class Route, class FindChild, class CohChild, class AlignChild, class AvoidChild>
struct Adapter : Port<State> {
    Route &route;
    FindChild &find_child;
    CohChild &coh_child;
    AlignChild &align_child;
    AvoidChild &avoid_child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r,
            FindChild &fc, CohChild &cc, AlignChild &ac, AvoidChild &avc)
        : Port<State>(s, c, t, {}), route(r), find_child(fc), coh_child(cc), align_child(ac), avoid_child(avc) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_val() const { return this->gp[esp]; }
    bool last_zf() const { return this->flags.zf; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return scalar_bits(this->s.xmm[1]); }
    std::uint32_t xmm2_bits() const { return scalar_bits(this->s.xmm[2]); }
    std::uint32_t xmm3_bits() const { return scalar_bits(this->s.xmm[3]); }
    std::uint32_t xmm5_bits() const { return scalar_bits(this->s.xmm[5]); }
    void set_xmm0(std::uint32_t b) { this->s.xmm[0] = scalar(b); }
    void set_xmm4(std::uint32_t b) { this->s.xmm[4] = scalar(b); }

    void prologue_alloc_and_push_ebx(std::uint32_t frame) {
        this->gp[esp] = this->flags.minus(this->gp[esp], frame, 4);
        this->push(0x2c3846u, this->gp[ebx]);
    }
    void push_ebp() { this->push(0x2c384eu, this->gp[ebp]); }
    void zero_ecx_and_push_esi() {
        this->gp[ecx] = this->flags.logic(this->gp[ecx] ^ this->gp[ecx], 4);
        this->push(0x2c385bu, this->gp[esi]);
    }
    bool init_owner_cmp_and_push_edi(std::uint32_t head) {
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->flags.minus(this->gp[edx], this->gp[ecx], 4);
        this->push(0x2c3864u, this->gp[edi]);
        this->gp[edi] = head;
        return !this->flags.zf;
    }
    std::uint32_t move_edx_to_eax() {
        this->gp[eax] = this->gp[edx];
        return this->gp[eax];
    }
    void eval_global_context(std::uint32_t gflags, std::uint32_t mask, std::uint32_t target) {
        namespace inputs = native_frame_swarm_inputs;
        if (target == logic::kEvalContextInitTarget && mask == logic::kEvalGlobalMask &&
            this->gp[esi] == gflags && inputs::transfer(*this, inputs::Source::swarm)) return;
        this->gp[edx] = this->gp[esp] + 0x70u;
        this->push(0x2c389cu, this->gp[edx]);
        this->push(0x2c389du, this->gp[ecx]);
        this->push(0x2c389eu, this->gp[ecx]);
        this->push(0x2c389fu, this->gp[eax]);
        this->gp[esi] = this->flags.logic(gflags & mask, 4);
        this->push(0x2c38a6u, this->gp[esi]);
        this->call_routed(route, 0x2c38a7u, 0x2c38acu, target);
    }
    std::uint32_t or_eval_mask_and_cmp_head(std::uint32_t gmask, std::uint32_t head, std::uint32_t inv) {
        this->gp[ecx] = this->flags.logic(gmask | this->gp[esi], 4);
        this->flags.minus(head, inv, 4);
        return this->gp[ecx];
    }
    std::uint32_t resolve_particle_ptr(std::uint32_t h, std::uint32_t mask, std::uint32_t shift, std::uint32_t pdata) {
        this->gp[edi] = this->flags.logic(h & mask, 4);
        this->gp[edi] = this->flags.shift(this->gp[edi], shift, 4);
        this->gp[edi] = this->flags.plus(this->gp[edi], pdata, 4);
        return this->gp[edi];
    }
    bool is_equal32(std::uint32_t a, std::uint32_t b) {
        this->flags.minus(a, b, 4);
        return this->flags.zf;
    }
    std::uint32_t mask_particle_cache(std::uint32_t particle, std::uint32_t cmask, std::uint32_t keep_mask) {
        this->gp[eax] = particle;
        this->gp[ecx] = this->flags.logic(cmask & keep_mask, 4);
        return this->gp[ecx];
    }
    bool evaluate_particle_inputs(std::uint32_t flags, std::uint32_t location) {
        namespace inputs = native_frame_swarm_inputs;
        return this->gp[esi] == flags && this->gp[edx] == location &&
               inputs::transfer(*this, inputs::Source::particle);
    }
    void push_eval_ctx_buf() {
        this->gp[ecx] = this->gp[esp] + 0x70u;
        this->push(0x2c3929u, this->gp[ecx]);
    }
    void push_particle_for_eval() {
        this->push(0x2c3931u, this->gp[eax]);
    }
    void finish_particle_eval(std::uint32_t ctx_f2, std::uint32_t ctx_mask_p, std::uint32_t pflags,
                              std::uint32_t ctx_owner_p, std::uint32_t pmask, std::uint32_t target) {
        this->push(0x2c3939u, ctx_f2);
        this->gp[ecx] = ~ctx_mask_p;
        this->gp[esi] = this->flags.logic(pflags & pmask, 4);
        this->push(0x2c3942u, ctx_owner_p);
        this->gp[ecx] = this->flags.logic(this->gp[ecx] & this->gp[esi], 4);
        this->push(0x2c3945u, this->gp[ecx]);
        this->call_routed(route, 0x2c3946u, 0x2c394bu, target);
    }
    std::uint32_t or_eval_mask(std::uint32_t post_mask) {
        this->gp[ecx] = this->flags.logic(post_mask | this->gp[esi], 4);
        return this->gp[ecx];
    }
    std::uint32_t find_nearest_neighbor(std::uint32_t head_h, std::uint32_t particle, std::uint32_t target) {
        this->gp[ecx] = head_h;
        this->gp[edx] = particle;
        this->call(0x2c3966u, 0x2c396bu, target, find_child);
        return this->gp[eax];
    }
    std::uint32_t eval_curve_with_ctx(std::uint32_t props, std::uint32_t off, std::uint32_t nearest, std::uint32_t target) {
        this->gp[ebx] = this->gp[esp] + 0x70u;
        this->gp[esi] = this->flags.plus(props, off, 4);
        this->gp[ebp] = nearest;
        return call_24ffe0(0x2c3978u, 0x2c397du, target);
    }
    void add_esi_offset(std::uint32_t props, std::uint32_t off) {
        this->gp[esi] = this->flags.plus(props, off, 4);
    }
    std::uint32_t call_24ffe0(std::uint32_t site, std::uint32_t ret_pc, std::uint32_t target) {
        if (target != logic::kEvalCurveTarget || !native_particle_curve::try_flock_property(*this, ret_pc))
            this->call_routed(route, site, ret_pc, target);
        return scalar_bits(this->s.xmm[0]);
    }

    bool test_nearest_and_zero_xmm0(std::uint32_t nearest) {
        this->flags.logic(nearest & nearest, 4);
        return !this->flags.zf;
    }
    std::uint32_t zero_xmm0() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        return scalar_bits(this->s.xmm[0]);
    }
    void push_float_slot_and_offset(std::uint32_t props, std::uint32_t off) {
        this->push(0x2c39d6u, this->gp[ecx]);
        this->gp[esi] = this->flags.plus(props, off, 4);
    }
    void prepare_cohesion_call(std::uint32_t nearest, std::uint32_t particle) {
        this->push(0x2c39e4u, this->gp[ecx]);
        this->gp[edx] = this->gp[esp] + 0x1cu;
        this->gp[eax] = nearest;
        this->gp[ecx] = particle;
    }
    void call_cohesion_separation(std::uint32_t target) {
        this->call(0x2c39f2u, 0x2c39f7u, target, coh_child);
    }
    void push_ecx_slot() { this->push(0x2c3a03u, this->gp[ecx]); }
    void call_alignment(std::uint32_t nearest, std::uint32_t particle, std::uint32_t target) {
        this->push(0x2c3a09u, nearest);
        this->gp[ecx] = this->gp[esp] + 0x1cu;
        this->gp[eax] = particle;
        this->call(0x2c3a10u, 0x2c3a15u, target, align_child);
    }
    void set_esi_lea(std::uint32_t props, std::uint32_t off) {
        this->gp[esi] = props + off;
    }
    bool is_target_radius_positive() {
        this->s.xmm[6] = _mm_xor_ps(this->s.xmm[6], this->s.xmm[6]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[6], false);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t compute_target_delta_and_dsq(std::uint32_t tx, std::uint32_t ty, std::uint32_t tz,
                                               std::uint32_t px, std::uint32_t py, std::uint32_t pz) {
        this->s.xmm[2] = _mm_sub_ss(scalar(ty), scalar(py));
        this->s.xmm[3] = _mm_sub_ss(scalar(tz), scalar(pz));
        this->s.xmm[1] = _mm_sub_ss(scalar(tx), scalar(px));
        this->s.xmm[5] = this->s.xmm[3];
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[5], this->s.xmm[3]);
        this->s.xmm[4] = this->s.xmm[2];
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[2]);
        this->s.xmm[5] = _mm_add_ss(this->s.xmm[5], this->s.xmm[4]);
        this->s.xmm[4] = this->s.xmm[1];
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[1]);
        this->s.xmm[5] = _mm_add_ss(this->s.xmm[5], this->s.xmm[4]);
        return scalar_bits(this->s.xmm[5]);
    }
    std::uint32_t fast_sqrt_eax(std::uint32_t dsq, std::uint32_t bias) {
        this->gp[eax] = this->flags.right(dsq, 1u, 4, true);
        this->gp[eax] = this->flags.plus(this->gp[eax], bias, 4);
        return this->gp[eax];
    }
    bool target_ucomiss_and_div(std::uint32_t approx_r) {
        this->s.xmm[4] = scalar(approx_r);
        this->flags.scalar_compare(this->s.xmm[5], this->s.xmm[6], true);
        const std::uint8_t ah = std::uint8_t((this->flags.bits() | 2u) & 0xffu);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        this->s.xmm[4] = _mm_div_ss(this->s.xmm[4], this->s.xmm[0]);
        return this->flags.pf;
    }
    void target_mul_weight(std::uint32_t tw_r) {
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], scalar(tw_r));
    }
    std::uint32_t compute_rsqrt_into_xmm0(std::uint32_t lsq_bits) {
        if (!this->s.services.reciprocal_sqrt) {
            throw std::runtime_error("Required original contact RSQRTSS owner unavailable");
        }
        const std::uint32_t est = this->s.services.reciprocal_sqrt(lsq_bits);
        this->s.xmm[0] = _mm_move_ss(this->s.xmm[0], _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(est))));
        return scalar_bits(this->s.xmm[0]);
    }
    void scale_target_dir(std::uint32_t inv_r) {
        this->s.xmm[0] = scalar(inv_r);
        this->s.xmm[5] = this->s.xmm[0];
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[5], this->s.xmm[1]);
        this->s.xmm[1] = this->s.xmm[5];
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[0]);
    }
    void add_target_accel(std::uint32_t ax, std::uint32_t ay, std::uint32_t az) {
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[4]);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], scalar(ax));
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[4]);
        this->s.xmm[2] = _mm_add_ss(this->s.xmm[2], scalar(ay));
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[4]);
        this->s.xmm[3] = _mm_add_ss(this->s.xmm[3], scalar(az));
    }
    void prepare_avoid_call(std::uint32_t particle) {
        this->push(0x2c3b19u, this->gp[ecx]);
        this->gp[esi] = this->gp[esp] + 0x18u;
        this->gp[ecx] = particle;
    }
    void call_collision_avoidance(std::uint32_t target) {
        this->call(0x2c3b25u, 0x2c3b2au, target, avoid_child);
    }
    std::uint32_t scale_accel_by_dt_and_lsq(std::uint32_t dt, std::uint32_t ax, std::uint32_t ay, std::uint32_t az) {
        this->s.xmm[0] = scalar(dt);
        this->s.xmm[1] = scalar(ax);
        this->s.xmm[2] = scalar(ay);
        this->s.xmm[3] = scalar(az);
        this->s.xmm[7] = _mm_xor_ps(this->s.xmm[7], this->s.xmm[7]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[0]);
        this->s.xmm[0] = this->s.xmm[3];
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[4] = this->s.xmm[2];
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[2]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[4]);
        this->s.xmm[4] = this->s.xmm[1];
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[1]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[4]);
        return scalar_bits(this->s.xmm[0]);
    }
    std::uint32_t fast_sqrt_ecx(std::uint32_t lsq, std::uint32_t bias) {
        this->gp[ecx] = this->flags.right(lsq, 1u, 4, true);
        this->gp[ecx] = this->flags.plus(this->gp[ecx], bias, 4);
        return this->gp[ecx];
    }
    bool accel_exceeds_max(std::uint32_t approx_r) {
        this->s.xmm[5] = scalar(approx_r);
        this->flags.scalar_compare(this->s.xmm[5], this->s.xmm[4], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool ucomiss_xmm0_xmm7() {
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[7], true);
        const std::uint8_t ah = std::uint8_t((this->flags.bits() | 2u) & 0xffu);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }
    void normalize_dv(std::uint32_t inv_r) {
        this->s.xmm[0] = scalar(inv_r);
        this->s.xmm[5] = this->s.xmm[0];
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[5], this->s.xmm[1]);
        this->s.xmm[1] = this->s.xmm[5];
        this->s.xmm[5] = this->s.xmm[0];
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[5], this->s.xmm[2]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[2] = this->s.xmm[5];
        this->s.xmm[3] = this->s.xmm[0];
    }
    void scale_dv_by_max_accel() {
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[4]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[4]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[4]);
    }
    std::uint32_t setup_vel_ptr(std::uint32_t blend_old, std::uint32_t particle, std::uint32_t vel_off) {
        this->s.xmm[6] = scalar(blend_old);
        this->gp[ecx] = particle + vel_off;
        this->gp[edx] = this->gp[ecx];
        return this->gp[ecx];
    }
    void mul_old_vx(std::uint32_t lovx) {
        this->s.xmm[0] = _mm_mul_ss(scalar(lovx), this->s.xmm[6]);
    }
    void mul_old_vyz(std::uint32_t lovz) {
        this->s.xmm[5] = scalar(lovz);
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[6]);
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[5], this->s.xmm[6]);
    }
    std::uint32_t add_dvx(std::uint32_t cvx) {
        this->s.xmm[6] = _mm_add_ss(scalar(cvx), this->s.xmm[1]);
        return scalar_bits(this->s.xmm[6]);
    }
    std::uint32_t add_dvy(std::uint32_t cvy) {
        this->s.xmm[1] = _mm_add_ss(scalar(cvy), this->s.xmm[2]);
        return scalar_bits(this->s.xmm[1]);
    }
    std::uint32_t add_dvz(std::uint32_t cvz) {
        this->s.xmm[1] = _mm_add_ss(scalar(cvz), this->s.xmm[3]);
        return scalar_bits(this->s.xmm[1]);
    }
    std::uint32_t scale_new_vx(std::uint32_t blend_new) {
        this->s.xmm[1] = scalar(blend_new);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[6], this->s.xmm[1]);
        return scalar_bits(this->s.xmm[2]);
    }
    std::uint32_t scale_new_comp(std::uint32_t v) {
        this->s.xmm[2] = _mm_mul_ss(scalar(v), this->s.xmm[1]);
        return scalar_bits(this->s.xmm[2]);
    }
    std::uint32_t blend_vx(std::uint32_t bvx) {
        this->s.xmm[1] = _mm_add_ss(scalar(bvx), this->s.xmm[0]);
        return scalar_bits(this->s.xmm[1]);
    }
    std::uint32_t blend_vy(std::uint32_t bvy) {
        this->s.xmm[0] = _mm_add_ss(scalar(bvy), this->s.xmm[4]);
        return scalar_bits(this->s.xmm[0]);
    }
    std::uint32_t blend_vz(std::uint32_t bvz) {
        this->s.xmm[0] = _mm_add_ss(scalar(bvz), this->s.xmm[5]);
        return scalar_bits(this->s.xmm[0]);
    }
    void speed_sq_zy(std::uint32_t sp_vy) {
        this->s.xmm[1] = scalar(sp_vy);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[1]);
    }
    void speed_sq_add_x(std::uint32_t sp_vx) {
        this->s.xmm[1] = scalar(sp_vx);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[1]);
    }
    bool speed_exceeds_max(std::uint32_t max_sp) {
        this->s.xmm[1] = scalar(max_sp);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool recompute_len_sq_hi_and_test(std::uint32_t vx, std::uint32_t vy, std::uint32_t vz) {
        this->s.xmm[3] = scalar(vy);
        this->s.xmm[2] = scalar(vz);
        this->s.xmm[0] = scalar(vx);
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[3]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[3] = this->s.xmm[2];
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[4]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[2]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[3]);
        return ucomiss_xmm0_xmm7();
    }
    std::uint32_t mul_xmm2_xmm0(std::uint32_t v) {
        this->s.xmm[2] = _mm_mul_ss(scalar(v), this->s.xmm[0]);
        return scalar_bits(this->s.xmm[2]);
    }
    std::uint32_t mul_xmm0_xmm1(std::uint32_t v) {
        this->s.xmm[0] = _mm_mul_ss(scalar(v), this->s.xmm[1]);
        return scalar_bits(this->s.xmm[0]);
    }
    bool speed_below_min(std::uint32_t min_sp) {
        this->s.xmm[3] = scalar(min_sp);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[3]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool recompute_len_sq_lo_and_test(std::uint32_t vx, std::uint32_t vy, std::uint32_t vz) {
        this->s.xmm[2] = scalar(vy);
        this->s.xmm[1] = scalar(vz);
        this->s.xmm[0] = scalar(vx);
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[2]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[2] = this->s.xmm[1];
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[4]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[1]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
        return ucomiss_xmm0_xmm7();
    }
    std::uint32_t mul_xmm1_xmm0(std::uint32_t v) {
        this->s.xmm[1] = _mm_mul_ss(scalar(v), this->s.xmm[0]);
        return scalar_bits(this->s.xmm[1]);
    }
    void mul_lo_yz(std::uint32_t nvy, std::uint32_t nvz) {
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[0], scalar(nvy));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(nvz));
    }
    std::uint32_t mul_xmm0_xmm3(std::uint32_t v) {
        this->s.xmm[0] = _mm_mul_ss(scalar(v), this->s.xmm[3]);
        return scalar_bits(this->s.xmm[0]);
    }
    void finish(std::uint32_t frame, std::uint32_t pop_bytes) {
        this->gp[edi] = this->pop(0x2c3e1fu);
        this->gp[esi] = this->pop(0x2c3e20u);
        this->gp[ebp] = this->pop(0x2c3e21u);
        this->gp[ebx] = this->pop(0x2c3e22u);
        this->gp[esp] = this->flags.plus(this->gp[esp], frame, 4);
        this->ret(0x2c3e29u, pop_bytes);
        this->publish(0x2c3e29u);
    }

    // Exact per-site 0x24ffe0 wrappers invoked by systems.hpp
    std::uint32_t eval_max_speed_curve(std::uint32_t target) { return call_24ffe0(0x2c398du, 0x2c3992u, target); }
    std::uint32_t eval_max_accel_curve(std::uint32_t target) { return call_24ffe0(0x2c39a2u, 0x2c39a7u, target); }
    std::uint32_t eval_cohesion_str_curve(std::uint32_t props, std::uint32_t off, std::uint32_t target) {
        this->gp[esi] = this->flags.plus(props, off, 4);
        return call_24ffe0(0x2c39cdu, 0x2c39d2u, target);
    }
    std::uint32_t eval_cohesion_rad_curve(std::uint32_t target) { return call_24ffe0(0x2c39dfu, 0x2c39e4u, target); }
    std::uint32_t eval_align_w_curve(std::uint32_t props, std::uint32_t off, std::uint32_t target) {
        this->gp[esi] = this->flags.plus(props, off, 4);
        return call_24ffe0(0x2c39feu, 0x2c3a03u, target);
    }
    std::uint32_t eval_target_weight(std::uint32_t props, std::uint32_t off, std::uint32_t target) {
        this->gp[ebx] = this->gp[esp] + 0x70u;
        this->gp[esi] = props + off;
        return call_24ffe0(0x2c3a20u, 0x2c3a25u, target);
    }
    std::uint32_t eval_target_radius(std::uint32_t target) { return call_24ffe0(0x2c3a2eu, 0x2c3a33u, target); }
    std::uint32_t eval_avoid_dist(std::uint32_t props, std::uint32_t off, std::uint32_t target) {
        this->gp[ebx] = this->gp[esp] + 0x70u;
        this->gp[esi] = this->flags.plus(props, off, 4);
        return call_24ffe0(0x2c3b14u, 0x2c3b19u, target);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        switch (a) {
        case arg_head_init_read:
        case loop_head_read: this->gp[ebx] = v; break;
        case arg_def_init_read:
        case loop_def_read:
        case props_target_read: this->gp[ebp] = v; break;
        case def_props_read:
        case particle_table_read:
        case ctx_cached_particle_read:
        case ctx_owner_particle_read:
        case arg_target_ptr_read:
        case target_dsq_bits_read:
        case vel_x_copy_read:
        case vel_y_copy_read: this->gp[eax] = v; break;
        case def_flags_global_read:
        case def_flags_particle_read:
        case props_min_speed_read:
        case props_max_speed_read:
        case props_max_accel_read:
        case props_cohesion_str_read:
        case props_cohesion_rad_read:
        case props_align_w_read:
        case props_avoid_read: this->gp[esi] = v; break;
        case ctx_mask_global_read:
        case ctx_mask_reset_read:
        case ctx_mask_particle_read:
        case ctx_mask_post_eval_read:
        case accel_lsq_bits_read: this->gp[ecx] = v; break;
        case loop_next_handle_read: this->gp[edi] = v; break;
        case particle_data_read:
        case ctx_field2_particle_read:
        case particle_next_handle_read:
        case vel_z_copy_read: this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::particle_swarm_step_flocking::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route, class FindChild, class CohChild, class AlignChild, class AvoidChild>
bool bridge(State &s, Reference reference, Route route, FindChild find_child, CohChild coh_child,
            AlignChild align_child, AvoidChild avoid_child) {
    return run_owner(s, 0x2c3840u, 0x2c3e29u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) {
            return Adapter<State, Route, FindChild, CohChild, AlignChild, AvoidChild>(
                v, c, t, route, find_child, coh_child, align_child, avoid_child);
        });
}
} // namespace halo2::native_particle_swarm_step_flocking_detail
