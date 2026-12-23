#pragma once
// Boundary adapter for Havok swept-sphere broadphase cast, 185670
// (native_tu15_havok_swept_sphere_cast_systems.hpp).
// EAX = ray input, EDX = context, ESI = world bounds/broadphase; returns AL, RET 0.
// Dispatches 32B3D6 (_controlfp) and 32B3C5 (_clearfp) (both cdecl RET 0) and
// directly calls 315190 (RET 8).
// HALO2_REFERENCE_HAVOK_SWEPT_SPHERE_CAST=1 restores the translated body.
// HALO2_VERIFY_HAVOK_SWEPT_SPHERE_CAST=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_cast_controls.hpp"
#include "physics/runtime/native_tu15_havok_swept_sphere_cast_systems.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <iterator>

namespace halo2::native_havok_swept_sphere_cast_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_havok_swept_sphere_cast;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_HAVOK_SWEPT_SPHERE_CAST");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_HAVOK_SWEPT_SPHERE_CAST");
    return value;
}

enum Branch : unsigned {
    from_x_low, from_x_high, from_x_mid,
    to_x_low, to_x_high, to_x_mid,
    from_y_low, from_y_high, from_y_mid,
    to_y_low, to_y_high, to_y_mid,
    from_z_low, from_z_high, from_z_mid,
    to_z_low, to_z_high, to_z_mid,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Havok swept sphere cast"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x185679u, 0x185681u, 0x185686u, 0x18568bu, 0x185693u, 0x185697u, 0x18569cu,
    0x1856a3u, 0x1856a9u, 0x1856b1u, 0x1856b5u, 0x1856bdu, 0x1856c1u, 0x1856c5u,
    0x1856cau, 0x1856ceu, 0x1856d3u, 0x1856d8u, 0x1856deu, 0x1856e4u, 0x1856ecu,
    0x1856f7u, 0x1856fdu, 0x185702u, 0x185708u, 0x185717u, 0x18571du, 0x185722u,
    0x185728u, 0x185734u, 0x18573au, 0x185744u, 0x18574au, 0x185759u, 0x18575fu,
    0x185764u, 0x18576cu, 0x185776u, 0x18577cu, 0x185786u, 0x18578cu, 0x18579bu,
    0x1857a1u, 0x1857b0u, 0x1857bbu, 0x1857c0u, 0x1857d5u, 0x1857d9u, 0x1857e6u,
    0x1857ebu, 0x1857f2u, 0x1857f6u, 0x18580fu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }

