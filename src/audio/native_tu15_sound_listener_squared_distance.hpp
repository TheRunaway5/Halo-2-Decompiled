#pragma once
// Boundary adapter for sound-to-listener squared distance, 12A930
// (native_tu15_sound_listener_squared_distance_systems.hpp).
// ABI: ECX = SoundSpatialParamsLayout*, EDX = listener_index -> XMM0 = dist_sq (RET 0).
// HALO2_REFERENCE_SOUND_LISTENER_SQUARED_DISTANCE=1 restores the translated body.
// HALO2_VERIFY_SOUND_LISTENER_SQUARED_DISTANCE=1 records the native run and replays
// the unmodified translated body against it.
#include "audio/native_tu15_sound_listener_squared_distance_systems.hpp"
#include "audio/native_tu15_sound_x87_primitives.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <bit>
#include <xmmintrin.h>

namespace halo2::native_sound_listener_squared_distance_detail {
using native_object_tick_detail::Trace;
using native_object_tick_detail::sx8;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::VerifySummary;
using native_small_queries_detail::run_owner;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_sound_listener_squared_distance;
namespace x87 = halo2::native_sound_x87_detail;
using Access = logic::sound_listener_squared_distance::Access;
using Outcome = logic::sound_listener_squared_distance::Outcome;

inline bool reference_mode() { static const bool v = flag("HALO2_REFERENCE_SOUND_LISTENER_SQUARED_DISTANCE"); return v; }
inline bool verify_mode() { static const bool v = flag("HALO2_VERIFY_SOUND_LISTENER_SQUARED_DISTANCE"); return v; }
enum Branch : unsigned {
    mode_zero_distance,
    mode_other_vector_length,
    point_3d_squared_distance,
    cylinder_xy_squared_distance,
    cylinder_out_of_height,
    branch_count,
};
static_assert(unsigned(Outcome::cylinder_out_of_height) == Branch::cylinder_out_of_height);
inline std::atomic<std::uint64_t> &coverage() { static std::atomic<std::uint64_t> v{0}; return v; }
inline VerifySummary &summary() { static VerifySummary v{"Sound listener squared distance"}; return v; }

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(std::bit_cast<float>(bits)); }

inline constexpr std::uint32_t sites[]{
    0x12a931u, 0x12a949u, 0x12a94cu, 0x12a94fu, 0x12a96au, 0x12a96du, 0x12a974u,
    0x12a97cu, 0x12a985u, 0x12a991u, 0x12a9a2u, 0x12a9a8u, 0x12a9bbu, 0x12a9c0u,
    0x12a9c5u, 0x12a9cau, 0x12a9e0u, 0x12a9eau, 0x12a9efu, 0x12a9f4u, 0x12a9f9u,
};
static_assert(sizeof(sites) / sizeof(sites[0]) == unsigned(Access::pt_sound_x_read) + 1u);

