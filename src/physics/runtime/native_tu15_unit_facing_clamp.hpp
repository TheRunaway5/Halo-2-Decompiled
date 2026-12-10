#pragma once
// Boundary adapter for unit facing-angle clamp, CDF30
// (native_tu15_unit_facing_clamp_systems.hpp).
// EAX = unit handle, 2 stack args [ESP+4] out_dir, [ESP+8] alt_flag (RET 8),
// returns AL = clamped. Calls BBFF0, 30BD0, 11F9C0, and 144BF0 (all RET 0;
// physics_live_support dispatches 144BF0, source_ai_frame dispatches 11F9C0
// and tracks x87 C1 via native_single_spill).
// HALO2_REFERENCE_UNIT_FACING_CLAMP=1 restores the translated body.
// HALO2_VERIFY_UNIT_FACING_CLAMP=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_unit_facing_clamp_systems.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_solver_internal.hpp"
#include <iterator>
#include <stdexcept>
#include <utility>

namespace halo2::native_unit_facing_clamp_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_unit_facing_clamp;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_UNIT_FACING_CLAMP");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_UNIT_FACING_CLAMP");
    return value;
}

enum Branch : unsigned {
    mode_primary,
    mode_alt,
    clamp_disabled,
    skip_projection,
    proj_nonzero,
    proj_zero,
    yaw_clamped_low,
    yaw_clamped_high,
    yaw_in_range,
    pitch_clamped_low,
    pitch_clamped_high,
    unchanged,
    yaw_only_clamped,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Unit facing clamp"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xcdf33u, 0xcdf39u, 0xcdf48u, 0xcdf4cu, 0xcdf53u, 0xcdf5bu, 0xcdf5eu, 0xcdf8du,
    0xcdf99u, 0xcdf9fu, 0xcdfabu, 0xcdfadu, 0xcdfb0u, 0xcdfb6u, 0xcdfbau, 0xcdfc7u,
    0xcdfcbu, 0xcdfd9u, 0xcdfdfu, 0xcdfe3u, 0xce030u, 0xce036u, 0xce03cu, 0xce047u,
    0xce062u, 0xce079u, 0xce07du, 0xce082u, 0xce087u, 0xce08du, 0xce093u, 0xce0a3u,
    0xce0b1u, 0xce0b7u, 0xce0bdu, 0xce0cfu, 0xce0ddu, 0xce0e3u, 0xce0e7u, 0xce0ebu,
    0xce0f7u, 0xce101u, 0xce113u, 0xce11bu, 0xce11fu, 0xce123u, 0xce127u, 0xce12bu,
    0xce12fu, 0xce13du, 0xce141u, 0xce145u, 0xce14eu, 0xce155u, 0xce15bu, 0xce161u,
    0xce166u, 0xce16cu, 0xce171u, 0xce176u, 0xce184u, 0xce18au, 0xce191u, 0xce197u,
    0xce19cu, 0xce1a2u, 0xce1a9u, 0xce1b1u, 0xce1b7u, 0xce1bfu, 0xce1c7u, 0xce1cdu,
    0xce1d5u, 0xce1dbu, 0xce1e3u, 0xce1e5u, 0xce1edu, 0xce1f3u, 0xce1fbu, 0xce1feu,
    0xce204u, 0xce20au, 0xce212u, 0xce219u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }
inline std::uint32_t sx16(std::uint32_t v) { return std::uint32_t(std::int32_t(std::int16_t(v))); }

inline long double x87_fpatan(long double y, long double x) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fpatan" : "=t"(result) : "0"(x), "u"(y) : "st(1)");
    return result;
#else
    throw std::runtime_error("Required TU1.5 FPATAN backend unavailable");
#endif
}

inline long double x87_fcos(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fcos\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    throw std::runtime_error("Required TU1.5 FCOS backend unavailable");
#endif
}

inline long double x87_fsin(long double x, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    long double result;
    asm volatile("fsin\n\tfnstsw %1" : "=t"(result), "=m"(status) : "0"(x));
    return result;
#else
    throw std::runtime_error("Required TU1.5 FSIN backend unavailable");
#endif
}

