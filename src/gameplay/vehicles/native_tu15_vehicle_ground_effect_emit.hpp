#pragma once
// Boundary adapter for vehicle ground-effect / dust emitter, F85C0
// (native_tu15_vehicle_ground_effect_emit_systems.hpp).
// ABI: [ESP+4] = vehicle_handle -> RET 4.
// HALO2_REFERENCE_VEHICLE_GROUND_EFFECT_EMIT=1 restores the translated body.
// HALO2_VERIFY_VEHICLE_GROUND_EFFECT_EMIT=1 records the native run and replays
// the unmodified translated body against it.
#include "gameplay/vehicles/native_tu15_vehicle_ground_effect_emit_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_vehicle_ground_effect_emit_detail {
using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
namespace logic = halo2::native_vehicle_ground_effect_emit;
using Access = logic::vehicle_ground_effect_emit::Access;
using Outcome = logic::vehicle_ground_effect_emit::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_VEHICLE_GROUND_EFFECT_EMIT"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_VEHICLE_GROUND_EFFECT_EMIT"); return v; }
enum Branch : unsigned {
    no_ground_effect_tag,
    no_markers,
    markers_missed_ground,
    markers_spawned_effect,
    branch_count,
};
static_assert(unsigned(Outcome::markers_spawned_effect) + 1u == Branch::branch_count);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Vehicle ground effect emit"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }
inline std::uint32_t scalar_bits(__m128 v) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(v)); }
inline std::uint32_t sext16(std::uint16_t v) { return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(v))); }

inline constexpr std::uint32_t sites[]{
    0xf85ccu, 0xf85cfu, 0xf85d5u, 0xf85e2u, 0xf85e6u, 0xf85ecu, 0xf85f0u, 0xf85fau, 0xf85feu, 0xf860cu,
    0xf863cu, 0xf8640u, 0xf865eu, 0xf8666u,
    0xf8680u, 0xf86a1u,
    0xf86aeu, 0xf86b3u,
    0xf86bau, 0xf86beu, 0xf86c8u, 0xf86ccu,
    0xf86d4u, 0xf86dcu,
    0xf86e4u,
    0xf86e7u, 0xf86fau, 0xf8700u, 0xf8710u, 0xf8716u, 0xf8729u,
    0xf873cu, 0xf8740u, 0xf8744u, 0xf8748u, 0xf874cu, 0xf8750u, 0xf875au,
    0xf8782u, 0xf878au,
    0xf87a0u, 0xf87a4u, 0xf87abu, 0xf87b3u, 0xf87bcu,
    0xf87c3u, 0xf87c7u, 0xf87ceu, 0xf87d5u,
    0xf87e7u, 0xf87ecu, 0xf87f0u, 0xf87f4u, 0xf87f8u,
    0xf87fdu, 0xf8801u, 0xf8809u, 0xf880du, 0xf8815u, 0xf881eu,
    0xf882cu, 0xf8830u, 0xf8835u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::local_idx_inc_write) + 1u);

