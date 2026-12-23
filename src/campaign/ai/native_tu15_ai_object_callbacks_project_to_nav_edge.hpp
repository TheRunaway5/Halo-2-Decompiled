#pragma once
// Boundary adapter for AI nav-edge projection and clamping, 2A74C0.
#include "campaign/ai/native_tu15_ai_object_callbacks_project_to_nav_edge_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_ai_object_callbacks_project_to_nav_edge_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_sum_ss;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
namespace logic = halo2::native_ai_object_callbacks_project_to_nav_edge;
using Access = logic::ai_object_callbacks_project_to_nav_edge::Access;
using Outcome = logic::ai_object_callbacks_project_to_nav_edge::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_AI_OBJECT_CALLBACKS_PROJECT_TO_NAV_EDGE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_AI_OBJECT_CALLBACKS_PROJECT_TO_NAV_EDGE"); return v; }
enum Branch : unsigned { invalid_edge_or_normal, facing_rejected, zero_length_edge, projected, branch_count };
static_assert(unsigned(Outcome::projected) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"AI object callbacks project to nav edge"}; return v; }

inline constexpr std::uint32_t sites[]{
    0x2a74c5u, 0x2a74d0u, 0x2a74dau,
    0x2a74f8u, 0x2a7503u, 0x2a7507u,
    0x2a7514u, 0x2a751au, 0x2a7520u, 0x2a7526u, 0x2a7530u, 0x2a7536u,
    0x2a773bu, 0x2a754cu,
    0x2a7550u, 0x2a7558u, 0x2a755cu, 0x2a7560u, 0x2a7562u, 0x2a7566u, 0x2a7569u,
    0x2a756cu, 0x2a7572u, 0x2a7578u, 0x2a757eu,
    0x2a7588u, 0x2a758du, 0x2a7594u,
    0x2a759au, 0x2a759fu, 0x2a75a4u,
    0x2a75aau, 0x2a75afu, 0x2a75b8u,
    0x2a75c9u,
    0x2a75d5u, 0x2a75d9u, 0x2a75deu, 0x2a75e3u, 0x2a75e8u, 0x2a75ecu,
    0x2a75f1u, 0x2a75f7u, 0x2a75fdu, 0x2a7601u,
    0x2a762du, 0x2a7635u,
    0x2a7638u, 0x2a7641u,
    0x2a764bu, 0x2a7651u, 0x2a7657u, 0x2a7665u, 0x2a766bu, 0x2a7678u,
    0x2a7686u, 0x2a7693u, 0x2a769bu, 0x2a76a6u,
    0x2a76acu, 0x2a76c0u, 0x2a76c6u, 0x2a76d9u,
    0x2a76dcu,
    0x2a76e6u, 0x2a76eeu, 0x2a76f7u,
    0x2a76fcu, 0x2a7702u, 0x2a7708u,
    0x2a7710u, 0x2a7714u, 0x2a7718u, 0x2a771au, 0x2a771eu, 0x2a7721u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_pos_z_w) + 1u);