template<class State> struct Adapter : Port<State> {
    Adapter(State &s, std::uint32_t *c, Trace<State> *t) : Port<State>(s, c, t, {}) {}

    std::uint32_t instruction(Access a, std::uint32_t) const { return sites[unsigned(a)]; }
    std::uint32_t esp_off(std::uint32_t off) const { return this->gp[esp] + off; }

    std::uint32_t prologue_push_ecx() {
        this->push(0x12a930u, this->gp[ecx]);
        return this->gp[ecx];
    }

    int decode_mode_kind(std::uint32_t raw) {
        std::uint32_t al = this->flags.shift(raw & 0xffu, 4u, 1);
        std::uint32_t ax = sx8(al);
        ax = this->flags.right(ax, 4u, 4, true);
        ax = this->flags.minus(ax, 0u, 4);
        this->gp[eax] = ax;
        if (this->flags.zf) return 0;
        ax = this->flags.increment(ax, 4, true);
        this->gp[eax] = ax;
        return this->flags.zf ? 1 : 2;
    }

    void finish_zero_distance() {
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        this->gp[ecx] = this->pop(0x12aa1du);
        this->ret(0x12aa1eu, 0u);
        this->publish(0x12aa1eu);
    }

    void x87_push_float(std::uint32_t b) {
        this->s.fp.push(physics_step_detail::ext(physics_step_detail::f(b)));
        this->s.fp.status &= ~0x200u;
    }

    std::uint32_t x87_vector_length_spill(std::uint32_t x_bits) {
        auto &fp = this->s.fp;
        this->at(0x12a94fu);
        fp.push(physics_step_detail::ext(physics_step_detail::f(x_bits)));
        fp.status &= ~0x200u;
        this->at(0x12a952u);
        fp.push(fp.st(0));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(1));
        this->at(0x12a956u);
        fp.push(fp.st(2));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(3));
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        this->at(0x12a95cu);
        fp.push(fp.st(3));
        fp.status &= ~0x200u;
        fp.st(0) = physics_step_detail::mul(fp.st(0), fp.st(4));
        fp.st(1) = physics_step_detail::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = physics_solver_detail::root(fp.st(0));
        fp.st(3) = fp.st(0);
        fp.status &= ~0x200u;
        fp.pop();
        fp.status &= ~0x200u;
        fp.pop();
        fp.status &= ~0x200u;
        fp.pop();
        const std::uint32_t out = x87::single_spill(fp.st(0), fp.status);
        fp.pop();
        return out;
    }

    void finish_vector_length() {
        this->gp[ecx] = this->pop(0x12a972u);
        this->ret(0x12a973u, 0u);
        this->publish(0x12a973u);
    }

    std::uint32_t scale_listener_index_x9() {
        this->gp[edx] = this->gp[edx] + this->gp[edx] * 8u;
        return this->gp[edx] * 8u;
    }

    std::uint32_t sub_z_and_compute_listener_ptr(std::uint32_t sz, std::uint32_t globals, std::uint32_t listener_off) {
        this->s.xmm[0] = _mm_sub_ss(this->s.xmm[0], scalar(sz));
        this->gp[edx] = globals + logic::listener_array_offset + listener_off;
        return this->gp[edx];
    }

    bool is_point_shape(std::uint32_t raw) {
        this->gp[eax] = this->flags.minus(sx8(raw), 0u, 4);
        return this->flags.zf;
    }

    void sub_pt_y(std::uint32_t sy) {
        this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], scalar(sy));
    }

    void finish_point_3d(std::uint32_t sx) {
        auto &x = this->s.xmm;
        x[1] = _mm_sub_ss(x[1], scalar(sx));
        x[3] = x[2];
        x[3] = ordered_mul_ss(x[3], x[2]);
        x[0] = ordered_mul_ss(x[0], x[0]);
        x[2] = x[1];
        x[0] = ordered_add_ss(x[0], x[3]);
        x[2] = ordered_mul_ss(x[2], x[1]);
        x[0] = ordered_add_ss(x[0], x[2]);
        this->gp[ecx] = this->pop(0x12aa18u);
        this->ret(0x12aa19u, 0u);
        this->publish(0x12aa19u);
    }

    bool cyl_dz_nonnegative() {
        this->s.xmm[1] = _mm_xor_ps(this->s.xmm[1], this->s.xmm[1]);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        return this->flags.cf || this->flags.zf;
    }

    bool cyl_dz_above_height(std::uint32_t h_bits) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(h_bits), false);
        return !this->flags.cf && !this->flags.zf;
    }

    void cyl_set_clamped_to_dz() { this->s.xmm[1] = this->s.xmm[0]; }

    bool cyl_is_out_of_height() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], true);
        const std::uint32_t ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & ~0xff00u) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
        return this->flags.pf;
    }

    void finish_cylinder_far() {
        this->gp[ecx] = this->pop(0x12a9e8u);
        this->ret(0x12a9e9u, 0u);
        this->publish(0x12a9e9u);
    }

    void sub_cyl_y(std::uint32_t ly) {
        this->s.xmm[1] = _mm_sub_ss(this->s.xmm[1], scalar(ly));
    }

    void finish_cylinder_xy(std::uint32_t lx) {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(x[0], scalar(lx));
        x[2] = x[1];
        x[0] = ordered_mul_ss(x[0], x[0]);
        x[2] = ordered_mul_ss(x[2], x[1]);
        x[0] = ordered_add_ss(x[0], x[2]);
        this->gp[ecx] = this->pop(0x12a9deu);
        this->ret(0x12a9dfu, 0u);
        this->publish(0x12a9dfu);
    }

    void loaded(Access a, std::uint32_t, std::uint32_t v) {
        using enum Access;
        if (a == mode_byte_read) this->gp[eax] = (this->gp[eax] & ~0xffu) | (v & 0xffu);
        else if (a == local_len_read) this->s.xmm[0] = scalar(v);
        else if (a == sound_globals_read) this->gp[eax] = v;
        else if (a == listener_z_read) this->s.xmm[0] = scalar(v);
        else if (a == cyl_height_load_read) this->s.xmm[1] = scalar(v);
        else if (a == cyl_sound_y_read) this->s.xmm[1] = scalar(v);
        else if (a == cyl_sound_x_read) this->s.xmm[0] = scalar(v);
        else if (a == far_dist_read) this->s.xmm[0] = scalar(v);
        else if (a == pt_listener_y_read) this->s.xmm[2] = scalar(v);
        else if (a == pt_listener_x_read) this->s.xmm[1] = scalar(v);
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    void run() {
        Memory<Adapter> memory{*this};
        const auto outcome = logic::sound_listener_squared_distance::run(memory, *this);
        this->reached(unsigned(outcome));
    }
};

template<class State, class Reference>
bool bridge(State &s, Reference reference) {
    return run_owner(s, 0x12a930u, 0x12aa1eu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [](State &v, std::uint32_t *c, Trace<State> *t) { return Adapter<State>(v, c, t); });
}
} // namespace halo2::native_sound_listener_squared_distance_detail
