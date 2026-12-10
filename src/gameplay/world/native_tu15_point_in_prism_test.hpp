#pragma once
// Boundary adapter for point-vs-convex-prism containment test, 24F090
// (native_tu15_point_in_prism_test_systems.hpp).
// ABI: EAX = prism_ptr, ECX = point_ptr, [ESP+4] = out_depth_ptr, [ESP+8] = out_plane_ptr -> AL, RET 8.
// HALO2_REFERENCE_POINT_IN_PRISM_TEST=1 restores the translated body.
// HALO2_VERIFY_POINT_IN_PRISM_TEST=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/world/native_tu15_point_in_prism_test_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_point_in_prism_test_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_point_in_prism_test;
using Access = logic::point_in_prism_test::Access;
using Outcome = logic::point_in_prism_test::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_POINT_IN_PRISM_TEST"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_POINT_IN_PRISM_TEST"); return v; }
enum Branch : unsigned {
    below_base_plane,
    above_top_plane,
    outside_polygon_edge,
    inside_zero_vertices,
    inside_polygon,
    branch_count,
};
static_assert(unsigned(Outcome::inside_polygon) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Point in prism test"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x24f090u, 0x24f095u,
    0x24f09au, 0x24f09fu,
    0x24f0abu, 0x24f0b0u,
    0x24f0bbu,
    0x24f0c4u,
    0x24f0ceu,
    0x24f0dcu,
    0x24f0eau, 0x24f0efu, 0x24f0f3u,
    0x24f0f9u, 0x24f102u, 0x24f107u,
    0x24f10du, 0x24f116u,
    0x24f11bu,
    0x24f129u, 0x24f130u,
    0x24f138u,
    0x24f13du,
    0x24f143u, 0x24f149u,
    0x24f160u, 0x24f164u,
    0x24f17bu, 0x24f181u,
    0x24f1abu, 0x24f1b0u,
    0x24f1b2u, 0x24f1b5u,
    0x24f1b8u, 0x24f1bbu,
    0x24f1beu, 0x24f1c3u, 0x24f1c8u,
    0x24f1cdu, 0x24f1d2u, 0x24f1dcu,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_depth_write) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t eax_val() const { return this->gp[eax]; }
    std::uint32_t ecx_val() const { return this->gp[ecx]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return scalar_bits(this->s.xmm[1]); }
    std::uint32_t sext16_u32(std::uint16_t v) const {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(v)));
    }

    void dot_yz(std::uint32_t ny, std::uint32_t py, std::uint32_t nz, std::uint32_t pz) {
        this->s.xmm[7] = _mm_mul_ss(scalar(ny), scalar(py));
        this->s.xmm[0] = _mm_mul_ss(scalar(nz), scalar(pz));
        this->s.xmm[6] = _mm_xor_ps(this->s.xmm[6], this->s.xmm[6]);
        this->s.xmm[7] = _mm_add_ss(this->s.xmm[7], this->s.xmm[0]);
    }
    void alloc_frame(std::uint32_t bytes) { this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4); }
    bool finish_dist_and_is_neg(std::uint32_t nx, std::uint32_t px, std::uint32_t pd) {
        this->s.xmm[0] = _mm_mul_ss(scalar(nx), scalar(px));
        this->s.xmm[7] = _mm_add_ss(this->s.xmm[7], this->s.xmm[0]);
        this->s.xmm[7] = _mm_sub_ss(this->s.xmm[7], scalar(pd));
        this->flags.scalar_compare(this->s.xmm[7], this->s.xmm[6], false);
        return this->flags.cf;
    }
    void push_ebp() { this->push(0x24f0c3u, this->gp[ebp]); }
    bool is_above_height(std::uint32_t height) {
        this->s.xmm[0] = scalar(height);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[7], false);
        return this->flags.cf || this->flags.zf;
    }
    void negate_dist(std::uint16_t proj_axis) {
        this->gp[edx] = sext16_u32(proj_axis);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[6], this->s.xmm[7]);
    }
    void project_x(std::uint32_t nx, std::uint32_t px) {
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[0], scalar(nx));
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], scalar(px));
    }
    void project_y(std::uint32_t ny, std::uint32_t py) {
        this->s.xmm[1] = _mm_mul_ss(scalar(ny), this->s.xmm[0]);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], scalar(py));
    }
    void project_z(std::uint32_t nz, std::uint32_t pz) {
        this->s.xmm[1] = _mm_mul_ss(scalar(nz), this->s.xmm[0]);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], scalar(pz));
    }
    std::uint32_t compute_axis_table_offset(std::uint8_t mirror) {
        this->gp[ecx] = std::uint32_t(mirror);
        this->gp[ecx] = this->gp[ecx] + this->gp[edx] * 2u;
        this->gp[ecx] = this->gp[ecx] + this->gp[ecx] * 2u;
        this->gp[ecx] = this->flags.shift(this->gp[ecx], 1u, 4);
        return this->gp[ecx];
    }
    void push_esi() { this->push(0x24f137u, this->gp[esi]); }
    bool test_vertex_count(std::uint32_t vc) {
        this->flags.logic(vc & vc, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void set_proj_uv_and_push_edi(std::uint32_t pu, std::uint32_t pv) {
        this->s.xmm[4] = scalar(pu);
        this->s.xmm[5] = scalar(pv);
        this->push(0x24f14fu, this->gp[edi]);
    }
    void begin_edge_loop(std::uint32_t verts_ptr) {
        this->gp[ecx] = 1u;
        this->gp[edi] = verts_ptr;
    }
    std::uint32_t compute_next_vertex_and_d0(std::uint32_t v0u, std::uint32_t v0v) {
        this->s.xmm[2] = scalar(v0u);
        this->s.xmm[1] = scalar(v0v);
        this->gp[edx] = this->flags.logic(this->gp[edx] ^ this->gp[edx], 4);
        this->flags.minus(this->gp[ecx], this->gp[esi], 4);
        this->gp[edx] = (this->gp[edx] & ~0xffu) | (this->flags.sf == this->flags.of ? 1u : 0u);
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[4]);
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[5]);
        this->gp[edx] = this->flags.increment(this->gp[edx], 4, true);
        this->gp[edx] = this->flags.logic(this->gp[edx] & this->gp[ecx], 4);
        return this->gp[edx];
    }
    bool is_outside_edge(std::uint32_t v1u, std::uint32_t v1v) {
        this->s.xmm[3] = _mm_sub_ss(scalar(v1u), this->s.xmm[4]);
        this->s.xmm[0] = _mm_sub_ss(scalar(v1v), this->s.xmm[5]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[2]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[3]);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[6], this->s.xmm[0], false);
        return !this->flags.cf && !this->flags.zf;
    }
    bool advance_edge_loop() {
        this->gp[edi] = this->flags.plus(this->gp[edi], 8u, 4);
        this->gp[ecx] = this->flags.increment(this->gp[ecx], 4, false);
        this->gp[edx] = this->gp[ecx] - 1u;
        this->flags.minus(this->gp[edx], this->gp[esi], 4);
        return this->flags.sf != this->flags.of;
    }
    void set_ecx_out_plane(std::uint32_t p) { this->gp[ecx] = p; }
    void compute_top_plane_d(std::uint32_t od, std::uint32_t oh) {
        this->s.xmm[0] = _mm_add_ss(scalar(od), scalar(oh));
    }
    void pop_edi_sub_depth_pop_esi(std::uint32_t oh2) {
        this->s.xmm[0] = scalar(oh2);
        this->gp[edi] = this->pop(0x24f1d6u);
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], this->s.xmm[7]);
        this->gp[esi] = this->pop(0x24f1dbu);
    }
    void finish_true(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->gp[ebp] = this->pop(0x24f1e2u);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x24f1e6u, ret_pop);
        this->publish(0x24f1e6u);
    }
    void finish_false_edge(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[edi] = this->pop(0x24f1e9u);
        this->gp[esi] = this->pop(0x24f1eau);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(al ^ al, 1));
        this->gp[eax] = (this->gp[eax] & ~0xffu) | z;
        this->gp[ebp] = this->pop(0x24f1edu);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x24f1f1u, ret_pop);
        this->publish(0x24f1f1u);
    }
    void finish_false_height(std::uint32_t bytes, std::uint32_t ret_pop) {
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(al ^ al, 1));
        this->gp[eax] = (this->gp[eax] & ~0xffu) | z;
        this->gp[ebp] = this->pop(0x24f1f6u);
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x24f1fau, ret_pop);
        this->publish(0x24f1fau);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_out_plane_read) this->gp[ebp] = value;
        else if (a == prism_proj_axis_read || a == table_u_axis_read)
            this->gp[edx] = sext16_u32(std::uint16_t(value));
        else if (a == table_v_axis_read)
            this->gp[ecx] = sext16_u32(std::uint16_t(value));
        else if (a == prism_vcount_read)
            this->gp[esi] = value;
        else if (a == out_nx_src_read || a == out_ny_src_read || a == out_nz_src_read)
            this->gp[edx] = value;
        else if (a == arg_out_depth_read)
            this->gp[eax] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::point_in_prism_test::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x24f090u, 0x24f1fau, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_point_in_prism_test_detail
