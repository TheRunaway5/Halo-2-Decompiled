#pragma once
// Boundary adapter for unit vehicle-airborne AI alert update, E58D0
// (native_tu15_unit_vehicle_airborne_alert_systems.hpp).
// Stack argument: [esp+4] unit handle (RET 4).
// Calls direct children BBE00 (RET 0), 16C620 (RET 24), 30BD0 (RET 0),
// 203AA0 (RET 8) and dispatched children E04B0 (RET 0), 24570 (RET 0).
// HALO2_REFERENCE_UNIT_VEHICLE_AIRBORNE_ALERT=1 restores the translated body.
// HALO2_VERIFY_UNIT_VEHICLE_AIRBORNE_ALERT=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_unit_vehicle_airborne_alert_systems.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include <iterator>
#include <tuple>

namespace halo2::native_unit_vehicle_airborne_alert_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_unit_vehicle_airborne_alert;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_UNIT_VEHICLE_AIRBORNE_ALERT");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_UNIT_VEHICLE_AIRBORNE_ALERT");
    return value;
}

enum Branch : unsigned {
    veh_flag_clear,
    veh_flag_set,
    no_ai_actor_init,
    has_ai_actor_init,
    anim_is_c3,
    anim_not_c3,
    elapsed_le_4s,
    elapsed_gt_4s,
    veh_air_le_1s,
    veh_air_gt_1s,
    first_check,
    has_prev_check,
    cooldown_not_elapsed,
    cooldown_elapsed,
    ray1_flags_84000d,
    ray1_flags_800001,
    ray1_hit,
    ray1_miss,
    vel_too_small,
    vel_ok,
    ray2_flags_84000d,
    ray2_flags_800001,
    ray2_miss,
    ray2_hit,
    ray2_normal_steep,
    ray2_normal_flat,
    no_ai_actor_post,
    has_ai_actor_post,
    stim_fall,
    stim_check_speed,
    stim_low_speed,
    stim_high_speed,
    stim_spin,
    stim_jump_angle,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Unit vehicle airborne alert"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xe58d6u, 0xe58dbu, 0xe58dfu, 0xe58f1u, 0xe58f5u,
    0xe5900u, 0xe5904u, 0xe5906u, 0xe5914u, 0xe5918u,
    0xe5923u, 0xe592du, 0xe593au, 0xe5941u, 0xe594fu,
    0xe5955u, 0xe5958u, 0xe595du, 0xe5977u, 0xe5986u,
    0xe5995u, 0xe59b2u, 0xe59c5u, 0xe59cau, 0xe59d2u,
    0xe59d6u, 0xe59e4u, 0xe59edu, 0xe59f3u, 0xe59fdu,
    0xe5a06u, 0xe5a10u, 0xe5a14u, 0xe5a1au, 0xe5a26u,
    0xe5a2cu, 0xe5a35u, 0xe5a3bu, 0xe5a46u, 0xe5a4cu,
    0xe5a52u, 0xe5a86u, 0xe5a90u, 0xe5a98u, 0xe5aa0u,
    0xe5aa5u, 0xe5aadu, 0xe5ab3u, 0xe5abfu, 0xe5ac5u,
    0xe5adfu, 0xe5aeau, 0xe5b02u, 0xe5b0au, 0xe5b10u,
    0xe5b16u, 0xe5b27u, 0xe5b2du, 0xe5b3eu, 0xe5b44u,
    0xe5b51u, 0xe5b5bu, 0xe5b61u, 0xe5b77u, 0xe5b7du,
    0xe5b83u, 0xe5b89u, 0xe5bbfu, 0xe5bc3u, 0xe5bc7u,
    0xe5bcbu, 0xe5bcfu, 0xe5bd5u, 0xe5bdcu, 0xe5be0u,
    0xe5be8u, 0xe5becu, 0xe5c02u, 0xe5c0au, 0xe5c1eu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class Dispatch, class Direct>
struct Adapter : Port<State> {
    Dispatch &dispatch_child;
    Direct &direct_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            Dispatch &dispatch_in, Direct &direct_in)
        : Port<State>(state, cursor, trace, {}),
          dispatch_child(dispatch_in),
          direct_child(direct_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case object_headers_ptr:
        case parent_handle:
        case tag_instances_ptr:
        case vehicle_def_flags:
        case current_tick:
        case world_up_ptr:
        case gravity_ptr:
        case ray2_hit_z:
            gp[eax] = value;
            break;
        case object_data_ptr:
        case vehicle_def_datum:
        case vehicle_def_ptr:
        case game_time_ptr:
        case ray2_hit_x:
            gp[ecx] = value;
            break;
        case unit_anim_mgr_off:
        case ticks_per_sec:
            gp[ecx] = sextend16(value);
            break;
        case arg_unit_handle:
            gp[ebp] = value;
            break;
        case unit_ptr:
        case unit_ai_actor_post:
            gp[edi] = value;
            break;
        case vehicle_ptr:
        case unit_last_check_tick:
        case ray2_hit_y:
            gp[edx] = value;
            break;
        case vehicle_airborne_byte:
            gp[edx] = value & 0xffu;
            break;
        case unit_seat_tick:
            gp[ebx] = value;
            break;
        case vehicle_reload_after_ray1:
        case vehicle_reload_after_ray2:
            gp[esi] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void call_direct(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->call(pc, next, target, [&](State &v) { direct_child(v, target); });
    }

    void call_dispatch(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->call(pc, next, target, [&](State &v) { dispatch_child(v, target, pc); });
    }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
    }

