#pragma once
// Boundary adapter for unit acceleration update, D05A0
// (native_tu15_unit_acceleration_update_systems.hpp).
// EDI = unit handle, RET 0. Directly calls E65A0 (RET 0) and D35C0 (RET 8);
// dispatches 13B360 (RET 0).
// HALO2_REFERENCE_UNIT_ACCELERATION_UPDATE=1 restores the translated body.
// HALO2_VERIFY_UNIT_ACCELERATION_UPDATE=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_unit_acceleration_update_systems.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <cmath>
#include <iterator>

namespace halo2::native_unit_acceleration_update_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_unit_acceleration_update;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;
using Kept = logic::Kept;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_UNIT_ACCELERATION_UPDATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_UNIT_ACCELERATION_UPDATE");
    return value;
}

enum Branch : unsigned {
    flag_bit2_clear,
    aa_nonzero,
    e65a0_false,
    e65a0_true,
    d35c0_false,
    blocked_by_state,
    thresh1_inactive,
    thresh1_exceeded_x,
    thresh1_exceeded_y,
    thresh1_exceeded_z,
    thresh1_below,
    thresh2_inactive,
    thresh2_no_parent,
    thresh2_no_seat,
    thresh2_session_not2,
    thresh2_deferred_blocked,
    thresh2_deferred_ok,
    thresh2_exceeded_x,
    thresh2_exceeded_y,
    thresh2_exceeded_z,
    thresh2_below,
    smooth_normal,
    smooth_fast,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Unit acceleration update"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xd05a0u, 0xd05a6u, 0xd05bbu, 0xd05bfu, 0xd05d3u, 0xd05d9u, 0xd05dfu,
    0xd05edu, 0xd05f0u, 0xd05f4u,
    0xd0630u, 0xd0636u, 0xd063cu, 0xd0642u, 0xd0648u, 0xd064eu,
    0xd0659u, 0xd0662u, 0xd0676u, 0xd0680u,
    0xd068au, 0xd0690u, 0xd069cu, 0xd06a2u, 0xd06aau, 0xd06b0u, 0xd06b6u,
    0xd06ceu, 0xd06d4u, 0xd06e0u, 0xd06e6u, 0xd06f2u, 0xd06f8u,
    0xd0704u, 0xd0716u, 0xd0728u, 0xd072eu, 0xd0734u, 0xd0738u,
    0xd0740u, 0xd0758u, 0xd075eu, 0xd0764u,
    0xd076cu, 0xd077eu, 0xd0784u, 0xd0788u, 0xd0796u, 0xd079cu, 0xd07a2u, 0xd07a6u, 0xd07aau,
    0xd07b4u, 0xd07c0u, 0xd07c6u, 0xd07ccu, 0xd07d0u, 0xd07e7u, 0xd07e7u,
    0xd07f1u, 0xd07fcu, 0xd0806u, 0xd080fu, 0xd0815u, 0xd0833u, 0xd0833u,
    0xd083du, 0xd0841u, 0xd0845u, 0xd0849u, 0xd084fu, 0xd0853u, 0xd0859u,
    0xd085du, 0xd0863u, 0xd0867u, 0xd086du, 0xd0873u,
    0xd087eu, 0xd0886u, 0xd088eu,
    0xd0896u, 0xd089cu, 0xd08a4u, 0xd08b4u, 0xd08bau, 0xd08c2u, 0xd08cfu,
    0xd08d5u, 0xd08ddu, 0xd08f1u, 0xd08f9u, 0xd0908u, 0xd0914u, 0xd091cu, 0xd0928u, 0xd0938u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline __m128 scalar(std::uint32_t bits) { return _mm_set_ss(fp_math::f(bits)); }
inline std::uint32_t sx16(std::uint32_t v) { return std::uint32_t(std::int32_t(std::int16_t(v))); }

template<class State, class CheckE65a0, class QueryD35c0, class Dispatch>
struct Adapter : Port<State> {
    CheckE65a0 &check_e65a0;
    QueryD35c0 &query_d35c0_fn;
    Dispatch &dispatch;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            CheckE65a0 &e65a0, QueryD35c0 &d35c0, Dispatch &disp)
        : Port<State>(state, cursor, trace, {}),
          check_e65a0(e65a0), query_d35c0_fn(d35c0), dispatch(disp) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case objects_table:
        case objects_data_recheck:
        case load_parent_handle:
        case session_table:
        case copy_pos_z:
        case copy_vel_z: gp[ecx] = value; break;
        case objects_data_initial:
        case unit_entry_recheck:
        case game_time_table:
        case copy_pos_x:
        case copy_vel_x:
        case smooth_flags_read: gp[edx] = value; break;
        case unit_entry_initial: gp[esi] = value; break;
        case unit_flags_read: gp[ebx] = value; break;
        case motion_flags_read: set_low_byte(gp[edx], value); break;
        case extra_state_read: set_low_byte(gp[eax], value); break;
        case tick_rate_read: gp[eax] = sx16(value); break;
        case copy_pos_y:
        case copy_vel_y:
        case fast_flags_read: gp[eax] = value; break;
        default: break;
        }
    }
    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t slot(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t xmm_bits(unsigned reg) const { return fp_math::u(_mm_cvtss_f32(this->s.xmm[reg])); }

    void refresh(Kept &kept) {
        auto &gp = this->gp;
        kept.handle = gp[edi];
        kept.unit = gp[esi];
        kept.blocked = gp[ebx] & 0xffu;
    }

    std::uint32_t open_frame_and_offset(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(handle & logic::handle_mask, 4);
        gp[esp] = this->flags.minus(gp[esp], 0x6cu, 4);
        this->push(0xd05b3u, gp[ebx]);
        gp[eax] = 3u * gp[eax];
        gp[eax] = this->flags.shift(gp[eax], 2u, 4);
        this->push(0xd05bau, gp[esi]);
        return gp[eax];
    }

    std::uint32_t clear_bit26(std::uint32_t v) { return this->gp[ebx] = this->flags.logic(v & 0xfbffffffu, 4); }
    std::uint32_t clear_bit25(std::uint32_t v) { return this->gp[edx] = this->flags.logic(v & 0xfdffffffu, 4); }

    bool has_motion_bit2(std::uint32_t b) {
        auto &gp = this->gp;
        set_low_byte(gp[edx], this->flags.right(b & 0xffu, 2u, 1, false));
        this->flags.logic((gp[edx] & 0xffu) & 1u, 1);
        if (this->flags.zf) {
            this->reached(flag_bit2_clear);
            return false;
        }
        return true;
    }

    bool extra_is_nonzero(std::uint32_t b) {
        this->test8(b);
        if (!this->flags.zf) {
            this->reached(aa_nonzero);
            return true;
        }
        return false;
    }

    bool query_e65a0_allows(Kept &kept) {
        auto &gp = this->gp;
        gp[eax] = kept.handle;
        this->call(0xd0600u, 0xd0605u, 0xe65a0u, [&](State &v) { check_e65a0(v); });
        refresh(kept);
        this->test8(gp[eax]);
        const bool allows = !this->flags.zf;
        this->reached(allows ? e65a0_true : e65a0_false);
        return allows;
    }

    void set_blocked_one(Kept &kept) {
        set_low_byte(this->gp[ebx], 1u);
        kept.blocked = 1u;
    }

    void clear_blocked(Kept &kept) {
        set_low_byte(this->gp[ebx], this->flags.logic(0u, 1));
        kept.blocked = 0u;
    }

    bool query_d35c0(Kept &kept) {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x2cu;
        this->push(0xd0613u, gp[eax]);
        gp[ecx] = gp[esp] + 0x44u;
        this->push(0xd0618u, gp[ecx]);
        gp[eax] = kept.handle;
        this->call(0xd061bu, 0xd0620u, 0xd35c0u, [&](State &v) { query_d35c0_fn(v); });
        refresh(kept);
        this->test8(gp[eax]);
        if (this->flags.zf) {
            this->reached(d35c0_false);
            return false;
        }
        return true;
    }

    bool not_blocked(Kept &kept) {
        this->test8(kept.blocked);
        if (!this->flags.zf) {
            this->reached(blocked_by_state);
            return false;
        }
        return true;
    }

    void load_xmm0(std::uint32_t bits) { this->s.xmm[0] = scalar(bits); }
    void load_xmm1(std::uint32_t bits) { this->s.xmm[1] = scalar(bits); }
    void load_xmm2(std::uint32_t bits) { this->s.xmm[2] = scalar(bits); }
    void load_xmm3(std::uint32_t bits) { this->s.xmm[3] = scalar(bits); }
    void load_xmm4(std::uint32_t bits) { this->s.xmm[4] = scalar(bits); }
    void load_xmm5(std::uint32_t bits) { this->s.xmm[5] = scalar(bits); }

    void cross_step1(std::uint32_t fwd_x, std::uint32_t fwd_y) {
        auto &x = this->s.xmm;
        x[7] = ordered_mul_ss(x[1], x[4]);
        x[4] = ordered_mul_ss(x[4], scalar(fwd_x));
        x[0] = ordered_mul_ss(x[2], scalar(fwd_y));
        x[7] = _mm_sub_ss(x[7], x[0]);
        x[0] = ordered_mul_ss(x[1], x[5]);
    }

    void cross_step2(std::uint32_t fwd_x) {
        auto &x = this->s.xmm;
        x[3] = ordered_mul_ss(x[2], scalar(fwd_x));
        x[3] = _mm_sub_ss(x[3], x[0]);
    }

    void cross_step3(std::uint32_t fwd_y) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(scalar(fwd_y), x[5]);
    }

    void diff_pos_z(std::uint32_t pos_z, std::uint32_t prev_z) {
        this->s.xmm[5] = _mm_sub_ss(scalar(pos_z), scalar(prev_z));
    }

    void finish_left_z() {
        auto &x = this->s.xmm;
        x[0] = _mm_sub_ss(x[0], x[4]);
    }

    void diff_pos_y(std::uint32_t pos_y, std::uint32_t prev_y) {
        this->s.xmm[4] = _mm_sub_ss(scalar(pos_y), scalar(prev_y));
    }

    void diff_pos_x(std::uint32_t pos_x, std::uint32_t prev_x) {
        this->s.xmm[3] = _mm_sub_ss(scalar(pos_x), scalar(prev_x));
    }

    void scale_velocities(std::uint32_t) {
        auto &x = this->s.xmm;
        x[6] = _mm_cvtsi32_ss(x[6], std::int32_t(this->gp[eax]));
        x[3] = ordered_mul_ss(x[3], x[6]);
        x[4] = ordered_mul_ss(x[4], x[6]);
        x[5] = ordered_mul_ss(x[5], x[6]);
    }

    void accel_x_from_vel(std::uint32_t prev_vx) {
        auto &x = this->s.xmm;
        x[3] = _mm_sub_ss(x[3], scalar(prev_vx));
        x[3] = ordered_mul_ss(x[3], x[6]);
    }

    void accel_y_from_vel(std::uint32_t prev_vy) {
        auto &x = this->s.xmm;
        x[4] = _mm_sub_ss(x[4], scalar(prev_vy));
        x[4] = ordered_mul_ss(x[4], x[6]);
    }

    void accel_z_from_vel(std::uint32_t prev_vz) {
        auto &x = this->s.xmm;
        x[5] = _mm_sub_ss(x[5], scalar(prev_vz));
        x[5] = ordered_mul_ss(x[5], x[6]);
    }

    void project_x_part1(std::uint32_t fwd_y) {
        auto &x = this->s.xmm;
        x[6] = scalar(fwd_y);
        x[1] = ordered_mul_ss(x[1], x[5]);
        x[6] = ordered_mul_ss(x[6], x[4]);
        x[1] = ordered_add_ss(x[1], x[6]);
    }

    void project_x_part2(std::uint32_t fwd_x, std::uint32_t scale_x) {
        auto &x = this->s.xmm;
        x[6] = scalar(fwd_x);
        x[0] = ordered_mul_ss(x[0], x[5]);
        x[6] = ordered_mul_ss(x[6], x[3]);
        x[1] = ordered_add_ss(x[1], x[6]);
        x[1] = ordered_mul_ss(x[1], scalar(scale_x));
    }

    void push_x87(std::uint32_t bits) { this->s.fp.push(fp_math::ext(fp_math::f(bits))); }

    std::uint32_t spill_pop_x87() {
        const auto bits = fp_math::u(fp_math::spill(this->s.fp.st(0)));
        this->s.fp.pop();
        return bits;
    }

    void project_y_and_abs_x(std::uint32_t left_y, std::uint32_t scale_y) {
        auto &x = this->s.xmm;
        x[1] = scalar(left_y);
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
        x[1] = ordered_mul_ss(x[1], x[4]);
        x[0] = ordered_add_ss(x[0], x[1]);
        x[7] = ordered_mul_ss(x[7], x[3]);
        x[0] = ordered_add_ss(x[0], x[7]);
        x[0] = ordered_mul_ss(x[0], scalar(scale_y));
    }

    void project_z_part1(std::uint32_t up_y, std::uint32_t up_x) {
        auto &x = this->s.xmm;
        x[0] = scalar(up_y);
        x[2] = ordered_mul_ss(x[2], x[5]);
        x[0] = ordered_mul_ss(x[0], x[4]);
        x[2] = ordered_add_ss(x[2], x[0]);
        x[0] = scalar(up_x);
    }

    void project_z_part2_and_abs_y(std::uint32_t scale_z) {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(x[0], x[3]);
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
        x[2] = ordered_add_ss(x[2], x[0]);
        x[2] = ordered_mul_ss(x[2], scalar(scale_z));
    }

    void abs_z_and_cmp_thresh1(std::uint32_t thresh1) {
        auto &x = this->s.xmm;
        this->s.fp.st(0) = std::fabs(this->s.fp.st(0));
        x[0] = scalar(thresh1);
        x[1] = _mm_xor_ps(x[1], x[1]);
        this->flags.scalar_compare(x[0], x[1], false);
    }

    bool thresh1_active() {
        if (this->flags.cf || this->flags.zf) {
            this->reached(thresh1_inactive);
            return false;
        }
        return true;
    }

    bool exceeds_thresh1() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[2], x[0], false);
        if (!this->flags.cf && !this->flags.zf) { this->reached(thresh1_exceeded_x); return true; }
        this->flags.scalar_compare(x[3], x[0], false);
        if (!this->flags.cf && !this->flags.zf) { this->reached(thresh1_exceeded_y); return true; }
        this->flags.scalar_compare(x[4], x[0], false);
        if (!this->flags.cf && !this->flags.zf) { this->reached(thresh1_exceeded_z); return true; }
        this->reached(thresh1_below);
        return false;
    }

    std::uint32_t or_bit25(std::uint32_t v) { return this->flags.logic(v | 0x2000000u, 4); }

    bool thresh2_active(std::uint32_t thresh2) {
        auto &x = this->s.xmm;
        x[0] = scalar(thresh2);
        this->flags.scalar_compare(x[0], x[1], false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(thresh2_inactive);
            return false;
        }
        return true;
    }

    bool has_parent(std::uint32_t parent) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] | logic::none, 4);
        this->flags.minus(parent, gp[eax], 4);
        if (this->flags.zf) {
            this->reached(thresh2_no_parent);
            return false;
        }
        return true;
    }

    bool has_seat(std::uint32_t seat) {
        this->flags.minus(seat & 0xffffu, this->gp[eax] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(thresh2_no_seat);
            return false;
        }
        return true;
    }

    bool session_is_two(std::uint32_t mode) {
        this->flags.minus(mode, 2u, 4);
        if (!this->flags.zf) {
            this->reached(thresh2_session_not2);
            return false;
        }
        return true;
    }

    bool deferred_session_allows(Kept &kept) {
        auto route = [&](State &v, std::uint32_t target, std::uint32_t site) { dispatch(v, target, site); };
        this->call_routed(route, 0xd081bu, 0xd0820u, 0x13b360u);
        refresh(kept);
        this->test8(this->gp[eax]);
        const bool ok = this->flags.zf;
        this->reached(ok ? thresh2_deferred_ok : thresh2_deferred_blocked);
        return ok;
    }

    bool exceeds_thresh2() {
        auto &x = this->s.xmm;
        this->flags.scalar_compare(x[2], x[0], false);
        if (!this->flags.cf && !this->flags.zf) { this->reached(thresh2_exceeded_x); return true; }
        this->flags.scalar_compare(x[3], x[0], false);
        if (!this->flags.cf && !this->flags.zf) { this->reached(thresh2_exceeded_y); return true; }
        this->flags.scalar_compare(x[4], x[0], false);
        if (!this->flags.cf && !this->flags.zf) { this->reached(thresh2_exceeded_z); return true; }
        this->reached(thresh2_below);
        return false;
    }

    std::uint32_t or_bit26(std::uint32_t v) { return this->flags.logic(v | 0x4000000u, 4); }

    std::uint32_t zero_xmm0() {
        auto &x = this->s.xmm;
        x[0] = _mm_xor_ps(x[0], x[0]);
        return xmm_bits(0u);
    }

    bool wants_fast_smooth(std::uint32_t sflags) {
        auto &gp = this->gp;
        gp[edx] = this->flags.right(sflags, 0x1cu, 4, false);
        this->flags.logic((gp[edx] & 0xffu) & 1u, 1);
        const bool fast = !this->flags.zf;
        this->reached(fast ? smooth_fast : smooth_normal);
        return fast;
    }

    std::uint32_t clear_bit28(std::uint32_t v) { return this->gp[eax] = this->flags.logic(v & 0xefffffffu, 4); }

    std::uint32_t smooth_xz(std::uint32_t prev_bits, std::uint32_t raw_bits) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(scalar(prev_bits), x[0]);
        x[3] = ordered_mul_ss(scalar(raw_bits), x[1]);
        x[2] = ordered_add_ss(x[2], x[3]);
        return xmm_bits(2u);
    }

    std::uint32_t smooth_y(std::uint32_t raw_bits, std::uint32_t prev_bits) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(scalar(raw_bits), x[1]);
        x[3] = ordered_mul_ss(x[0], scalar(prev_bits));
        x[2] = ordered_add_ss(x[2], x[3]);
        return xmm_bits(2u);
    }

    std::uint32_t smooth_z(std::uint32_t prev_bits, std::uint32_t raw_bits) {
        auto &x = this->s.xmm;
        x[2] = ordered_mul_ss(scalar(prev_bits), x[0]);
        x[0] = ordered_mul_ss(scalar(raw_bits), x[1]);
        x[2] = ordered_add_ss(x[2], x[0]);
        return xmm_bits(2u);
    }

    void finish() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0xd0940u);
        gp[ebx] = this->pop(0xd0941u);
        gp[esp] = this->flags.plus(gp[esp], 0x6cu, 4);
        this->ret(0xd0945u, 0u);
        this->publish(0xd0945u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::update_acceleration(memory, *this, this->gp[edi]);
    }
};

template<class State, class Reference, class CheckE65a0, class QueryD35c0, class Dispatch>
bool bridge(State &state, Reference reference, CheckE65a0 e65a0, QueryD35c0 d35c0, Dispatch dispatch) {
    return run_owner(state, 0xd05a0u, 0xd0945u, reference_mode(), verify_mode(), coverage(), summary(), reference,
        [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, CheckE65a0, QueryD35c0, Dispatch>{v, cursor, trace, e65a0, d35c0, dispatch};
        });
}

} // namespace halo2::native_unit_acceleration_update_detail
