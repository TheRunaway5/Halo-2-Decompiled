#pragma once
// Boundary adapter for point-vs-capsule containment test, 24EEE0
// (native_tu15_point_in_capsule_test_systems.hpp).
// ABI: EAX = point_ptr, ESI = capsule_ptr, EDI = out_plane_ptr, [ESP+4] = out_depth_ptr -> AL, RET 4.
// HALO2_REFERENCE_POINT_IN_CAPSULE_TEST=1 restores the translated body.
// HALO2_VERIFY_POINT_IN_CAPSULE_TEST=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/world/native_tu15_point_in_capsule_test_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_point_in_capsule_test_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_point_in_capsule_test;
using Access = logic::point_in_capsule_test::Access;
using Outcome = logic::point_in_capsule_test::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_POINT_IN_CAPSULE_TEST"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_POINT_IN_CAPSULE_TEST"); return v; }
enum Branch : unsigned {
    below_base_plane,
    above_top_plane,
    outside_radius,
    inside_projected_normal,
    inside_projected_z_fallback,
    inside_zero_axis_normal,
    inside_zero_axis_z_fallback,
    branch_count,
};
static_assert(unsigned(Outcome::inside_zero_axis_z_fallback) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Point in capsule test"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }

inline constexpr std::uint32_t sites[]{
    0x24eee3u, 0x24eee8u,
    0x24eeedu, 0x24eef2u,
    0x24eef7u, 0x24eefcu,
    0x24ef01u, 0x24ef05u,
    0x24ef16u,
    0x24ef23u,
    0x24ef2au, 0x24ef2fu, 0x24ef35u,
    0x24ef41u, 0x24ef46u, 0x24ef4bu,
    0x24ef73u,
    0x24efb8u,
    0x24efc1u, 0x24efc6u, 0x24efd2u,
    0x24efebu, 0x24efefu, 0x24eff4u,
    0x24effbu, 0x24effeu,
    0x24f004u, 0x24f006u, 0x24f00au, 0x24f00du,
    0x24f023u, 0x24f027u, 0x24f02cu, 0x24f034u,
    0x24f039u, 0x24f03eu,
    0x24f043u, 0x24f048u,
    0x24f04du,
    0x24f055u, 0x24f05au,
    0x24f062u, 0x24f067u,
    0x24f06cu, 0x24f075u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::out_depth_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t eax_val() const { return this->gp[eax]; }
    std::uint32_t esi_val() const { return this->gp[esi]; }
    std::uint32_t edi_val() const { return this->gp[edi]; }
    std::uint32_t xmm1_bits() const { return scalar_bits(this->s.xmm[1]); }
    std::uint32_t xmm2_bits() const { return scalar_bits(this->s.xmm[2]); }
    std::uint32_t xmm3_bits() const { return scalar_bits(this->s.xmm[3]); }
    void set_xmm1(std::uint32_t b) { this->s.xmm[1] = scalar(b); }

    void alloc_frame(std::uint32_t bytes) { this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4); }
    void compute_dy(std::uint32_t py, std::uint32_t oy) { this->s.xmm[2] = _mm_sub_ss(scalar(py), scalar(oy)); }
    void compute_dz(std::uint32_t pz, std::uint32_t oz) { this->s.xmm[3] = _mm_sub_ss(scalar(pz), scalar(oz)); }
    void set_axis_yz(std::uint32_t az, std::uint32_t ay) {
        this->s.xmm[0] = scalar(az);
        this->s.xmm[4] = scalar(ay);
    }
    void compute_dx_and_partial_dot(std::uint32_t px, std::uint32_t ox) {
        this->s.xmm[1] = _mm_sub_ss(scalar(px), scalar(ox));
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[2]);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[3]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[4]);
    }
    bool finish_dot_and_is_lt_zero(std::uint32_t ax, std::uint32_t zero_b) {
        this->s.xmm[4] = _mm_mul_ss(scalar(ax), this->s.xmm[1]);
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], this->s.xmm[4]);
        this->flags.scalar_compare(this->s.xmm[0], scalar(zero_b), false);
        return this->flags.cf;
    }
    bool axis_len_sq_lt_dot(std::uint32_t ay, std::uint32_t az, std::uint32_t ax) {
        this->s.xmm[6] = scalar(ay);
        this->s.xmm[5] = scalar(az);
        this->s.xmm[4] = scalar(ax);
        this->s.xmm[7] = _mm_mul_ss(this->s.xmm[6], this->s.xmm[6]);
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[4], this->s.xmm[4]);
        this->s.xmm[6] = this->s.xmm[5];
        this->s.xmm[4] = _mm_add_ss(this->s.xmm[4], this->s.xmm[7]);
        this->s.xmm[6] = _mm_mul_ss(this->s.xmm[6], this->s.xmm[5]);
        this->s.xmm[4] = _mm_add_ss(this->s.xmm[4], this->s.xmm[6]);
        this->flags.scalar_compare(this->s.xmm[4], this->s.xmm[0], false);
        return this->flags.cf;
    }
    bool is_outside_radius(std::uint32_t rad) {
        this->s.xmm[5] = scalar(rad);
        this->s.xmm[6] = _mm_mul_ss(this->s.xmm[3], this->s.xmm[3]);
        this->s.xmm[7] = _mm_mul_ss(this->s.xmm[2], this->s.xmm[2]);
        this->s.xmm[6] = _mm_add_ss(this->s.xmm[6], this->s.xmm[7]);
        this->s.xmm[7] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[1]);
        this->s.xmm[6] = _mm_add_ss(this->s.xmm[6], this->s.xmm[7]);
        this->s.xmm[7] = _mm_mul_ss(this->s.xmm[0], this->s.xmm[0]);
        this->s.xmm[6] = _mm_mul_ss(this->s.xmm[6], this->s.xmm[4]);
        this->s.xmm[6] = _mm_sub_ss(this->s.xmm[6], this->s.xmm[7]);
        this->s.xmm[7] = _mm_mul_ss(this->s.xmm[5], this->s.xmm[5]);
        this->s.xmm[7] = _mm_mul_ss(this->s.xmm[7], this->s.xmm[4]);
        this->flags.scalar_compare(this->s.xmm[7], this->s.xmm[6], false);
        return this->flags.cf || this->flags.zf;
    }
    bool is_axis_len_sq_le_zero(std::uint32_t zero_b) {
        this->flags.scalar_compare(this->s.xmm[4], scalar(zero_b), false);
        return this->flags.cf || this->flags.zf;
    }
    void project_radial(std::uint32_t ay, std::uint32_t az, std::uint32_t ax) {
        this->s.xmm[5] = scalar(ay);
        this->s.xmm[6] = scalar(az);
        this->s.xmm[0] = _mm_div_ss(this->s.xmm[0], this->s.xmm[4]);
        this->s.xmm[4] = _mm_mul_ss(this->s.xmm[0], scalar(ax));
        this->s.xmm[5] = _mm_mul_ss(this->s.xmm[5], this->s.xmm[0]);
        this->s.xmm[6] = _mm_mul_ss(this->s.xmm[6], this->s.xmm[0]);
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], this->s.xmm[4]);
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[5]);
        this->s.xmm[3] = _mm_sub_ss(this->s.xmm[3], this->s.xmm[6]);
    }
    void set_eax_out_plane(std::uint32_t p) { this->gp[eax] = p; }
    bool normalize_and_is_zero(std::uint32_t out_plane, std::uint32_t target) {
        this->gp[eax] = out_plane;
        this->call_routed(route, 0x24f012u, 0x24f017u, target);
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[1], true);
        const std::uint8_t ah = std::uint8_t((this->flags.bits() | 2u) & 0xffu);
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (std::uint32_t(ah) << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return !this->flags.pf;
    }
    void plane_d_z(std::uint32_t oz, std::uint32_t nz) {
        this->s.xmm[1] = _mm_mul_ss(scalar(oz), scalar(nz));
    }
    void plane_d_y(std::uint32_t oy, std::uint32_t ny) {
        this->s.xmm[2] = _mm_mul_ss(scalar(oy), scalar(ny));
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[2]);
    }
    void plane_d_x_and_rad(std::uint32_t ox, std::uint32_t nx, std::uint32_t rad) {
        this->s.xmm[2] = _mm_mul_ss(scalar(ox), scalar(nx));
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], this->s.xmm[2]);
        this->s.xmm[1] = _mm_add_ss(this->s.xmm[1], scalar(rad));
    }
    void compute_depth(std::uint32_t rad) {
        this->s.xmm[1] = _mm_sub_ss(scalar(rad), this->s.xmm[0]);
    }
    void finish_true(std::uint32_t bytes, std::uint32_t ret_pop) {
        this->gp[eax] = (this->gp[eax] & ~0xffu) | 1u;
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x24f07eu, ret_pop);
        this->publish(0x24f07eu);
    }
    void finish_false(std::uint32_t bytes, std::uint32_t ret_pop) {
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(al ^ al, 1));
        this->gp[eax] = (this->gp[eax] & ~0xffu) | z;
        this->gp[esp] = this->flags.plus(this->gp[esp], bytes, 4);
        this->ret(0x24f086u, ret_pop);
        this->publish(0x24f086u);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == local_dx_copy_read || a == local_dz_copy_read) this->gp[ecx] = value;
        else if (a == local_dy_copy_read || a == arg_depth_ptr_read) this->gp[edx] = value;
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::point_in_capsule_test::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0x24eee0u, 0x24f086u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_point_in_capsule_test_detail