template<class State, class CallChild, class Spill>
struct Adapter : Port<State> {
    CallChild &call_child;
    Spill &spill_fn;
    bool tracks_c1{};

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            CallChild &child, Spill &spill, bool c1)
        : Port<State>(state, cursor, trace, {}),
          call_child(child), spill_fn(spill), tracks_c1(c1) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case objects_table:
        case objects_data:
        case load_up_z: gp[edx] = value; break;
        case unit_entry: gp[ebx] = value; break;
        case unit_sub_offset: gp[ecx] = sx16(value); break;
        case arg_use_alt_1:
        case sub_flags_byte: set_low_byte(gp[edx], value); break;
        case arg_use_alt_2:
        case load_changed_return: set_low_byte(gp[eax], value); break;
        case load_up_x:
        case arg_out_dir: gp[eax] = value; break;
        case load_up_y: gp[ecx] = value; break;
        case load_basis_hint: gp[esi] = value; break;
        case check_changed_flag: set_low_byte(gp[ecx], value); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.unit = gp[ebx];
        kept.limits = gp[ebp];
        kept.fwd_slot = gp[edi];
        kept.up_slot = gp[esi];
    }

    void invoke(std::uint32_t pc, std::uint32_t target, Kept &kept) {
        this->call(pc, pc + 5u, target, [&](State &v) { call_child(v, target, pc); });
        refresh(kept);
    }

    void open_frame() { this->gp[esp] = this->flags.minus(this->gp[esp], 0x50u, 4); }

    std::uint32_t unit_header_offset(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(handle & logic::handle_mask, 4);
        return gp[ecx] = 3u * gp[ecx];
    }

    void save_ebx() { this->push(0xcdf47u, this->gp[ebx]); }
    void save_ebp() { this->push(0xcdf5du, this->gp[ebp]); }

    std::uint32_t compute_sub_and_test_alt(std::uint32_t unit, std::uint32_t, std::uint32_t alt) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.plus(gp[ecx], unit, 4);
        this->test8(alt);
        return gp[ecx];
    }

    std::uint32_t select_mode(std::uint32_t sub, std::uint32_t sflags) {
        auto &gp = this->gp;
        if (this->flags.zf) {
            this->reached(mode_primary);
            set_low_byte(gp[edx], this->flags.right(sflags & 0xffu, 5u, 1, false));
            gp[ebp] = sub + 4u;
        } else {
            this->reached(mode_alt);
            set_low_byte(gp[edx], this->flags.right(sflags & 0xffu, 6u, 1, false));
            gp[ebp] = sub + 0x14u;
        }
        set_low_byte(gp[edx], this->flags.logic((gp[edx] & 0xffu) & 1u, 1));
        this->test8(gp[edx]);
        return gp[ebp];
    }

    bool clamp_enabled() {
        if (this->flags.zf) { this->reached(clamp_disabled); return false; }
        return true;
    }

    void save_esi_edi_and_bbff0(Kept &kept) {
        auto &gp = this->gp;
        this->push(0xcdf7eu, gp[esi]);
        this->push(0xcdf7fu, gp[edi]);
        kept.fwd_slot = gp[edi] = gp[esp] + 0x14u;
        kept.up_slot = gp[esi] = gp[esp] + 0x20u;
        invoke(0xcdf88u, 0xbbff0u, kept);
    }

    bool wants_projection(std::uint32_t alt) {
        this->test8(alt);
        if (this->flags.zf) { this->reached(skip_projection); return false; }
        return true;
    }

    std::uint32_t up_vector_addr(std::uint32_t unit) {
        return this->gp[ebx] = this->flags.plus(unit, 0x168u, 4);
    }

    void proj_init(std::uint32_t fz, std::uint32_t fy) {
        auto &x = this->s.xmm;
        x[2] = scalar(fz);
        x[4] = scalar(fy);
        x[3] = x[2];
    }

    void proj_step1(std::uint32_t uz) {
        auto &x = this->s.xmm;
        x[1] = scalar(uz);
        x[0] = ordered_mul_ss(x[1], x[4]);
    }

    void proj_step2(std::uint32_t uy) {
        auto &x = this->s.xmm;
        x[5] = scalar(uy);
        x[3] = ordered_mul_ss(x[3], x[5]);
        x[0] = _mm_sub_ss(x[0], x[3]);
    }

    void proj_step3(std::uint32_t fx) { this->s.xmm[3] = scalar(fx); }

    void proj_finish(std::uint32_t ux, Kept &kept) {
        auto &x = this->s.xmm;
        x[6] = scalar(ux);
        x[7] = ordered_mul_ss(x[1], x[3]);
        x[2] = ordered_mul_ss(x[2], x[6]);
        x[2] = _mm_sub_ss(x[2], x[7]);
        x[4] = ordered_mul_ss(x[4], x[6]);
        x[7] = x[2];
        x[3] = ordered_mul_ss(x[3], x[5]);
        x[3] = _mm_sub_ss(x[3], x[4]);
        x[7] = ordered_mul_ss(x[7], x[1]);
        x[4] = x[3];
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[4] = ordered_mul_ss(x[4], x[5]);
        x[3] = ordered_mul_ss(x[3], x[6]);
        x[2] = ordered_mul_ss(x[2], x[6]);
        x[0] = ordered_mul_ss(x[0], x[5]);
        x[4] = _mm_sub_ss(x[4], x[7]);
        x[1] = _mm_sub_ss(x[1], x[3]);
        x[2] = _mm_sub_ss(x[2], x[0]);
        this->gp[eax] = kept.fwd_slot;
    }

    void normalize_30bd0(Kept &kept) { invoke(0xce042u, 0x30bd0u, kept); }

    bool projected_length_is_zero(std::uint32_t zero_bits) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(zero_bits), true);
        const auto ah = (this->flags.bits() | 2u) & 0xffu;
        this->gp[eax] = (this->gp[eax] & 0xffff00ffu) | (ah << 8u);
        this->flags.logic(ah & 0x44u, 1);
        const bool is_zero = !this->flags.pf;
        this->reached(is_zero ? proj_zero : proj_nonzero);
        return is_zero;
    }

    void fallback_11f9c0_and_30bd0(Kept &kept) {
        this->gp[eax] = kept.fwd_slot;
        this->gp[ecx] = kept.up_slot;
        invoke(0xce058u, 0x11f9c0u, kept);
        invoke(0xce05du, 0x30bd0u, kept);
    }

    void build_basis_144bf0(Kept &kept) {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x14u;
        gp[ecx] = gp[esp] + 0x20u;
        gp[edx] = gp[esp] + 0x2cu;
        invoke(0xce074u, 0x144bf0u, kept);
    }

    void dot_row0_a(std::uint32_t dy, std::uint32_t dz, std::uint32_t m02, std::uint32_t m01, std::uint32_t dx) {
        auto &x = this->s.xmm;
        x[1] = scalar(dy);
        x[2] = scalar(dz);
        x[3] = scalar(m02);
        x[4] = scalar(m01);
        x[0] = scalar(dx);
        x[3] = ordered_mul_ss(x[3], x[2]);
        x[4] = ordered_mul_ss(x[4], x[1]);
        x[3] = ordered_add_ss(x[3], x[4]);
    }

    std::uint32_t dot_row0_b(std::uint32_t m00) {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(scalar(m00), x[0]);
        x[3] = ordered_add_ss(x[3], x[4]);
        return xmm_bits(3u);
    }

    void dot_row1_a(std::uint32_t m11, std::uint32_t m12) {
        auto &x = this->s.xmm;
        x[4] = scalar(m11);
        x[3] = ordered_mul_ss(scalar(m12), x[2]);
        x[4] = ordered_mul_ss(x[4], x[1]);
        x[3] = ordered_add_ss(x[3], x[4]);
    }

    std::uint32_t dot_row1_b(std::uint32_t m10) {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(scalar(m10), x[0]);
        x[3] = ordered_add_ss(x[3], x[4]);
        return xmm_bits(3u);
    }

    void push_x87(std::uint32_t bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(bits)));
        if (tracks_c1) fp.status &= ~0x200u;
    }

    void fpatan_and_row2_a(std::uint32_t m22) {
        auto &fp = this->s.fp;
        auto &x = this->s.xmm;
        x[3] = scalar(m22);
        fp.st(1) = x87_fpatan(fp.st(1), fp.st(0));
        fp.pop();
        x[3] = ordered_mul_ss(x[3], x[2]);
    }

    void dot_row2_b(std::uint32_t m21) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(scalar(m21), x[1]);
    }

    std::uint32_t dot_row2_c(std::uint32_t m20) {
        auto &x = this->s.xmm;
        x[1] = scalar(m20);
        x[3] = ordered_add_ss(x[3], x[2]);
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[3] = ordered_add_ss(x[3], x[1]);
        return xmm_bits(3u);
    }

    void pop_edi_esi() {
        this->gp[edi] = this->pop(0xce119u);
        this->gp[esi] = this->pop(0xce11au);
    }

    std::uint32_t spill_x87() { return spill_fn(this->s.fp.st(0), this->s.fp.status); }
    void pop_x87() { this->s.fp.pop(); }

    void mul_x87(std::uint32_t bits) {
        auto &top = this->s.fp.st(0);
        top = fp_math::mul(top, fp_math::ext(fp_math::f(bits)));
    }

    void finish_pitch_fpatan() {
        auto &fp = this->s.fp;
        fp.st(1) = fp_math::add(fp.st(1), fp.st(0));
        fp.pop();
        fp.st(0) = physics_solver_detail::root(fp.st(0));
        std::swap(fp.st(0), fp.st(1));
        if (tracks_c1) fp.status &= ~0x200u;
        std::swap(fp.st(0), fp.st(1));
        if (tracks_c1) fp.status &= ~0x200u;
        fp.st(1) = x87_fpatan(fp.st(1), fp.st(0));
        fp.pop();
    }

    bool yaw_below_min() {
        auto &fp = this->s.fp;
        this->s.flags = this->flags;
        this->s.compare_and_pop(fp.st(1));
        this->flags = this->s.flags;
        if (tracks_c1) fp.status &= ~0x200u;
        fp.pop();
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(yaw_clamped_low);
            return true;
        }
        return false;
    }

    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }

    bool yaw_above_max(std::uint32_t yval, std::uint32_t ymax) {
        this->s.xmm[0] = scalar(yval);
        this->flags.scalar_compare(this->s.xmm[0], scalar(ymax), false);
        const bool high = !this->flags.cf && !this->flags.zf;
        this->reached(high ? yaw_clamped_high : yaw_in_range);
        return high;
    }

    bool pitch_below_min(std::uint32_t pmin, std::uint32_t pval) {
        auto &x = this->s.xmm;
        x[1] = scalar(pmin);
        x[0] = scalar(pval);
        this->flags.scalar_compare(x[1], x[0], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(pitch_clamped_low);
            return true;
        }
        return false;
    }

    void assign_pitch_min() { this->s.xmm[0] = this->s.xmm[1]; }

    bool pitch_above_max(std::uint32_t pmax) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(pmax), false);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(pitch_clamped_high);
            return true;
        }
        return false;
    }

    bool was_yaw_changed(std::uint32_t chg) {
        this->test8(chg);
        const bool changed = !this->flags.zf;
        this->reached(changed ? yaw_only_clamped : unchanged);
        return changed;
    }

    void push_and_fcos(std::uint32_t bits) {
        push_x87(bits);
        auto &fp = this->s.fp;
        std::uint16_t status;
        fp.st(0) = x87_fcos(fp.st(0), status);
        fp.status = (fp.status & ~0x600u) | (status & 0x600u);
    }

    void push_and_fsin(std::uint32_t bits) {
        push_x87(bits);
        auto &fp = this->s.fp;
        std::uint16_t status;
        fp.st(0) = x87_fsin(fp.st(0), status);
        fp.status = (fp.status & ~0x600u) | (status & 0x600u);
    }

    void mul_top_with_st1() {
        auto &fp = this->s.fp;
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(1));
    }

    void mul_top_with_st2() {
        auto &fp = this->s.fp;
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(2));
    }

    void push_x87_mul_st1(std::uint32_t bits) {
        push_x87(bits);
        auto &fp = this->s.fp;
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(1));
    }

    void push_st2_at(std::uint32_t pc) {
        this->at(pc);
        auto &fp = this->s.fp;
        fp.push(fp.st(2));
        if (tracks_c1) fp.status &= ~0x200u;
    }

    void mul_add_pop(std::uint32_t bits) {
        auto &fp = this->s.fp;
        fp.st(0) = fp_math::mul(fp.st(0), fp_math::ext(fp_math::f(bits)));
        fp.st(1) = fp_math::add(fp.st(1), fp.st(0));
        fp.pop();
    }

    void push_x87_mul_st4_add_pop(std::uint32_t bits) {
        push_x87(bits);
        auto &fp = this->s.fp;
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(4));
        fp.st(1) = fp_math::add(fp.st(1), fp.st(0));
        fp.pop();
    }

    void swap_top_c1() {
        auto &fp = this->s.fp;
        std::swap(fp.st(0), fp.st(1));
        if (tracks_c1) fp.status &= ~0x200u;
    }

    void push_x87_mul_st2_add_pop(std::uint32_t bits) {
        push_x87(bits);
        auto &fp = this->s.fp;
        fp.st(0) = fp_math::mul(fp.st(0), fp.st(2));
        fp.st(1) = fp_math::add(fp.st(1), fp.st(0));
        fp.pop();
    }

    void pop_c1_pair() {
        auto &fp = this->s.fp;
        if (tracks_c1) fp.status &= ~0x200u;
        fp.pop();
        if (tracks_c1) fp.status &= ~0x200u;
        fp.pop();
    }

    void finish_primary() {
        auto &gp = this->gp;
        gp[ebp] = this->pop(0xce21du);
        gp[ebx] = this->pop(0xce21eu);
        gp[esp] = this->flags.plus(gp[esp], 0x50u, 4);
        this->ret(0xce222u, 8u);
        this->publish(0xce222u);
    }

    void finish_unchanged() {
        auto &gp = this->gp;
        gp[ebp] = this->pop(0xce225u);
        set_low_byte(gp[eax], gp[ecx]);
        gp[ebx] = this->pop(0xce228u);
        gp[esp] = this->flags.plus(gp[esp], 0x50u, 4);
        this->ret(0xce22cu, 8u);
        this->publish(0xce22cu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::clamp_facing(memory, *this, this->gp[eax]);
    }
};

template<class State, class Reference, class CallChild, class Spill>
bool bridge(State &state, Reference reference, CallChild child, Spill spill, bool tracks_c1) {
    return run_owner(state, 0xcdf30u, 0xce22cu, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, CallChild, Spill>{v, cursor, trace, child, spill, tracks_c1};
        });
}

} // namespace halo2::native_unit_facing_clamp_detail
