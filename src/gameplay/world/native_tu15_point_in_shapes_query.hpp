#pragma once
// Boundary adapter for point-vs-physics-shapes deepest containment query, 24F200
// (native_tu15_point_in_shapes_query_systems.hpp).
// ABI: [ESP+4] = shapes_ptr, [ESP+8] = point_ptr, [ESP+0xC] = out_hit_ptr -> AL, RET 12.
// HALO2_REFERENCE_POINT_IN_SHAPES_QUERY=1 restores the translated body.
// HALO2_VERIFY_POINT_IN_SHAPES_QUERY=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/world/native_tu15_point_in_shapes_query_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/native_tu15_x87_helpers.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_point_in_shapes_query_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_point_in_shapes_query;
using Access = logic::point_in_shapes_query::Access;
using Outcome = logic::point_in_shapes_query::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_POINT_IN_SHAPES_QUERY"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_POINT_IN_SHAPES_QUERY"); return v; }
enum Branch : unsigned {
    no_hit,
    hit_sphere_nonzero_dist,
    hit_sphere_zero_dist,
    hit_capsule,
    hit_prism,
    branch_count,
};
static_assert(unsigned(Outcome::hit_prism) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Point in shapes query"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }
inline long double ext_f32(std::uint32_t bits) { return physics_step_detail::ext(std::bit_cast<float>(bits)); }
inline std::uint32_t sext16(std::uint16_t v) { return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(v))); }

inline constexpr std::uint32_t sites[]{
    0x24f203u,
    0x24f212u, 0x24f216u, 0x24f21au,
    0x24f222u, 0x24f22eu, 0x24f231u,
    0x24f253u,
    0x24f257u, 0x24f25bu,
    0x24f260u, 0x24f265u,
    0x24f26au, 0x24f26fu,
    0x24f291u,
    0x24f2a0u,
    0x24f2acu, 0x24f2b2u,
    0x24f2b6u, 0x24f2bcu, 0x24f2c2u,
    0x24f2ccu, 0x24f2ecu,
    0x24f2f7u, 0x24f300u,
    0x24f306u, 0x24f313u,
    0x24f320u, 0x24f325u,
    0x24f32bu,
    0x24f334u, 0x24f33au, 0x24f340u,
    0x24f35fu, 0x24f36fu,
    0x24f388u,
    0x24f3a1u,
    0x24f3a7u,
    0x24f3aeu, 0x24f3b2u, 0x24f3b6u,
    0x24f3bau, 0x24f3beu,
    0x24f3c2u, 0x24f3c6u, 0x24f3cau,
    0x24f3d0u, 0x24f3d4u, 0x24f3d8u,
    0x24f3dcu, 0x24f3e1u,
    0x24f3eau,
    0x24f3f9u,
    0x24f407u,
    0x24f40bu, 0x24f40fu,
    0x24f418u, 0x24f41au, 0x24f41eu,
    0x24f421u, 0x24f42bu,
    0x24f42eu, 0x24f432u, 0x24f437u,
    0x24f46au, 0x24f46cu,
    0x24f46eu, 0x24f471u,
    0x24f474u, 0x24f477u,
    0x24f47au, 0x24f47du,
    0x24f480u, 0x24f483u,
    0x24f486u, 0x24f48au,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::hdr_w_write) + 1u);