template<class State, class Dispatch, class Broadphase>
struct Adapter : Port<State> {
    Dispatch &dispatch;
    Broadphase &broadphase;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            Dispatch &dispatch_child, Broadphase &broadphase_child)
        : Port<State>(state, cursor, trace, {}),
          dispatch(dispatch_child), broadphase(broadphase_child) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        using enum Access;
        switch (access) {
        case load_mxcsr_before:
        case load_mxcsr_after: this->gp[eax] = value; break;
        case load_result_hit: set_low_byte(this->gp[eax], value); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }

    void open_frame() {
        auto &gp = this->gp;
        this->push(0x185670u, gp[ebp]);
        gp[ebp] = gp[esp];
        gp[esp] = this->flags.logic(gp[esp] & 0xfffffff0u, 4);
        gp[esp] = this->flags.minus(gp[esp], 0x50u, 4);
    }

    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }
    void set_xmm1(std::uint32_t bits) { this->s.xmm[1] = scalar(bits); }
    void set_xmm2(std::uint32_t bits) { this->s.xmm[2] = scalar(bits); }
    void set_xmm4(std::uint32_t bits) { this->s.xmm[4] = scalar(bits); }
    void set_xmm5(std::uint32_t bits) { this->s.xmm[5] = scalar(bits); }
    void set_xmm6(std::uint32_t bits) { this->s.xmm[6] = scalar(bits); }
    void zero_xmm3() { this->s.xmm[3] = _mm_xor_ps(this->s.xmm[3], this->s.xmm[3]); }

    void add_to_x(std::uint32_t bits) { this->s.xmm[0] = ordered_add_ss(this->s.xmm[0], scalar(bits)); }
    void add_to_y(std::uint32_t bits) { this->s.xmm[2] = ordered_add_ss(this->s.xmm[2], scalar(bits)); }
    void add_to_z(std::uint32_t bits) { this->s.xmm[4] = ordered_add_ss(this->s.xmm[4], scalar(bits)); }
    void clear_cl() { set_low_byte(this->gp[ecx], this->flags.logic(0u, 1)); }

    void compare_from_x_min(std::uint32_t bits) {
        this->s.xmm[3] = scalar(bits);
        this->flags.scalar_compare(this->s.xmm[3], this->s.xmm[1], false);
    }
    bool take_from_x_min() {
        const bool low = !this->flags.cf && !this->flags.zf;
        if (low) this->reached(from_x_low);
        return low;
    }
    void assign_from_x_min() { this->s.xmm[1] = this->s.xmm[3]; }
    bool exceeds_from_x_max(std::uint32_t bits) {
        this->flags.scalar_compare(this->s.xmm[1], scalar(bits), false);
        const bool high = !this->flags.cf && !this->flags.zf;
        this->reached(high ? from_x_high : from_x_mid);
        return high;
    }

    bool below_to_x_min(std::uint32_t bits) {
        this->s.xmm[1] = scalar(bits);
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        const bool low = !this->flags.cf && !this->flags.zf;
        if (low) this->reached(to_x_low);
        return low;
    }
    void assign_to_x_min() { this->s.xmm[0] = this->s.xmm[1]; }
    bool exceeds_to_x_max(std::uint32_t bits) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(bits), false);
        const bool high = !this->flags.cf && !this->flags.zf;
        this->reached(high ? to_x_high : to_x_mid);
        return high;
    }

    bool below_from_y_min(std::uint32_t bits) {
        this->s.xmm[0] = scalar(bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[5], false);
        const bool low = !this->flags.cf && !this->flags.zf;
        if (low) this->reached(from_y_low);
        return low;
    }
    bool exceeds_from_y_max(std::uint32_t bits) {
        this->flags.scalar_compare(this->s.xmm[5], scalar(bits), false);
        const bool high = !this->flags.cf && !this->flags.zf;
        this->reached(high ? from_y_high : from_y_mid);
        return high;
    }
    void assign_from_y_mid() { this->s.xmm[0] = this->s.xmm[5]; }

    bool below_to_y_min(std::uint32_t bits) {
        this->s.xmm[0] = scalar(bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[2], false);
        const bool low = !this->flags.cf && !this->flags.zf;
        if (low) this->reached(to_y_low);
        return low;
    }
    void assign_to_y_min() { this->s.xmm[2] = this->s.xmm[0]; }
    bool exceeds_to_y_max(std::uint32_t bits) {
        this->flags.scalar_compare(this->s.xmm[2], scalar(bits), false);
        const bool high = !this->flags.cf && !this->flags.zf;
        this->reached(high ? to_y_high : to_y_mid);
        return high;
    }

    void compare_from_z_min(std::uint32_t bits) {
        this->s.xmm[0] = scalar(bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[6], false);
    }
    bool take_from_z_min() {
        const bool low = !this->flags.cf && !this->flags.zf;
        if (low) this->reached(from_z_low);
        return low;
    }
    bool exceeds_from_z_max(std::uint32_t bits) {
        this->flags.scalar_compare(this->s.xmm[6], scalar(bits), false);
        const bool high = !this->flags.cf && !this->flags.zf;
        this->reached(high ? from_z_high : from_z_mid);
        return high;
    }
    void assign_from_z_mid() { this->s.xmm[0] = this->s.xmm[6]; }

    bool below_to_z_min(std::uint32_t bits) {
        this->s.xmm[0] = scalar(bits);
        this->flags.scalar_compare(this->s.xmm[0], this->s.xmm[4], false);
        const bool low = !this->flags.cf && !this->flags.zf;
        if (low) this->reached(to_z_low);
        return low;
    }
    void assign_to_z_min() { this->s.xmm[4] = this->s.xmm[0]; }
    bool exceeds_to_z_max(std::uint32_t bits) {
        this->flags.scalar_compare(this->s.xmm[4], scalar(bits), false);
        const bool high = !this->flags.cf && !this->flags.zf;
        this->reached(high ? to_z_high : to_z_mid);
        return high;
    }

    bool mask_cast_exceptions() {
        return native_frame_cast_controls::apply(*this, native_frame_cast_controls::Phase::mask);
    }
    void push_controlfp_mask_args() {
        this->push(0x1857a6u, 0x8001fu);
        this->push(0x1857abu, 0x9001fu);
    }

    void call_controlfp_enter() {
        auto route = [&](State &v, std::uint32_t target, std::uint32_t site) { dispatch(v, target, site); };
        this->call_routed(route, 0x1857b6u, 0x1857bbu, 0x32b3d6u);
    }

    std::uint32_t get_mxcsr() const { return _mm_getcsr(); }
    void set_mxcsr(std::uint32_t bits) { _mm_setcsr(bits); }

    std::uint32_t prepare_broadphase_call(std::uint32_t mxcsr_in) {
        auto &gp = this->gp;
        gp[esp] = this->flags.plus(gp[esp], 8u, 4);
        gp[ecx] = gp[esp] + 0x0cu;
        gp[eax] = this->flags.logic(mxcsr_in | 0x1f80u, 4);
        this->push(0x1857d0u, gp[ecx]);
        gp[edx] = gp[esp] + 0x24u;
        return gp[eax];
    }

    void call_broadphase() {
        auto &gp = this->gp;
        this->push(0x1857deu, gp[edx]);
        gp[ecx] = gp[esi];
        this->call(0x1857e1u, 0x1857e6u, 0x315190u, [&](State &v) { broadphase(v); });
    }

    std::uint32_t clear_mxcsr_flags(std::uint32_t mxcsr_out) {
        return this->gp[eax] = this->flags.logic(mxcsr_out & 0xffffffc0u, 4);
    }

    void call_clearfp_and_restore_controlfp() {
        if (native_frame_cast_controls::apply(*this, native_frame_cast_controls::Phase::restore)) return;
        auto route = [&](State &v, std::uint32_t target, std::uint32_t site) { dispatch(v, target, site); };
        this->call_routed(route, 0x1857fbu, 0x185800u, 0x32b3c5u);
        this->push(0x185800u, 0xfffffu);
        this->push(0x185805u, 0x9001fu);
        this->call_routed(route, 0x18580au, 0x18580fu, 0x32b3d6u);
    }

    void finish() {
        auto &gp = this->gp;
        gp[esp] = this->flags.plus(gp[esp], 8u, 4);
        gp[esp] = gp[ebp];
        gp[ebp] = this->pop(0x185818u);
        this->ret(0x185819u, 0u);
        this->publish(0x185819u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::cast_swept_sphere(memory, *this, this->gp[eax], this->gp[edx], this->gp[esi]);
    }
};

template<class State, class Reference, class Dispatch, class Broadphase>
bool bridge(State &state, Reference reference, Dispatch dispatch, Broadphase broadphase) {
    return run_owner(state, 0x185670u, 0x185819u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Dispatch, Broadphase>{v, cursor, trace, dispatch, broadphase};
        });
}

} // namespace halo2::native_havok_swept_sphere_cast_detail
