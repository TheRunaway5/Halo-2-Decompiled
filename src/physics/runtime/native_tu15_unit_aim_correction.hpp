#pragma once
// Boundary adapter for unit aim-elevation correction, E18D0
// (native_tu15_unit_aim_correction_systems.hpp).
// EAX = unit handle, 3 stack args (RET 12). Calls B1720, 32CCD8, 17F8A0, and
// E05D0 (direct in physics_live_support, dispatched in source_ai_frame; the
// AI frame copy also tracks x87 C1 via native_single_spill).
// HALO2_REFERENCE_UNIT_AIM_CORRECTION=1 restores the translated body.
// HALO2_VERIFY_UNIT_AIM_CORRECTION=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_unit_aim_correction_systems.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <iterator>

namespace halo2::native_unit_aim_correction_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_unit_aim_correction;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_UNIT_AIM_CORRECTION");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_UNIT_AIM_CORRECTION");
    return value;
}

enum Branch : unsigned {
    range_invalid,
    z_clamped_low,
    z_nonnegative,
    z_acos,
    t_clamped_zero,
    t_in_range,
    t_clamped_one,
    weight_nonpositive,
    correction_disabled,
    forward_kept,
    forward_clamped,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Unit aim correction"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xe18ddu, 0xe18e2u, 0xe18e8u, 0xe18ecu, 0xe18efu, 0xe18f9u, 0xe18fdu, 0xe1903u, 0xe190au,
    0xe1913u, 0xe191bu, 0xe192eu, 0xe1936u, 0xe193au, 0xe1942u, 0xe194au, 0xe1954u, 0xe195au,
    0xe1964u, 0xe196du, 0xe1973u, 0xe1977u, 0xe1982u, 0xe1993u, 0xe19adu, 0xe19b4u, 0xe19c0u,
    0xe19c4u, 0xe19d2u, 0xe19d6u, 0xe19e7u, 0xe19edu, 0xe19f0u, 0xe19f4u, 0xe19fbu, 0xe1a01u,
    0xe1a07u, 0xe1a0fu, 0xe1a13u, 0xe1a18u, 0xe1a1du, 0xe1a21u, 0xe1a25u, 0xe1a2au, 0xe1a2fu,
    0xe1a49u, 0xe1a4fu, 0xe1a5cu, 0xe1a62u, 0xe1a66u, 0xe1a69u, 0xe1a73u, 0xe1a79u, 0xe1a84u,
    0xe1a88u, 0xe1a8eu, 0xe1a96u, 0xe1a9eu, 0xe1aa7u, 0xe1ab3u, 0xe1ab9u, 0xe1ac3u, 0xe1acbu,
    0xe1ad5u, 0xe1adbu, 0xe1aefu, 0xe1af8u, 0xe1afdu, 0xe1b06u, 0xe1b14u, 0xe1b1cu, 0xe1b20u,
    0xe1b25u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }
inline std::uint32_t sx16(std::uint32_t v) { return std::uint32_t(std::int32_t(std::int16_t(v))); }