template<class State, class Route> struct Adapter : Port<State> {
    Route &route;
    Adapter(State &s, std::uint32_t *c, Trace<State> *t, Route &r) : Port<State>(s, c, t, {}), route(r) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t d) const { return this->gp[esp] + d; }
    std::uint32_t ebp_off(std::uint32_t d) const { return this->gp[ebp] + d; }
    std::uint32_t xmm0_bits() const { return scalar_bits(this->s.xmm[0]); }
    std::uint32_t xmm1_bits() const { return scalar_bits(this->s.xmm[1]); }

    void prologue(std::uint32_t bytes) {
        this->push(0xf85c0u, this->gp[ebp]);
        this->gp[ebp] = this->gp[esp];
        this->gp[esp] = this->flags.logic(this->gp[esp] & 0xfffffff8u, 4);
        this->gp[esp] = this->flags.minus(this->gp[esp], bytes, 4);
    }
    std::uint32_t compute_obj_off(std::uint32_t h, std::uint32_t mask) {
        this->gp[eax] = this->flags.logic(h & mask, 4);
        this->gp[eax] = this->gp[eax] + this->gp[eax] * 2u;
        return this->gp[eax] * 4u;
    }
    std::uint32_t compute_tag_off(std::uint32_t t, std::uint32_t mask, std::uint32_t shift) {
        this->gp[eax] = this->flags.logic(t & mask, 4);
        this->gp[eax] = this->flags.shift(this->gp[eax], shift, 4);
        return this->gp[eax];
    }
    bool push_saved_and_is_invalid(std::uint32_t eff_tag, std::uint32_t inv) {
        this->push(0xf8604u, this->gp[ebx]);
        this->push(0xf8605u, this->gp[esi]);
        this->gp[esi] = this->flags.logic(this->gp[esi] | inv, 4);
        this->flags.minus(eff_tag, this->gp[esi], 4);
        this->push(0xf860bu, this->gp[edi]);
        return this->flags.zf;
    }
    std::uint32_t call_primary_markers(std::uint32_t lim, std::uint32_t mname, std::uint32_t veh_h, std::uint32_t target) {
        this->push(0xf8616u, lim);
        this->push(0xf8618u, mname);
        this->push(0xf861du, veh_h);
        const std::uint8_t cl = std::uint8_t(this->gp[ecx] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(cl ^ cl, 1));
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | z;
        this->gp[ebx] = this->gp[esp] + 0x1bcu;
        this->call_routed(route, 0xf8627u, 0xf862cu, target);
        return this->gp[eax];
    }
    void prepare_secondary_marker_push(std::uint32_t cnt0_raw, std::uint32_t total_lim, std::uint32_t stride) {
        this->gp[edi] = sext16(std::uint16_t(cnt0_raw & 0xffffu));
        this->gp[edx] = this->flags.product(this->gp[edi], stride);
        this->gp[ecx] = this->flags.minus(total_lim, cnt0_raw, 4);
        this->push(0xf863bu, this->gp[ecx]);
    }
    std::uint32_t call_secondary_markers(std::uint32_t mname, std::uint32_t veh_h2, std::uint32_t target) {
        this->push(0xf8643u, mname);
        this->gp[ebx] = this->gp[esp] + 0x1b8u + this->gp[edx];
        this->push(0xf864fu, veh_h2);
        const std::uint8_t cl = std::uint8_t(this->gp[ecx] & 0xffu);
        const std::uint8_t z = std::uint8_t(this->flags.logic(cl ^ cl, 1));
        this->gp[ecx] = (this->gp[ecx] & ~0xffu) | z;
        this->call_routed(route, 0xf8652u, 0xf8657u, target);
        this->gp[ecx] = sext16(std::uint16_t(this->gp[eax] & 0xffffu));
        this->gp[edi] = this->flags.plus(this->gp[edi], this->gp[ecx], 4);
        return this->gp[edi];
    }
    bool test_total_gt_zero(std::uint32_t total) {
        this->flags.logic(total & total, 4);
        return !this->flags.zf && (this->flags.sf == this->flags.of);
    }
    void zero_eax() { this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4); }
    void prep_cone_dir_call(std::uint32_t rng_p, std::uint32_t stride, std::uint32_t cone_bits) {
        this->gp[eax] = this->flags.product(this->gp[eax], stride);
        this->gp[ebx] = this->gp[esp] + 0x1b0u + this->gp[eax];
        this->push(0xf8690u, cone_bits);
        this->push(0xf8695u, 0u);
        this->gp[ecx] = this->gp[ebx] + 0x3cu;
        this->gp[edi] = this->flags.plus(rng_p, 4u, 4);
        this->gp[eax] = this->gp[esp] + 0x20u;
    }
    void call_cone_dir(std::uint32_t target) { this->call_routed(route, 0xf86a9u, 0xf86aeu, target); }
    bool is_primary_marker(std::uint16_t cur, std::uint16_t cnt0) {
        this->flags.minus(cur, cnt0, 2);
        return this->flags.sf != this->flags.of;
    }
    void compute_ray_length(std::uint32_t scale_bits, std::uint32_t mul_b, std::uint32_t bias_b) {
        this->s.xmm[0] = scalar(scale_bits);
        this->s.xmm[0] = _mm_mul_ss(this->s.xmm[0], scalar(mul_b));
        this->s.xmm[0] = _mm_add_ss(this->s.xmm[0], scalar(bias_b));
    }
    void push_ray_part1(std::uint32_t dx) {
        this->s.xmm[1] = scalar(dx);
        this->gp[edx] = this->gp[esp] + 0xa8u;
        this->push(0xf86f4u, this->gp[edx]);
        this->push(0xf86f5u, this->gp[esi]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
    }
    void push_ray_part2(std::uint32_t veh_hr, std::uint32_t dy) {
        this->s.xmm[1] = scalar(dy);
        this->push(0xf8706u, veh_hr);
        this->gp[ecx] = this->gp[esp] + 0x48u;
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->push(0xf870fu, this->gp[ecx]);
    }
    void push_ray_part3(std::uint32_t dz, std::uint32_t rflags) {
        this->s.xmm[1] = scalar(dz);
        this->gp[ebx] = this->flags.plus(this->gp[ebx], 0x60u, 4);
        this->push(0xf871fu, this->gp[ebx]);
        this->s.xmm[1] = _mm_mul_ss(this->s.xmm[1], this->s.xmm[0]);
        this->push(0xf8724u, rflags);
    }
    bool call_raycast(std::uint32_t target) {
        this->call_routed(route, 0xf872fu, 0xf8734u, target);
        const std::uint8_t al = std::uint8_t(this->gp[eax] & 0xffu);
        this->flags.logic(al & al, 1);
        return !this->flags.zf;
    }
    void set_eax_basis() { this->gp[eax] = this->gp[esp] + 0x30u; }
    void call_orient_and_surface(std::uint32_t orient_t, std::uint32_t surf_t) {
        this->call_routed(route, 0xf875eu, 0xf8763u, orient_t);
        this->gp[edx] = this->gp[esp] + 0xd0u;
        this->push(0xf876au, this->gp[edx]);
        this->gp[eax] = this->gp[esp] + 0x10cu;
        this->gp[edx] = this->gp[esp] + 0x34u;
        this->gp[ecx] = this->gp[esp] + 0xb4u;
        this->call_routed(route, 0xf877du, 0xf8782u, surf_t);
    }
    void compute_intensity_and_zero_packet(std::uint32_t one_b, std::uint32_t hit_t, std::uint32_t dwords) {
        this->s.xmm[0] = _mm_sub_ss(scalar(one_b), scalar(hit_t));
        this->gp[eax] = this->flags.logic(this->gp[eax] ^ this->gp[eax], 4);
        this->gp[ecx] = dwords;
        this->gp[edi] = this->gp[esp] + 0x48u;
        const std::uint32_t delta = (this->s.other_flags & 1024u) ? 0xfffffffcu : 4u;
        while (this->gp[ecx]) {
            this->store(0xf879eu, this->gp[edi], 4, this->gp[eax]);
            this->gp[edi] += delta;
            --this->gp[ecx];
        }
    }
    void set_ecx_tint(std::uint32_t tint) { this->gp[ecx] = tint; }
    std::uint32_t push_effect_packet() {
        this->gp[eax] = this->gp[esp] + 0x48u;
        this->gp[edx] = this->gp[esp] + 0x108u;
        this->push(0xf87e6u, this->gp[eax]);
        return this->gp[edx];
    }
    void call_spawn_effect(std::uint32_t target) { this->call_routed(route, 0xf8827u, 0xf882cu, target); }
    std::uint32_t inc_eax(std::uint32_t v) {
        this->gp[eax] = this->flags.increment(v, 4, false);
        return this->gp[eax];
    }
    bool cmp_more_markers(std::uint32_t next_i, std::uint32_t tot) {
        this->gp[eax] = sext16(std::uint16_t(next_i & 0xffffu));
        this->flags.minus(this->gp[eax], tot, 4);
        return this->flags.sf != this->flags.of;
    }
    void finish(std::uint32_t ret_pop) {
        this->gp[edi] = this->pop(0xf8844u);
        this->gp[esi] = this->pop(0xf8845u);
        this->gp[ebx] = this->pop(0xf8846u);
        this->gp[esp] = this->gp[ebp];
        this->gp[ebp] = this->pop(0xf8849u);
        this->ret(0xf884au, ret_pop);
        this->publish(0xf884au);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t value) {
        using enum Access;
        if (a == arg_veh_handle_read || a == local_obj_secondary_read || a == hit_dir_z_read ||
            a == up_axis_ptr_read || a == ground_effect_tag2_read || a == local_total_cmp_read)
            this->gp[ecx] = value;
        else if (a == object_table_read || a == object_data_read || a == tag_instances_read ||
                 a == ground_effect_tag_read || a == hit_dir_x_read)
            this->gp[edx] = value;
        else if (a == object_ptr_read || a == obj_tag_datum_read || a == veh_def_read ||
                 a == arg_veh_handle2_read || a == local_obj_primary_read || a == arg_veh_handle_ray_read ||
                 a == hit_dir_y_read || a == local_veh_def_reload_read || a == local_idx_inc_read)
            this->gp[eax] = value;
        else if (a == rng_seed_ptr_read)
            this->gp[edi] = value;
        else if (a == local_idx_cmp_read)
            this->gp[edx] = (this->gp[edx] & ~0xffffu) | (value & 0xffffu);
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::vehicle_ground_effect_emit::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference, class Route>
bool bridge(State &s, Reference reference, Route route) {
    return run_owner(s, 0xf85c0u, 0xf884au, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State, Route>(v, c, t, route); });
}
} // namespace halo2::native_vehicle_ground_effect_emit_detail