template<class State, class Child>
struct Adapter : Port<State> {
    Child child;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Child ch)
        : Port<State>(s, c, t, {}), child(ch) {}
    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return off + this->gp[esp]; }
    std::uint8_t bl_val() const { return static_cast<std::uint8_t>(this->gp[ebx]); }
    std::uint8_t dl_val() const { return static_cast<std::uint8_t>(this->gp[edx]); }
    static __m128 from_bits(std::uint32_t b) { return _mm_set_ss(std::bit_cast<float>(b)); }
    std::uint32_t xmm0_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[0])); }
    std::uint32_t xmm5_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[5])); }
    std::uint32_t xmm6_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[6])); }
    std::uint32_t xmm7_bits() const { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(this->s.xmm[7])); }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        switch (a) {
        case Access::arg_mesh_r: this->gp[ebp] = v; break;
        case Access::arg_facing_obj_r: case Access::facing_obj_reload_r:
        case Access::arg_out_norm_r: case Access::edges_ptr_r: case Access::verts_ptr_r:
        case Access::arg_query_pos_r: case Access::arg_out_clamp_r: case Access::arg_out_pos_r:
            this->gp[eax] = v; break;
        case Access::facing_tag_idx_r:
            this->gp[eax] = (this->gp[eax] & ~0xffffu) | (v & 0xffffu); break;
        case Access::norm_x_r: case Access::norm_z_r: case Access::v0_idx_r:
        case Access::v1_idx_r: case Access::arg_side_check_r: case Access::proj_reload_y_r:
            this->gp[ecx] = v; break;
        case Access::norm_y_r: case Access::proj_reload_x_r: case Access::proj_reload_z_r:
            this->gp[edx] = v; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void enter_prologue() {
        this->gp[esp] = this->flags.minus(this->gp[esp], 0x24u, 4);
        this->push(0x2a74c3u, this->gp[ebx]);
        this->push(0x2a74c4u, this->gp[ebp]);
    }
    void save_esi_and_clear_bl(std::uint32_t) {
        this->push(0x2a74c9u, this->gp[esi]);
        this->gp[esi] = this->gp[eax];
        const std::uint32_t bl = this->flags.logic((this->gp[ebx] & 0xffu) ^ (this->gp[ebx] & 0xffu), 1);
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (bl & 0xffu);
    }
    bool test_edge_idx_neg() {
        this->flags.logic(this->gp[esi] & this->gp[esi], 4);
        return this->flags.sf != this->flags.of;
    }
    bool edge_idx_ge_count(std::uint32_t cnt) {
        this->flags.minus(this->gp[esi], cnt, 4);
        return this->flags.sf == this->flags.of;
    }
    bool call_compute_edge_normal() {
        this->gp[eax] = 0xcu + this->gp[esp];
        this->gp[ecx] = this->gp[esi];
        this->gp[edx] = this->gp[ebp];
        this->call_routed(child, 0x2a74ebu, 0x2a74f0u, logic::kComputeEdgeNormalTarget);
        this->flags.logic((this->gp[eax] & 0xffu) & (this->gp[eax] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool test_eax_and_push_edi(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        this->push(0x2a74feu, this->gp[edi]);
        return !this->flags.zf;
    }
    void set_ebx_from_eax() { this->gp[ebx] = this->gp[eax]; }
    void call_get_facing(std::uint16_t) {
        this->gp[edi] = 0x28u + this->gp[esp];
        this->call_routed(child, 0x2a750fu, 0x2a7514u, logic::kGetFacingVecTarget);
    }
    bool facing_dot_negative(std::uint32_t dz0, std::uint32_t dz1,
                             std::uint32_t dx0, std::uint32_t dx1,
                             std::uint32_t dy0, std::uint32_t dy1) {
        this->s.xmm[0] = ordered_mul_ss(from_bits(dz0), from_bits(dz1));
        this->s.xmm[1] = ordered_mul_ss(from_bits(dx0), from_bits(dx1));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[1] = ordered_mul_ss(from_bits(dy0), from_bits(dy1));
        this->s.xmm[0] = ordered_sum_ss(this->s.xmm[0], this->s.xmm[1]);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void set_bl(std::uint8_t v) { this->gp[ebx] = (this->gp[ebx] & ~0xffu) | v; }
    bool test_eax_nonzero(std::uint32_t v) {
        this->flags.logic(v & v, 4);
        return !this->flags.zf;
    }
    bool test_eax_only() {
        this->flags.logic(this->gp[eax] & this->gp[eax], 4);
        return !this->flags.zf;
    }
    std::uint32_t scale_edge_idx() {
        this->gp[esi] = this->flags.shift(this->gp[esi], 4u, 4);
        return this->gp[esi];
    }
    std::uint32_t set_edge_ptr(std::uint32_t off, std::uint32_t base) {
        this->gp[esi] = this->flags.plus(off, base, 4);
        return this->gp[esi];
    }
    std::uint32_t triple_v0(std::uint16_t v0) {
        this->gp[edx] = std::uint32_t(v0) * 3u;
        return this->gp[edx];
    }
    std::uint32_t set_v0_ptr(std::uint32_t verts, std::uint32_t v0_scaled) {
        this->gp[edi] = verts + v0_scaled * 4u;
        return this->gp[edi];
    }
    std::uint32_t calc_v1_ptr(std::uint32_t verts, std::uint16_t v1) {
        this->gp[ecx] = std::uint32_t(v1) * 3u;
        return verts + this->gp[ecx] * 4u;
    }
    std::uint32_t sub_v_and_set_v1(std::uint32_t a, std::uint32_t b, std::uint32_t v1_ptr) {
        this->s.xmm[0] = ordered_difference_ss(from_bits(a), from_bits(b));
        this->gp[eax] = v1_ptr;
        return xmm0_bits();
    }
    std::uint32_t sub_f32(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = ordered_difference_ss(from_bits(a), from_bits(b));
        return xmm0_bits();
    }
    std::uint32_t sub_f32_and_set_arg(std::uint32_t a, std::uint32_t b) {
        this->s.xmm[0] = ordered_difference_ss(from_bits(a), from_bits(b));
        this->gp[eax] = 0x1cu + this->gp[esp];
        return xmm0_bits();
    }
    bool call_normalize_and_check() {
        this->call_routed(child, 0x2a75beu, 0x2a75c3u, logic::kNormalizeVec3Target);
        this->s.xmm[4] = _mm_xor_ps(this->s.xmm[4], this->s.xmm[4]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        return this->flags.cf || this->flags.zf;
    }
    void project_and_clamp_t(std::uint32_t qy, std::uint32_t qz, std::uint32_t qv0z,
                             std::uint32_t qx, std::uint32_t qv0y,
                             std::uint32_t dz, std::uint32_t dy, std::uint32_t qv0x, std::uint32_t dx) {
        this->s.xmm[3] = from_bits(qy);
        this->s.xmm[1] = ordered_difference_ss(from_bits(qz), from_bits(qv0z));
        this->s.xmm[2] = from_bits(qx);
        this->s.xmm[3] = ordered_difference_ss(this->s.xmm[3], from_bits(qv0y));
        this->s.xmm[5] = from_bits(dz);
        this->s.xmm[6] = from_bits(dy);
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[2], from_bits(qv0x));
        this->s.xmm[7] = from_bits(dx);
        this->s.xmm[1] = ordered_mul_ss(this->s.xmm[1], this->s.xmm[5]);
        this->s.xmm[3] = ordered_mul_ss(this->s.xmm[3], this->s.xmm[6]);
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[3]);
        this->s.xmm[2] = ordered_mul_ss(this->s.xmm[2], this->s.xmm[7]);
        this->s.xmm[1] = ordered_sum_ss(this->s.xmm[1], this->s.xmm[2]);
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[1], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->s.xmm[1] = this->s.xmm[4];
        } else {
            this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
            if (!this->flags.cf && !this->flags.zf) this->s.xmm[1] = this->s.xmm[0];
        }
    }
    bool prep_side_check(std::uint32_t sc, std::uint32_t nx) {
        this->flags.logic(sc & sc, 4);
        this->s.xmm[3] = ordered_difference_ss(this->s.xmm[4], from_bits(nx));
        this->gp[edx] = (this->gp[edx] & ~0xffu) | 1u;
        return !this->flags.zf;
    }
    bool side_dot_le_zero(std::uint32_t sz0, std::uint32_t sz1, std::uint32_t sy0,
                          std::uint32_t sx0, std::uint32_t sx1, std::uint32_t slen) {
        this->s.xmm[2] = ordered_mul_ss(from_bits(sz0), from_bits(sz1));
        this->s.xmm[0] = ordered_mul_ss(from_bits(sy0), this->s.xmm[3]);
        this->s.xmm[2] = ordered_sum_ss(this->s.xmm[2], this->s.xmm[0]);
        this->s.xmm[0] = ordered_mul_ss(from_bits(sx0), from_bits(sx1));
        this->s.xmm[2] = ordered_sum_ss(this->s.xmm[2], this->s.xmm[0]);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[4], false);
        this->s.xmm[0] = from_bits(slen);
        return this->flags.cf || this->flags.zf;
    }
    void clear_cl() {
        const std::uint32_t v = this->flags.logic((this->gp[ecx] & 0xffu) ^ (this->gp[ecx] & 0xffu), 1);
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (v & 0xffu);
    }
    void set_cl_from_dl() { this->gp[ecx] = (this->gp[ecx] & ~0xffu) | (this->gp[edx] & 0xffu); }
    bool cmp_gt_xmm1(std::uint32_t sth) {
        this->s.xmm[2] = from_bits(sth);
        this->flags.scalar_compare(this->s.xmm[2], this->s.xmm[1], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool test_u8_mask(std::uint8_t v, std::uint8_t mask) {
        this->flags.logic(v & mask, 1);
        return !this->flags.zf;
    }
    void clamp_t_to_zero_set_bl() {
        this->s.xmm[1] = this->s.xmm[4];
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->gp[edx] & 0xffu);
    }
    bool test_cl_nonzero() {
        this->flags.logic((this->gp[ecx] & 0xffu) & (this->gp[ecx] & 0xffu), 1);
        return !this->flags.zf;
    }
    bool cmp_end_dist(std::uint32_t eth) {
        this->s.xmm[3] = from_bits(eth);
        this->s.xmm[2] = ordered_difference_ss(this->s.xmm[0], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[2], false);
        return !this->flags.cf && !this->flags.zf;
    }
    void clamp_t_to_len_set_bl() {
        this->s.xmm[1] = this->s.xmm[0];
        this->gp[ebx] = (this->gp[ebx] & ~0xffu) | (this->gp[edx] & 0xffu);
    }
    bool test_bl_nonzero() {
        this->flags.logic((this->gp[ebx] & 0xffu) & (this->gp[ebx] & 0xffu), 1);
        return !this->flags.zf;
    }
    void eval_projected_point(std::uint32_t px0, std::uint32_t py0, std::uint32_t pz0) {
        this->s.xmm[7] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[7], this->s.xmm[1]), from_bits(px0));
        this->s.xmm[6] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[6], this->s.xmm[1]), from_bits(py0));
        this->s.xmm[5] = ordered_sum_ss(ordered_mul_ss(this->s.xmm[5], this->s.xmm[1]), from_bits(pz0));
    }
    void finish_normal() {
        this->gp[edi] = this->pop(0x2a7724u);
        this->gp[esi] = this->pop(0x2a7725u);
        this->gp[ebp] = this->pop(0x2a7726u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x2a7729u);
        this->gp[esp] = this->flags.plus(this->gp[esp], 0x24u, 4);
        this->ret(0x2a772du, 24u);
        this->publish(0x2a772du);
    }
    void finish_early_no_edi() {
        this->gp[esi] = this->pop(0x2a7730u);
        this->gp[ebp] = this->pop(0x2a7731u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | (this->gp[ebx] & 0xffu);
        this->gp[ebx] = this->pop(0x2a7734u);
        this->gp[esp] = this->flags.plus(this->gp[esp], 0x24u, 4);
        this->ret(0x2a7738u, 24u);
        this->publish(0x2a7738u);
    }
    void finish_facing_rejected(std::uint8_t fl) {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | fl;
        this->gp[edi] = this->pop(0x2a773fu);
        this->gp[esi] = this->pop(0x2a7740u);
        this->gp[ebp] = this->pop(0x2a7741u);
        this->gp[ebx] = this->pop(0x2a7742u);
        this->gp[esp] = this->flags.plus(this->gp[esp], 0x24u, 4);
        this->ret(0x2a7746u, 24u);
        this->publish(0x2a7746u);
    }
    void run() {
        Memory<Adapter> memory{*this};
        this->reached(unsigned(logic::ai_object_callbacks_project_to_nav_edge::run(memory, *this)));
    }
};

template<class State, class Reference, class Child>
bool bridge(State &s, Reference reference, Child child) {
    return run_owner(s, 0x2a74c0u, 0x2a7746u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Child>(v, c, t, child); });
}
} // namespace halo2::native_ai_object_callbacks_project_to_nav_edge_detail