    void save_ebp() { this->push(0xe58deu, this->gp[ebp]); }

    std::uint32_t unit_slot_and_save_edi(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = gp[ebp];
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[edx] = gp[eax] + gp[eax] * 2u;
        this->push(0xe58f0u, gp[edi]);
        return gp[edx];
    }

    std::uint32_t parent_slot(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        return gp[eax] = gp[eax] + gp[eax] * 2u;
    }

    std::uint32_t tag_offset(std::uint32_t) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(gp[ecx] & 0xffffu, 4);
        return gp[ecx] = this->flags.shift(gp[ecx], 4u, 4);
    }

    bool test_vehicle_flag(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(gp[eax], 6u, 4, false);
        this->flags.logic(gp[eax] & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::veh_flag_clear);
            return false;
        }
        this->reached(Branch::veh_flag_set);
        return true;
    }

    bool has_ai_actor_init(std::uint32_t actor) {
        this->flags.minus(actor, logic::none_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_ai_actor_init);
            return false;
        }
        this->reached(Branch::has_ai_actor_init);
        return true;
    }

    std::uint32_t anim_action_addr(std::uint32_t) const {
        return this->gp[ecx] + this->gp[edi] + 0x7cu;
    }

    bool is_excluded_anim(std::uint32_t act) {
        this->flags.minus(act, logic::excluded_anim_action, 4);
        if (this->flags.zf) {
            this->reached(Branch::anim_is_c3);
            return true;
        }
        this->reached(Branch::anim_not_c3);
        return false;
    }

    void save_ebx() { this->push(0xe595cu, this->gp[ebx]); }
    void save_esi() { this->push(0xe5963u, this->gp[esi]); }

    bool seat_elapsed_exceeds_4s(std::uint32_t cur_tick, std::uint32_t seat_tick, std::uint32_t) {
        auto &gp = this->gp;
        gp[esi] = this->flags.minus(cur_tick, seat_tick, 4);
        gp[ebx] = gp[ecx] * 4u;
        this->flags.minus(gp[esi], gp[ebx], 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::elapsed_le_4s);
            return false;
        }
        this->reached(Branch::elapsed_gt_4s);
        return true;
    }

    bool airborne_exceeds_1s(std::uint32_t) {
        this->flags.minus(this->gp[edx], this->gp[ecx], 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::veh_air_le_1s);
            return false;
        }
        this->reached(Branch::veh_air_gt_1s);
        return true;
    }

    bool is_first_check(std::uint32_t last_tick) {
        this->flags.minus(last_tick, logic::none_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::first_check);
            return true;
        }
        this->reached(Branch::has_prev_check);
        return false;
    }

    bool cooldown_elapsed(std::uint32_t half_bits) {
        auto &gp = this->gp;
        auto &x = this->s.xmm;
        x[0] = _mm_cvtsi32_ss(x[0], static_cast<std::int32_t>(gp[ecx]));
        x[0] = ordered_mul_ss(x[0], _mm_set_ss(fp_math::f(half_bits)));
        x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(gp[edx]));
        x[0] = ordered_add_ss(x[0], x[1]);
        x[1] = _mm_cvtsi32_ss(x[1], static_cast<std::int32_t>(gp[eax]));
        this->flags.scalar_compare(x[1], x[0], false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::cooldown_not_elapsed);
            return false;
        }
        this->reached(Branch::cooldown_elapsed);
        return true;
    }

    void query_origin_1() {
        auto &gp = this->gp;
        gp[esi] = gp[esp] + 0x10u;
        gp[eax] = gp[ebp];
        set_low_byte(gp[ebx], this->flags.logic(0u, 1));
        call_direct(0xe59c0u, 0xe59c5u, 0xbbe00u);
    }

    void load_xmm(unsigned reg, Access access, std::uint32_t addr) {
        const auto bits = this->read(sites[unsigned(access)], addr, 4);
        this->s.xmm[reg] = _mm_set_ss(fp_math::f(bits));
    }

    void mul_xmm(unsigned dst, unsigned src) {
        this->s.xmm[dst] = ordered_mul_ss(this->s.xmm[dst], this->s.xmm[src]);
    }

    std::uint32_t mul_xmm_ret(unsigned dst, unsigned src) {
        this->s.xmm[dst] = ordered_mul_ss(this->s.xmm[dst], this->s.xmm[src]);
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[dst]));
    }

    std::uint32_t sub_xmm(unsigned dst, unsigned src) {
        this->s.xmm[dst] = _mm_sub_ss(this->s.xmm[dst], this->s.xmm[src]);
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[dst]));
    }

    std::uint32_t mul_and_sub(unsigned m_dst, unsigned m_src, unsigned s_dst) {
        auto &x = this->s.xmm;
        x[m_dst] = ordered_mul_ss(x[m_dst], x[m_src]);
        x[s_dst] = _mm_sub_ss(x[s_dst], x[m_dst]);
        return fp_math::u(_mm_cvtss_f32(x[s_dst]));
    }

    void set_eax_handle() { this->gp[eax] = this->gp[ebp]; }

    bool cast_ray_1() {
        auto &gp = this->gp;
        call_dispatch(0xe5a59u, 0xe5a5eu, 0xe04b0u);
        this->flags.logic(gp[eax] & 0xffu, 1);
        gp[eax] = gp[esp] + 0x38u;
        this->push(0xe5a64u, gp[eax]);
        this->push(0xe5a65u, logic::none_handle);
        this->push(0xe5a67u, logic::none_handle);
        gp[ecx] = gp[esp] + 0x2cu;
        gp[edx] = gp[esi];
        this->push(0xe5a6fu, gp[ecx]);
        this->push(0xe5a70u, gp[edx]);
        if (this->flags.zf) {
            this->reached(Branch::ray1_flags_84000d);
            this->push(0xe5a7au, logic::ray_flags_normal);
        } else {
            this->reached(Branch::ray1_flags_800001);
            this->push(0xe5a73u, logic::ray_flags_alt);
        }
        call_direct(0xe5a7fu, 0xe5a84u, 0x16c620u);
        this->flags.logic(gp[eax] & 0xffu, 1);
        return !this->flags.zf;
    }

    bool ray1_did_hit(bool hit) {
        this->reached(hit ? Branch::ray1_hit : Branch::ray1_miss);
        return hit;
    }

    std::uint32_t compute_vel_z() {
        auto &x = this->s.xmm;
        x[1] = ordered_mul_ss(x[1], x[0]);
        x[2] = ordered_mul_ss(x[2], x[0]);
        x[1] = _mm_sub_ss(x[1], x[2]);
        return fp_math::u(_mm_cvtss_f32(x[1]));
    }

    void set_fall_flag_and_norm_arg() {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x2cu;
        set_low_byte(gp[ebx], 1u);
    }

    void normalize_velocity() { call_direct(0xe5ae5u, 0xe5aeau, 0x30bd0u); }

    bool vel_len_exceeds(std::uint32_t min_bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(fp_math::f(min_bits)), false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::vel_too_small);
            return false;
        }
        this->reached(Branch::vel_ok);
        return true;
    }

    void query_origin_2() {
        auto &gp = this->gp;
        gp[esi] = gp[esp] + 0x10u;
        gp[eax] = gp[ebp];
        call_direct(0xe5afdu, 0xe5b02u, 0xbbe00u);
    }

    std::uint32_t ray2_step_x() {
        auto &x = this->s.xmm;
        x[1] = x[0];
        x[1] = ordered_mul_ss(x[1], x[3]);
        x[2] = _mm_sub_ss(x[2], x[1]);
        return fp_math::u(_mm_cvtss_f32(x[2]));
    }

    std::uint32_t ray2_step_y() {
        auto &x = this->s.xmm;
        x[2] = x[1];
        x[2] = ordered_mul_ss(x[2], x[3]);
        x[4] = _mm_sub_ss(x[4], x[2]);
        return fp_math::u(_mm_cvtss_f32(x[4]));
    }

    void ray2_mul_z() {
        auto &x = this->s.xmm;
        x[4] = x[2];
        x[4] = ordered_mul_ss(x[4], x[3]);
    }

    std::tuple<std::uint32_t, std::uint32_t, std::uint32_t> ray2_scale_deltas() {
        auto &x = this->s.xmm;
        x[0] = ordered_mul_ss(x[0], x[3]);
        x[1] = ordered_mul_ss(x[1], x[3]);
        x[2] = ordered_mul_ss(x[2], x[3]);
        return {fp_math::u(_mm_cvtss_f32(x[0])),
                fp_math::u(_mm_cvtss_f32(x[1])),
                fp_math::u(_mm_cvtss_f32(x[2]))};
    }

    bool cast_ray_2() {
        auto &gp = this->gp;
        call_dispatch(0xe5b90u, 0xe5b95u, 0xe04b0u);
        gp[ecx] = gp[esp] + 0x38u;
        this->push(0xe5b99u, gp[ecx]);
        this->push(0xe5b9au, logic::none_handle);
        this->push(0xe5b9cu, logic::none_handle);
        gp[edx] = gp[esp] + 0x2cu;
        this->flags.logic(gp[eax] & 0xffu, 1);
        this->push(0xe5ba4u, gp[edx]);
        gp[eax] = gp[esi];
        this->push(0xe5ba7u, gp[eax]);
        if (this->flags.zf) {
            this->reached(Branch::ray2_flags_84000d);
            this->push(0xe5bb1u, logic::ray_flags_normal);
        } else {
            this->reached(Branch::ray2_flags_800001);
            this->push(0xe5baau, logic::ray_flags_alt);
        }
        call_direct(0xe5bb6u, 0xe5bbbu, 0x16c620u);
        this->flags.logic(gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::ray2_miss);
            return false;
        }
        this->reached(Branch::ray2_hit);
        return true;
    }

    bool compare_ray2_normal(std::uint32_t thresh_bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(fp_math::f(thresh_bits)), false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::ray2_normal_steep);
            return false;
        }
        this->reached(Branch::ray2_normal_flat);
        return true;
    }

    void clear_fall_flag() {
        set_low_byte(this->gp[ebx], this->flags.logic(0u, 1));
    }

    bool has_ai_actor_post(std::uint32_t actor) {
        this->flags.minus(actor, logic::none_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_ai_actor_post);
            return false;
        }
        this->reached(Branch::has_ai_actor_post);
        return true;
    }

    bool is_fall_flag_set() {
        this->flags.logic(this->gp[ebx] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::stim_check_speed);
            return false;
        }
        this->reached(Branch::stim_fall);
        return true;
    }

    void select_stimulus_fall() { this->gp[eax] = logic::stimulus_fall; }
    void select_stimulus_jump() { this->gp[eax] = logic::stimulus_jump; }

    bool veh_speed_exceeds(std::uint32_t thresh_bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(fp_math::f(thresh_bits)), false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::stim_low_speed);
            return false;
        }
        this->reached(Branch::stim_high_speed);
        return true;
    }

    void call_24570(std::uint32_t vec_addr) {
        this->gp[eax] = vec_addr;
        call_dispatch(0xe5c19u, 0xe5c1eu, 0x24570u);
    }

    void compare_x87_and_select_stimulus(std::uint32_t thresh_bits) {
        this->s.fp.push(fp_math::ext(fp_math::f(thresh_bits)));
        this->s.flags = this->flags;
        this->s.compare_and_pop(this->s.fp.st(1));
        this->flags = this->s.flags;
        this->s.fp.pop();
        this->gp[eax] = logic::stimulus_spin;
        if (!this->flags.cf && !this->flags.zf) {
            this->reached(Branch::stim_spin);
        } else {
            this->reached(Branch::stim_jump_angle);
            this->gp[eax] = logic::stimulus_jump;
        }
    }

    void emit_stimulus() {
        auto &gp = this->gp;
        this->push(0xe5c34u, logic::none_handle);
        gp[ecx] = gp[edi];
        gp[edx] = this->flags.logic(0u, 4);
        this->push(0xe5c3au, logic::none_handle);
        call_direct(0xe5c3cu, 0xe5c41u, 0x203aa0u);
    }

    void finish_full() {
        auto &gp = this->gp;
        gp[esi] = this->pop(0xe5c41u);
        gp[ebx] = this->pop(0xe5c42u);
        finish_early();
    }

    void finish_early() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe5c43u);
        gp[ebp] = this->pop(0xe5c44u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0xe5c4bu, 4u);
        this->publish(0xe5c4bu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::run(memory, *this);
    }
};

template<class State, class Reference, class Dispatch, class Direct>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, Direct direct_child) {
    return run_owner(s, 0xe58d0u, 0xe5c4bu, reference_mode(), verify_mode(), coverage(), summary(),
                     reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Dispatch, Direct>{v, cursor, trace, dispatch_child, direct_child};
                     });
}

} // namespace halo2::native_unit_vehicle_airborne_alert_detail