template<class State, class CallB1720, class CallAcos, class CallCurve, class CallE05d0, class Spill>
struct Adapter : Port<State> {
    CallB1720 &call_b1720;
    CallAcos &call_acos_fn;
    CallCurve &call_curve_fn;
    CallE05d0 &call_e05d0_fn;
    Spill &spill_fn;
    bool tracks_c1{};

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            CallB1720 &b1720, CallAcos &acos_fn, CallCurve &curve_fn, CallE05d0 &e05d0_fn,
            Spill &spill, bool c1)
        : Port<State>(state, cursor, trace, {}),
          call_b1720(b1720), call_acos_fn(acos_fn), call_curve_fn(curve_fn),
          call_e05d0_fn(e05d0_fn), spill_fn(spill), tracks_c1(c1) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case objects_table:
        case unit_entry:
        case tags_table:
        case objects_data_2:
        case load_target_x:
        case load_target_y: gp[eax] = value; break;
        case objects_data:
        case reload_unit_ptr_enable:
        case arg_out_vec: gp[ecx] = value; break;
        case unit_tag_handle:
        case arg_aim_vec_e05d0:
        case objects_table_2:
        case reload_unit_ptr_target:
        case load_target_z: gp[edx] = value; break;
        case arg_aim_vec:
        case arg_context_e05d0:
        case arg_aim_vec_tail: gp[esi] = value; break;
        case arg_context_enter:
        case arg_context_exit: gp[edi] = value; break;
        case tag_def_entry: gp[ebx] = value; break;
        case load_correction_enabled: set_low_byte(gp[eax], value); break;
        case unit_entry_2: gp[ebp] = value; break;
        case load_node_offset: gp[ecx] = sx16(value); break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.header_offset = gp[ebp];
        kept.tag_def = gp[ebx];
        kept.aim_vec = gp[esi];
        kept.context = gp[edi];
    }

    std::uint32_t open_frame_and_header_offset(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], 0x28u, 4);
        this->push(0xe18d3u, gp[ebx]);
        gp[eax] = this->flags.logic(handle & logic::handle_mask, 4);
        this->push(0xe18d9u, gp[ebp]);
        return gp[ebp] = 3u * gp[eax];
    }

    std::uint32_t shift_header_offset(std::uint32_t off) {
        return this->gp[ebp] = this->flags.shift(off, 2u, 4);
    }

    void save_esi() { this->push(0xe18eeu, this->gp[esi]); }
    void save_edi() { this->push(0xe1902u, this->gp[edi]); }

    std::uint32_t mask_tag_handle(std::uint32_t h) {
        return this->gp[edx] = this->flags.logic(h & logic::handle_mask, 4);
    }

    std::uint32_t shift_tag_index(std::uint32_t idx) {
        return this->gp[edx] = this->flags.shift(idx, 4u, 4);
    }

    void enter_b1720(Kept &kept) {
        this->call(0xe190eu, 0xe1913u, 0xb1720u, [&](State &v) { call_b1720(v); });
        refresh(kept);
    }

    bool angle_range_valid(std::uint32_t max_bits, std::uint32_t min_bits) {
        auto &x = this->s.xmm;
        x[0] = scalar(max_bits);
        this->flags.scalar_compare(x[0], scalar(min_bits), false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(range_invalid);
            return false;
        }
        return true;
    }

    void prepare_angle_eval(std::uint32_t neg_one, std::uint32_t z_bits) {
        auto &x = this->s.xmm;
        x[1] = _mm_xor_ps(x[1], x[1]);
        x[2] = x[0];
        x[0] = scalar(neg_one);
        this->flags.scalar_compare(x[0], scalar(z_bits), false);
    }

    std::uint32_t compute_angle_span(std::uint32_t min_bits) {
        auto &x = this->s.xmm;
        x[2] = _mm_sub_ss(x[2], scalar(min_bits));
        return xmm_bits(2u);
    }

    bool z_at_or_below_neg_one() {
        if (!this->flags.cf) {
            this->reached(z_clamped_low);
            return true;
        }
        return false;
    }

    bool z_negative(std::uint32_t z_bits) {
        this->flags.scalar_compare(this->s.xmm[1], scalar(z_bits), false);
        const bool neg = !this->flags.cf && !this->flags.zf;
        this->reached(neg ? z_acos : z_nonnegative);
        return neg;
    }

    void push_negated_z(std::uint32_t z_bits) {
        auto &fp = this->s.fp;
        fp.push(fp_math::ext(fp_math::f(z_bits)));
        if (tracks_c1) fp.status &= ~0x200u;
        fp.st(0) = -fp.st(0);
        if (tracks_c1) fp.status &= ~0x200u;
    }

    void call_acos(Kept &kept) {
        this->call(0xe195fu, 0xe1964u, 0x32ccd8u, [&](State &v) { call_acos_fn(v); });
        refresh(kept);
    }

    void reload_span_and_zero_xmm1(std::uint32_t span_bits) {
        auto &x = this->s.xmm;
        x[2] = scalar(span_bits);
        x[1] = _mm_xor_ps(x[1], x[1]);
    }

    void sub_from_half_pi(std::uint32_t half_pi_bits) {
        auto &fp = this->s.fp;
        fp.st(0) = fp_math::sub(fp_math::ext(fp_math::f(half_pi_bits)), fp.st(0));
    }

    std::uint32_t spill_pop_angle() {
        auto &fp = this->s.fp;
        const auto bits = spill_fn(fp.st(0), fp.status);
        fp.pop();
        return bits;
    }

    void set_xmm0(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }
    void set_xmm1(std::uint32_t bits) { this->s.xmm[1] = scalar(bits); }
    void set_xmm2(std::uint32_t bits) { this->s.xmm[2] = scalar(bits); }
    void set_xmm3(std::uint32_t bits) { this->s.xmm[3] = scalar(bits); }
    void set_xmm4(std::uint32_t bits) { this->s.xmm[4] = scalar(bits); }
    void set_xmm5(std::uint32_t bits) { this->s.xmm[5] = scalar(bits); }
    void set_xmm6(std::uint32_t bits) { this->s.xmm[6] = scalar(bits); }
    void set_xmm7(std::uint32_t bits) { this->s.xmm[7] = scalar(bits); }
    void set_xmm0_zero() { this->s.xmm[0] = this->s.xmm[1]; }

    void normalize_angle(std::uint32_t min_bits) {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(x[0], scalar(min_bits));
        x[0] = _mm_div_ss(x[0], x[2]);
    }

    bool t_below_zero() {
        this->flags.scalar_compare(this->s.xmm[1], this->s.xmm[0], false);
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(t_clamped_zero);
            return true;
        }
        return false;
    }

    bool t_above_one(std::uint32_t one_bits) {
        auto &x = this->s.xmm;
        x[1] = scalar(one_bits);
        this->flags.scalar_compare(x[0], x[1], false);
        const bool above = !this->flags.cf && !this->flags.zf;
        this->reached(above ? t_clamped_one : t_in_range);
        return above;
    }

    void clamp_xmm0_to_xmm1() { this->s.xmm[0] = this->s.xmm[1]; }

    std::uint32_t evaluate_curve(Kept &kept) {
        this->gp[eax] = 5u;
        this->call(0xe19a8u, 0xe19adu, 0x17f8a0u, [&](State &v) { call_curve_fn(v); });
        refresh(kept);
        return xmm_bits(0u);
    }

    bool compare_weight_positive(std::uint32_t zero_bits) {
        this->flags.scalar_compare(this->s.xmm[0], scalar(zero_bits), false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(weight_nonpositive);
            return false;
        }
        return true;
    }

    bool is_correction_enabled(std::uint32_t enabled) {
        this->test8(enabled);
        if (this->flags.zf) {
            this->reached(correction_disabled);
            return false;
        }
        return true;
    }

    void call_e05d0(std::uint32_t, std::uint32_t, Kept &kept) {
        auto &gp = this->gp;
        gp[edi] = gp[esp] + 0x20u;
        gp[ecx] = gp[esp] + 0x18u;
        this->call(0xe19e2u, 0xe19e7u, 0xe05d0u, [&](State &v) { call_e05d0_fn(v); });
        refresh(kept);
    }

    std::uint32_t node_position_addr(std::uint32_t unit, std::uint32_t) {
        return this->gp[eax] = unit + this->gp[ecx] + 0x28u;
    }

    std::uint32_t sub_z(std::uint32_t out_z, std::uint32_t node_z) {
        this->s.xmm[0] = _mm_sub_ss(scalar(out_z), scalar(node_z));
        return xmm_bits(0u);
    }
    void sub_x(std::uint32_t out_x, std::uint32_t node_x) {
        this->s.xmm[2] = _mm_sub_ss(scalar(out_x), scalar(node_x));
    }
    void sub_y(std::uint32_t out_y, std::uint32_t node_y) {
        this->s.xmm[1] = _mm_sub_ss(scalar(out_y), scalar(node_y));
    }

    std::uint32_t dot_fwd_and_target_addr(std::uint32_t unit_for_target) {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(x[6], x[1]);
        x[0] = ordered_mul_ss(x[7], x[2]);
        return this->gp[edx] = this->flags.plus(unit_for_target, logic::unit_field::aim_target_vec, 4);
    }

    void finish_dot_fwd() {
        auto &x = this->s.xmm;
        x[4] = ordered_add_ss(x[4], x[0]);
    }

    void mul_left_y(std::uint32_t left_y) {
        auto &x = this->s.xmm;
        x[0] = scalar(left_y);
        x[5] = ordered_mul_ss(x[0], x[1]);
    }

    void mul_left_x() {
        auto &x = this->s.xmm;
        x[3] = ordered_mul_ss(x[1], x[2]);
    }

    bool compare_forward_and_finish_dot_left(std::uint32_t tx_bits, std::uint32_t min_fwd) {
        auto &x = this->s.xmm;
        x[2] = scalar(tx_bits);
        this->flags.scalar_compare(x[2], scalar(min_fwd), false);
        x[5] = ordered_add_ss(x[5], x[3]);
        const bool keep = !this->flags.cf && !this->flags.zf;
        this->reached(keep ? forward_kept : forward_clamped);
        return keep;
    }

    void compute_forward_error() { this->s.xmm[2] = _mm_sub_ss(this->s.xmm[2], this->s.xmm[4]); }
    void move_fwd_err_to_xmm3() { this->s.xmm[3] = this->s.xmm[2]; }
    void compute_lateral_error() { this->s.xmm[4] = _mm_sub_ss(this->s.xmm[4], this->s.xmm[5]); }
    void compute_vertical_error(std::uint32_t dz_bits) {
        this->s.xmm[5] = _mm_sub_ss(this->s.xmm[5], scalar(dz_bits));
    }

    void scale_fwd_step1() {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], x[3]);
    }

    void scale_fwd_step2(std::uint32_t weight_bits) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(x[2], scalar(weight_bits));
    }

    void scale_left(std::uint32_t weight_bits) {
        auto &x = this->s.xmm;
        x[3] = ordered_mul_ss(x[3], x[4]);
        x[3] = ordered_mul_ss(x[3], scalar(weight_bits));
    }

    std::uint32_t combine_y(std::uint32_t out_y) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(x[0], x[3]);
        x[6] = ordered_mul_ss(x[6], x[2]);
        x[0] = ordered_add_ss(x[0], x[6]);
        x[0] = ordered_add_ss(x[0], scalar(out_y));
        return xmm_bits(0u);
    }

    void scale_x_left_term() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[3]);
    }

    void scale_up(std::uint32_t weight_bits) {
        auto &x = this->s.xmm;
        x[4] = ordered_mul_ss(x[4], x[5]);
        x[4] = ordered_mul_ss(x[4], scalar(weight_bits));
    }

    std::uint32_t combine_x(std::uint32_t out_x) {
        auto &x = this->s.xmm;
        x[7] = ordered_mul_ss(x[7], x[2]);
        x[1] = ordered_add_ss(x[1], x[7]);
        x[1] = ordered_add_ss(x[1], scalar(out_x));
        return xmm_bits(1u);
    }

    std::uint32_t combine_z() {
        auto &x = this->s.xmm;
        x[0] = ordered_add_ss(x[0], x[4]);
        return xmm_bits(0u);
    }

    void restore_after_b1720() {
        this->call(0xe1b29u, 0xe1b2eu, 0xb1720u, [&](State &v) { call_b1720(v); });
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe1b2eu);
        gp[esi] = this->pop(0xe1b2fu);
        gp[ebp] = this->pop(0xe1b30u);
        gp[ebx] = this->pop(0xe1b31u);
        gp[esp] = this->flags.plus(gp[esp], 0x28u, 4);
    }

    void exit_b1720_and_finish(Kept &) {
        restore_after_b1720();
        this->ret(0xe1b35u, 12u);
        this->publish(0xe1b35u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::apply_aim_correction(memory, *this, this->gp[eax]);
    }
};

template<class State, class Reference, class CallB1720, class CallAcos, class CallCurve, class CallE05d0, class Spill>
bool bridge(State &state, Reference reference, CallB1720 b1720, CallAcos acos_fn,
            CallCurve curve_fn, CallE05d0 e05d0_fn, Spill spill, bool tracks_c1) {
    return run_owner(state, 0xe18d0u, 0xe1b35u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, CallB1720, CallAcos, CallCurve, CallE05d0, Spill>{
                v, cursor, trace, b1720, acos_fn, curve_fn, e05d0_fn, spill, tracks_c1};
        });
}

} // namespace halo2::native_unit_aim_correction_detail