template<class State, class CapsuleTest, class PrismTest> struct Adapter : Port<State> {
    CapsuleTest &capsule_test;
    PrismTest &prism_test;
    std::uint32_t prism_ptr_{};
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, CapsuleTest &ct, PrismTest &pt)
        : Port<State>(s, c, t, {}), capsule_test(ct), prism_test(pt) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t ebp_val() const { return this->gp[ebp]; }
    std::uint32_t ebx_val() const { return this->gp[ebx]; }
    std::uint16_t ebp_u16() const { return std::uint16_t(this->gp[ebp] & 0xffffu); }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return scalar_bits(this->s.xmm[1]); }
    std::uint32_t xmm2_bits() const { return scalar_bits(this->s.xmm[2]); }
    std::uint32_t xmm3_bits() const { return scalar_bits(this->s.xmm[3]); }
    void set_xmm0(std::uint32_t b) { this->s.xmm[0] = scalar(b); }

    void alloc_frame(std::uint32_t bytes) { this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4); }
    void prolog_and_init(std::uint32_t min_d) {
        this->s.xmm[0] = scalar(min_d);
        this->push(0x24f20bu, this->gp[ebx]);
        this->push(0x24f20cu, this->gp[ebp]);
        this->gp[edx] = this->flags.logic(this->gp[edx] | 0xffffffffu, 4);
        this->push(0x24f210u, this->gp[esi]);
        this->push(0x24f211u, this->gp[edi]);
    }
    void zero_ebp() { this->gp[ebp] = this->flags.logic(this->gp[ebp] ^ this->gp[ebp], 4); }
    std::uint32_t compute_count_ptr(std::uint32_t shapes) {
        this->gp[eax] = sext16(std::uint16_t(this->gp[ebp] & 0xffffu));
        this->gp[eax] = shapes + this->gp[eax] * 2u;
        this->gp[ebx] = this->flags.logic(this->gp[ebx] ^ this->gp[ebx], 4);
        return this->gp[eax];
    }
    bool cmp_cat_count_gt_zero(std::uint16_t cnt) {
        this->flags.minus(cnt, std::uint16_t(this->gp[ebx] & 0xffffu), 2);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    bool is_cat_zero(std::uint16_t cat) {
        this->flags.logic(cat & cat, 2);
        return this->flags.zf;
    }
    bool is_cat_one(std::uint16_t cat) {
        this->flags.minus(cat, 1u, 2);
        return this->flags.zf;
    }
    bool is_cat_two(std::uint16_t cat) {
        this->flags.minus(cat, 2u, 2);
        return this->flags.zf;
    }
    std::uint32_t compute_sphere_ptr(std::uint32_t shapes, std::uint32_t off, std::uint32_t shift) {
        this->gp[ecx] = sext16(std::uint16_t(this->gp[ebx] & 0xffffu));
        this->gp[ecx] = this->flags.shift(this->gp[ecx], shift, 4);
        this->gp[eax] = off + this->gp[ecx] + shapes;
        return this->gp[eax];
    }
    bool sphere_dist_check(std::uint32_t px, std::uint32_t cx, std::uint32_t pz, std::uint32_t cz,
                           std::uint32_t py, std::uint32_t cy, std::uint32_t rad) {
        this->s.xmm[1] = _mm_sub_ss(scalar(px), scalar(cx));
        this->s.xmm[2] = _mm_sub_ss(scalar(pz), scalar(cz));
        this->s.xmm[4] = _mm_sub_ss(scalar(py), scalar(cy));
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[2]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[4]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[3] = scalar(rad);
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[3]);
        this->flags.scalar_compare(this->s.xmm[5], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    std::uint32_t x87_sqrt_spill(std::uint32_t dsq) {
        this->s.fp.push(ext_f32(dsq));
        this->s.fp.status &= ~0x200u;
        this->s.fp.st(0) = native_tu15_x87::root(this->s.fp.st(0));
        const std::uint32_t out = native_tu15_x87::single_spill(this->s.fp.st(0), this->s.fp.status);
        this->s.fp.pop();
        return out;
    }
    bool x87_dist_gt_zero(std::uint32_t zb, std::uint32_t d_xmm5, std::uint32_t d_x87) {
        this->s.fp.push(ext_f32(zb));
        this->s.fp.status &= ~0x200u;
        this->s.xmm[5] = scalar(d_xmm5);
        this->s.fp.push(ext_f32(d_x87));
        this->s.fp.status &= ~0x200u;
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.status &= ~0x200u;
        this->s.fp.pop();
        return !this->flags.cf && !this->flags.zf;
    }
    void sphere_normalize_nonzero(std::uint32_t one_b) {
        this->s.xmm[0] = _mm_div_ss(scalar(one_b), this->s.xmm[5]);
        this->s.xmm[3] = this->s.xmm[0];
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->s.xmm[3] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[4]);
        this->s.xmm[2] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[0]);
    }
    void sphere_fallback_zup(std::uint32_t one_b) {
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[2] = scalar(one_b);
        this->s.xmm[3] = this->s.xmm[1];
    }
    void sphere_plane_z(std::uint32_t cz) {
        this->s.xmm[0] = _mm_mul_ss(scalar(cz), this->s.xmm[2]);
    }
    void sphere_plane_xy_rad(std::uint32_t cy, std::uint32_t cx, std::uint32_t rad) {
        this->s.xmm[2] = _mm_mul_ss(scalar(cy), this->s.xmm[3]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
        this->s.xmm[2] = _mm_mul_ss(scalar(cx), this->s.xmm[1]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[2]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], scalar(rad));
    }
    void sphere_depth(std::uint32_t rad) {
        this->s.xmm[0] = _mm_sub_ss(scalar(rad), this->s.xmm[5]);
    }
    std::uint32_t compute_capsule_ptr(std::uint32_t shapes, std::uint32_t off, std::uint32_t stride) {
        this->gp[eax] = sext16(std::uint16_t(this->gp[ebx] & 0xffffu));
        this->gp[eax] = this->flags.product(this->gp[eax], stride);
        this->gp[edx] = this->gp[esp] + 0x10u;
        this->gp[esi] = off + this->gp[eax] + shapes;
        return this->gp[esi];
    }
    bool call_capsule_test(std::uint32_t, std::uint32_t) {
        this->push(0x24f363u, this->gp[edx]);
        this->gp[edi] = this->gp[esp] + 0x30u;
        this->call(0x24f368u, 0x24f36du, 0x24eee0u, capsule_test);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    std::uint32_t prepare_prism_call_and_push_plane(std::uint32_t shapes, std::uint32_t off, std::uint32_t stride) {
        this->gp[eax] = sext16(std::uint16_t(this->gp[ebx] & 0xffffu));
        this->gp[eax] = this->flags.product(this->gp[eax], stride);
        this->gp[ecx] = this->gp[esp] + 0x2cu;
        this->push(0x24f387u, this->gp[ecx]);
        prism_ptr_ = off + this->gp[eax] + shapes;
        return this->gp[esp] + 0x58u;
    }
    bool call_prism_test(std::uint32_t) {
        this->gp[edx] = this->gp[esp] + 0x14u;
        this->push(0x24f390u, this->gp[edx]);
        this->gp[eax] = prism_ptr_;
        this->call(0x24f398u, 0x24f39du, 0x24f090u, prism_test);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    bool is_depth_greater(std::uint32_t cur_best) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(cur_best), false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool advance_inner(std::uint16_t lim) {
        this->gp[ebx] = this->flags.increment(this->gp[ebx], 4, false);
        this->flags.minus(std::uint16_t(this->gp[ebx] & 0xffffu), lim, 2);
        return this->flags.sf != this->flags.of;
    }
    bool advance_outer(std::uint32_t cat_cnt) {
        this->gp[ebp] = this->flags.increment(this->gp[ebp], 4, false);
        this->flags.minus(std::uint16_t(this->gp[ebp] & 0xffffu), std::uint16_t(cat_cnt), 2);
        return this->flags.sf != this->flags.of;
    }
    bool is_no_hit(std::uint32_t best_type, std::uint16_t inv) {
        this->flags.minus(std::uint16_t(best_type & 0xffffu), inv, 2);
        return this->flags.zf;
    }
    std::uint32_t set_edi_out_plane(std::uint32_t p, std::uint32_t fdepth) {
        this->s.xmm[0] = scalar(fdepth);
        this->gp[edi] = p;
        return p;
    }
    void sext_best_type_sub0(std::uint32_t best_type) {
        this->gp[ecx] = sext16(std::uint16_t(best_type & 0xffffu));
        this->gp[ecx] = this->flags.minus(this->gp[ecx], 0u, 4);
    }
    std::uint32_t resolve_winner_header_ptr(std::uint32_t sph_off, std::uint32_t sph_shift,
                                            std::uint32_t cap_off, std::uint32_t cap_stride,
                                            std::uint32_t prs_off, std::uint32_t prs_stride) {
        if (this->flags.zf) {
            this->gp[edx] = sext16(std::uint16_t(this->gp[edx] & 0xffffu));
            this->gp[edx] = this->flags.shift(this->gp[edx], sph_shift, 4);
            this->gp[ecx] = sph_off + this->gp[edx] + this->gp[esi];
            return this->gp[ecx];
        }
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        if (this->flags.zf) {
            this->gp[edx] = sext16(std::uint16_t(this->gp[edx] & 0xffffu));
            this->gp[edx] = this->flags.product(this->gp[edx], cap_stride);
            this->gp[ecx] = cap_off + this->gp[edx] + this->gp[esi];
            return this->gp[ecx];
        }
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, true);
        if (this->flags.zf) {
            this->gp[ecx] = sext16(std::uint16_t(this->gp[edx] & 0xffffu));
            this->gp[ecx] = this->flags.product(this->gp[ecx], prs_stride);
            this->gp[ecx] = prs_off + this->gp[ecx] + this->gp[esi];
            return this->gp[ecx];
        }
        return 0u;
    }
    void finish_true(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[edi] = this->pop(0x24f48eu);
        this->gp[esi] = this->pop(0x24f48fu);
        this->gp[ebp] = this->pop(0x24f490u);
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->gp[ebx] = this->pop(0x24f493u);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x24f497u, ret_pop);
        this->publish(0x24f497u);
    }
    void finish_false(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[edi] = this->pop(0x24f49au);
        this->gp[esi] = this->pop(0x24f49bu);
        this->gp[ebp] = this->pop(0x24f49cu);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(al ^ al, 1));
        this->gp[eax] = (this->gp[eax] & ~0xffu) | z;
        this->gp[ebx] = this->pop(0x24f49fu);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x24f4a3u, ret_pop);
        this->publish(0x24f4a3u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_shapes_outer_read || a == arg_shapes_after_cap_read) this->gp[esi] = value;
        else if (a == arg_pt_sphere_read || a == arg_pt_prism_read || a == best_src_nx_read ||
                 a == best_src_d_read || a == local_best_type_final_read)
            this->gp[ecx] = value;
        else if (a == arg_pt_cap_read || a == best_src_nz_read || a == arg_out_hit_read)
            this->gp[eax] = value;
        else if (a == best_src_ny_read || a == local_count_ptr_reload_read || a == local_best_idx_reload_read ||
                 a == hdr_d0_read || a == hdr_d1_read || a == hdr_d2_read)
            this->gp[edx] = value;
        else if (a == final_nx_read || a == final_ny_read || a == final_nz_read || a == final_d_read)
            this->gp[ebx] = value;
        else if (a == hdr_b0_read || a == hdr_b1_read)
            this->gp[edx] = (this->gp[edx] & ~0xffu) | (value & 0xffu);
        else if (a == hdr_w_read)
            this->gp[ecx] = (this->gp[ecx] & ~0xffffu) | (value & 0xffffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::point_in_shapes_query::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class CapsuleTest, class PrismTest>
bool bridge(State &s, Reference reference, CapsuleTest capsule_test, PrismTest prism_test) {
    return run_owner(s, 0x24f200u, 0x24f4a3u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, CapsuleTest, PrismTest>(v, c, t, capsule_test, prism_test); });
}
} // namespace halo2::native_point_in_shapes_query_detail
