#pragma once
// Boundary adapter for unit animation & activity update, DF880
// (native_tu15_unit_activity_update_systems.hpp).
// Stack argument [ESP+4] is the unit object handle; returns dirty byte in AL
// (RET 4).
// HALO2_REFERENCE_UNIT_ACTIVITY_UPDATE=1 restores the translated body.
// HALO2_VERIFY_UNIT_ACTIVITY_UPDATE=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_unit_activity_update_systems.hpp"
#include "physics/runtime/native_tu15_frame_wake_tree.hpp"
#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/physics_contact_runtime_internal.hpp"
#include <iterator>

namespace halo2::native_unit_activity_update_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
namespace logic = halo2::native_unit_activity_update;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_UNIT_ACTIVITY_UPDATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_UNIT_ACTIVITY_UPDATE");
    return value;
}

enum Branch : unsigned {
    anim_missing,
    anim_present,
    has_parent,
    no_parent,
    parent_act6,
    parent_not_act6,
    parent_vehicle,
    parent_biped,
    parent_other,
    veh_mode4_a_skip,
    veh_mode4_a_call,
    veh_mode4_b_skip,
    veh_mode4_b_check,
    veh_flip_zero,
    veh_flip_pos,
    veh_seat_none,
    veh_seat_valid,
    veh_eject_le_zero,
    veh_eject_gt_zero,
    veh_flip_below_thresh,
    veh_flip_above_thresh,
    free_bit2_set,
    free_act2_skip,
    free_tag_bit3_skip,
    free_facing_reset,
    facing_degenerate,
    facing_valid,
    aim_below_min,
    aim_valid,
    trigger0_held,
    trigger0_inc,
    trigger0_sat,
    trigger0_released,
    trigger1_held,
    trigger1_inc,
    trigger1_sat,
    trigger1_released,
    mode1_entry,
    mode1_e65a0_nz,
    mode1_crouch_valid,
    mode1_bit1_set,
    mode1_bit1_clear,
    mode3_entry,
    mode_other,
    power_bit2_clear,
    power_c1_clear,
    power_116520_nz,
    power_116520_zero,
    power_child_valid,
    power_child_none,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Unit activity update"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xdf886u, 0xdf88cu, 0xdf88fu, 0xdf899u, 0xdf8adu,
    0xdf8b1u, 0xdf8b5u, 0xdf8c0u, 0xdf8c4u, 0xdf8c7u,
    0xdf8d0u, 0xdf8d7u, 0xdf8eeu, 0xdf8f2u, 0xdf8f7u,
    0xdf8fbu, 0xdf903u, 0xdf913u, 0xdf91du, 0xdf922u,
    0xdf931u, 0xdf936u, 0xdf946u, 0xdf954u, 0xdf957u,
    0xdf961u, 0xdf966u, 0xdf973u, 0xdf979u, 0xdf983u,
    0xdf991u, 0xdf997u, 0xdf99fu, 0xdf9a7u, 0xdf9adu,
    0xdf9b1u, 0xdf9b5u, 0xdf9c0u, 0xdf9c6u, 0xdf9c9u,
    0xdf9cfu, 0xdf9dbu, 0xdf9dfu, 0xdf9e1u, 0xdf9f0u,
    0xdf9f7u, 0xdfa03u, 0xdfa0bu, 0xdfa14u, 0xdfa1du,
    0xdfa33u, 0xdfa45u, 0xdfa48u, 0xdfa4cu, 0xdfa5au,
    0xdfa6du, 0xdfa76u, 0xdfa84u, 0xdfa8du, 0xdfa91u,
    0xdfaaau, 0xdfab7u, 0xdfac4u, 0xdfacau, 0xdfaccu,
    0xdfaceu, 0xdfad1u, 0xdfad4u, 0xdfad7u, 0xdfadau,
    0xdfae2u, 0xdfae8u, 0xdfaf0u, 0xdfaf8u, 0xdfb15u,
    0xdfb2au, 0xdfb2fu, 0xdfb31u, 0xdfb37u, 0xdfb3au,
    0xdfb40u, 0xdfb43u, 0xdfb49u, 0xdfb52u, 0xdfb5eu,
    0xdfb64u, 0xdfb6bu, 0xdfb72u, 0xdfb7fu, 0xdfb8bu,
    0xdfb91u, 0xdfb98u, 0xdfba8u, 0xdfbb0u, 0xdfbbdu,
    0xdfbf8u, 0xdfbfcu, 0xdfc22u, 0xdfc40u, 0xdfc57u,
    0xdfc6au, 0xdfc7bu, 0xdfc89u, 0xdfca4u, 0xdfcabu,
    0xdfcabu, 0xdfcb4u, 0xdfcbau, 0xdfcbdu, 0xdfccau,
    0xdfcd0u, 0xdfcd3u, 0xdfcd7u, 0xdfcdbu, 0xdfce4u,
    0xdfd08u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline void set_high_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff00ffu) | ((value & 0xffu) << 8u);
}
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class Route, class Direct>
struct Adapter : Port<State> {
    Route &route;
    Direct &direct_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace,
            Route &route_in, Direct &direct_in)
        : Port<State>(state, cursor, trace, {}), route(route_in), direct_child(direct_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case object_headers_0:
        case tag_instances_0:
        case unit_anim_handle:
        case object_data_1:
        case game_state_1:
        case unit_parent_reload:
        case seat_parent_ptr:
        case seat_parent_tag:
        case veh_flip_timer_cmp:
        case tag_def_flags_264:
        case default_facing_y:
        case motor_param_7c:
        case default_aim_x:
        case object_headers_final:
            gp[ecx] = value;
            break;
        case parent_biped_flags:
        case control_bits_1:
        case unit_flags_power:
            set_low_byte(gp[ecx], value);
            break;
        case object_data_0:
        case tag_def_load:
        case object_data_veh:
        case game_time_0:
        case seat_block_ptr:
        case seat_eject_time_arg:
        case object_data_biped:
        case default_facing_ptr:
        case default_facing_z:
        case default_aim_y:
        case game_time_1:
        case object_data_final:
            gp[edx] = value;
            break;
        case unit_seat_index:
            set_low_word(gp[edx], value);
            break;
        case unit_flags_free:
            set_low_byte(gp[edx], value);
            break;
        case arg_unit_handle:
            gp[edi] = value;
            break;
        case unit_ptr_load:
            gp[ebp] = value;
            break;
        case unit_tag_datum:
        case unit_parent_load:
        case object_headers_1:
        case object_headers_after_e7e80:
        case game_state_0:
        case seat_thresh_load:
        case parent_biped_ptr:
        case tag_def_reload:
        case default_facing_x:
        case default_aim_ptr:
        case default_aim_z:
        case activity_mode_read:
        case current_tick_load:
        case slot_offset_reload:
        case unit_ptr_reload:
        case child_handle_d4_load:
            gp[eax] = value;
            break;
        case tick_rate_load:
            gp[eax] = sextend16(value);
            break;
        case veh_flip_timer_check:
        case timer_primary_load:
        case timer_secondary_load:
        case control_bits_mode1:
        case dirty_load_final:
            set_low_byte(gp[eax], value);
            break;
        case unit_motor_offset:
            gp[ebx] = sextend16(value);
            break;
        case parent_type_load:
        case object_headers_seat:
        case object_data_seat:
        case tag_instances_seat:
        case seat_tag_def:
            gp[ebx] = value;
            break;
        case dirty_load_e2720:
            set_low_byte(gp[ebx], value);
            break;
        case parent_veh_ptr:
            gp[esi] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t unit() const { return this->gp[ebp]; }
    std::uint32_t eax_reg() const { return this->gp[eax]; }
    std::uint32_t ebx_reg() const { return this->gp[ebx]; }
    std::uint32_t esi_reg() const { return this->gp[esi]; }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], 0x16cu, 4);
    }

    void save_callees() {
        auto &gp = this->gp;
        this->push(0xdf895u, gp[ebx]);
        this->push(0xdf896u, gp[ebp]);
        this->push(0xdf897u, gp[esi]);
        this->push(0xdf898u, gp[edi]);
    }

    std::uint32_t object_slot_offset_eax(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(handle & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax] = this->flags.shift(gp[eax], 2u, 4);
    }

    std::uint32_t tag_slot_offset_eax(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(datum & 0xffffu, 4);
        return gp[eax] = this->flags.shift(gp[eax], 4u, 4);
    }

    std::uint32_t object_slot_offset_esi(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[esi] = this->flags.logic(handle & 0xffffu, 4);
        gp[esi] = gp[esi] + gp[esi] * 2u;
        return gp[esi] = this->flags.shift(gp[esi], 2u, 4);
    }

    std::uint32_t object_slot_index3_ecx(std::uint32_t handle) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(handle & 0xffffu, 4);
        return gp[ecx] = gp[ecx] + gp[ecx] * 2u;
    }

    std::uint32_t tag_slot_offset_ecx(std::uint32_t datum) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(datum & 0xffffu, 4);
        return gp[ecx] = this->flags.shift(gp[ecx], 4u, 4);
    }

    void call_direct(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->call(pc, next, target, [&](State &v) { direct_child(v, target); });
    }

    void call_bcf70() { call_direct(0xdf8cbu, 0xdf8d0u, 0xbcf70u); }

    void setup_post_bcf70(std::uint32_t) {
        auto &gp = this->gp;
        gp[esi] = gp[eax];
        gp[ebx] = this->flags.plus(gp[ebx], gp[ebp], 4);
        set_low_byte(gp[eax], this->flags.logic(0u, 1));
    }

    bool check_anim_missing(std::uint32_t anim_handle) {
        this->flags.minus(anim_handle, 0xffffffffu, 4);
        if (this->flags.zf) {
            this->reached(Branch::anim_missing);
            return true;
        }
        this->reached(Branch::anim_present);
        return false;
    }

    std::uint32_t zero_eax() { return this->gp[eax] = this->flags.logic(0u, 4); }
    void push_edi(std::uint32_t pc) { this->push(pc, this->gp[edi]); }
    void call_e52d0() { call_direct(0xdf90bu, 0xdf910u, 0xe52d0u); }

    bool begin_parent_check(std::uint32_t parent_handle) {
        this->flags.minus(parent_handle, 0xffffffffu, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_parent);
            return false;
        }
        this->reached(Branch::has_parent);
        return true;
    }

    bool check_eq8(std::uint32_t value, std::uint32_t imm, bool is_act6) {
        this->flags.minus(value & 0xffu, imm, 1);
        if (is_act6) {
            if (this->flags.zf) {
                this->reached(Branch::parent_act6);
                return true;
            }
            this->reached(Branch::parent_not_act6);
            return false;
        }
        return this->flags.zf;
    }

    void call_e7e80() {
        this->gp[eax] = this->gp[edi];
        call_direct(0xdf941u, 0xdf946u, 0xe7e80u);
    }

    bool check_parent_is_vehicle(std::uint32_t parent_type) {
        this->flags.minus(parent_type, 1u, 4);
        if (this->flags.zf) {
            this->reached(Branch::parent_vehicle);
            return true;
        }
        return false;
    }

    void call_e58d0() {
        this->push(0xdf95bu, this->gp[edi]);
        call_direct(0xdf95cu, 0xdf961u, 0xe58d0u);
    }

    bool check_ne8_mode4_a(std::uint32_t mode) {
        this->flags.minus(mode & 0xffu, 4u, 1);
        if (this->flags.zf) {
            this->reached(Branch::veh_mode4_a_skip);
            return false;
        }
        this->reached(Branch::veh_mode4_a_call);
        return true;
    }

    void call_e5c50() {
        this->gp[eax] = this->gp[edi];
        call_direct(0xdf96eu, 0xdf973u, 0xe5c50u);
    }

    bool check_ne8_mode4_b(std::uint32_t mode) {
        this->flags.minus(mode & 0xffu, 4u, 1);
        if (this->flags.zf) {
            this->reached(Branch::veh_mode4_b_skip);
            return false;
        }
        this->reached(Branch::veh_mode4_b_check);
        return true;
    }

    bool check_flip_positive(std::uint32_t flip) {
        this->flags.logic(flip & 0xffu, 1);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::veh_flip_zero);
            return false;
        }
        this->reached(Branch::veh_flip_pos);
        return true;
    }

    void convert_tick_rate(std::uint32_t) {
        this->s.xmm[0] = _mm_cvtsi32_ss(this->s.xmm[0], static_cast<std::int32_t>(this->gp[eax]));
    }

    std::uint32_t mul_xmm0_scalar(std::uint32_t scale_bits) {
        this->s.xmm[0] = ordered_mul_ss(this->s.xmm[0], _mm_set_ss(fp_math::f(scale_bits)));
        return fp_math::u(_mm_cvtss_f32(this->s.xmm[0]));
    }

    void x87_push(std::uint32_t bits) {
        this->s.fp.push(fp_math::ext(fp_math::f(bits)));
    }

    void x87_spill_int(Access access, std::uint32_t address) {
        const auto pc = sites[unsigned(access)];
        this->at(pc);
        const auto bits = physics_contact_runtime_detail::integer_spill(this->s.fp.st(0), this->s.fp.status);
        this->store(pc, address, 4, bits);
        this->s.fp.pop();
    }

    bool check_seat_valid(std::uint32_t seat_idx) {
        this->flags.minus(seat_idx & 0xffffu, 0xffffffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::veh_seat_none);
            return false;
        }
        this->reached(Branch::veh_seat_valid);
        return true;
    }

    void sign_extend_seat_to_ecx(std::uint32_t seat_idx) {
        this->gp[ecx] = sextend16(seat_idx);
    }

    std::uint32_t seat_byte_offset_ecx() {
        return this->gp[ecx] = this->flags.product(this->gp[ecx], logic::seat_stride);
    }

    std::uint32_t add_ecx(std::uint32_t a, std::uint32_t b) {
        return this->gp[ecx] = this->flags.plus(a, b, 4);
    }

    bool check_eject_time_positive(std::uint32_t eject_bits, std::uint32_t zero_bits) {
        this->s.xmm[0] = _mm_set_ss(fp_math::f(eject_bits));
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(fp_math::f(zero_bits)), false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::veh_eject_le_zero);
            return false;
        }
        this->reached(Branch::veh_eject_gt_zero);
        return true;
    }

    void call_1494f0(std::uint32_t arg) {
        this->push(0xdfa17u, arg);
        call_direct(0xdfa18u, 0xdfa1du, 0x1494f0u);
    }

    bool check_flip_exceeds_thresh(std::uint32_t flip) {
        this->flags.minus(flip, this->gp[eax], 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::veh_flip_below_thresh);
            return false;
        }
        this->reached(Branch::veh_flip_above_thresh);
        return true;
    }

    void call_e8e10() {
        this->push(0xdfa28u, this->gp[edi]);
        this->gp[ecx] = 0x1eu;
        call_direct(0xdfa2eu, 0xdfa33u, 0xe8e10u);
    }

    bool check_parent_is_biped(std::uint32_t parent_type) {
        this->flags.logic(parent_type, 4);
        if (this->flags.zf) {
            this->reached(Branch::parent_biped);
            return true;
        }
        this->reached(Branch::parent_other);
        return false;
    }

    void prepare_biped_flag(std::uint32_t) {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], this->flags.right(gp[ecx] & 0xffu, 2u, 1, false));
        set_low_byte(gp[ecx], this->flags.logic(gp[ecx] & 1u, 1));
        set_low_byte(gp[ecx], this->flags.minus(0u, gp[ecx] & 0xffu, 1));
    }

    std::uint32_t compute_biped_control() {
        auto &gp = this->gp;
        gp[ecx] = this->flags.borrow(gp[ecx], gp[ecx], 4);
        gp[ecx] = this->flags.logic(gp[ecx] & 0xf7000001u, 4);
        return gp[ecx] = this->flags.plus(gp[ecx], 0x1000003cu, 4);
    }

    bool test_bit2_edx(std::uint32_t) {
        auto &gp = this->gp;
        set_low_byte(gp[edx], this->flags.right(gp[edx] & 0xffu, 2u, 1, false));
        this->flags.logic(gp[edx] & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::free_bit2_set);
            return true;
        }
        return false;
    }

    bool check_activity_is_2(std::uint32_t act) {
        this->flags.minus(act & 0xffu, 2u, 1);
        if (this->flags.zf) {
            this->reached(Branch::free_act2_skip);
            return true;
        }
        return false;
    }

    bool test_bit3_ecx(std::uint32_t) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.right(gp[ecx], 3u, 4, false);
        this->flags.logic(gp[ecx] & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::free_tag_bit3_skip);
            return true;
        }
        this->reached(Branch::free_facing_reset);
        return false;
    }

    std::uint32_t prepare_facing_zero() {
        auto &gp = this->gp;
        this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]);
        gp[esi] = gp[ebp] + logic::unit_offset::facing_vec;
        gp[eax] = gp[esi];
        return gp[esi];
    }

    void call_30bd0() { call_direct(0xdfab2u, 0xdfab7u, 0x30bd0u); }

    bool check_facing_degenerate(std::uint32_t zero_bits) {
        this->flags.scalar_compare(this->s.xmm[0], _mm_set_ss(fp_math::f(zero_bits)), true);
        set_high_byte(this->gp[eax], this->flags.bits() | 2u);
        this->flags.logic(((this->gp[eax] >> 8u) & 0xffu) & 0x44u, 1);
        if (this->flags.pf) {
            this->reached(Branch::facing_valid);
            return false;
        }
        this->reached(Branch::facing_degenerate);
        return true;
    }

    void call_df820() { call_direct(0xdfaddu, 0xdfae2u, 0xdf820u); }

    void compute_aim_squares(std::uint32_t ax, std::uint32_t ay, std::uint32_t az) {
        auto &x = this->s.xmm;
        x[2] = _mm_set_ss(fp_math::f(ax));
        x[1] = _mm_set_ss(fp_math::f(ay));
        x[0] = _mm_set_ss(fp_math::f(az));
        x[3] = ordered_mul_ss(x[2], x[2]);
        x[2] = ordered_mul_ss(x[1], x[1]);
        x[1] = ordered_mul_ss(x[0], x[0]);
    }

    bool check_aim_below_min(std::uint32_t min_bits) {
        auto &x = this->s.xmm;
        x[0] = _mm_set_ss(fp_math::f(min_bits));
        x[3] = ordered_add_ss(x[3], x[2]);
        x[3] = ordered_add_ss(x[3], x[1]);
        this->flags.scalar_compare(x[0], x[3], false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::aim_valid);
            return false;
        }
        this->reached(Branch::aim_below_min);
        return true;
    }

    bool check_trigger0_held(std::uint32_t cb) {
        this->flags.logic(cb & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::trigger0_released);
            return false;
        }
        this->reached(Branch::trigger0_held);
        return true;
    }

    bool check_timer0_below_max(std::uint32_t t) {
        this->flags.minus(t & 0xffu, 0x7fu, 1);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::trigger0_sat);
            return false;
        }
        this->reached(Branch::trigger0_inc);
        return true;
    }

    bool check_trigger1_held(std::uint32_t) {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], this->flags.right(gp[ecx] & 0xffu, 1u, 1, false));
        this->flags.logic(gp[ecx] & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::trigger1_released);
            return false;
        }
        this->reached(Branch::trigger1_held);
        return true;
    }

    bool check_timer1_below_max(std::uint32_t t) {
        this->flags.minus(t & 0xffu, 0x7fu, 1);
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::trigger1_sat);
            return false;
        }
        this->reached(Branch::trigger1_inc);
        return true;
    }

    std::uint32_t inc_al(std::uint32_t v) {
        const auto next = this->flags.increment(v & 0xffu, 1, false);
        set_low_byte(this->gp[eax], next);
        return next;
    }

    void stage_e2720_args() {
        auto &gp = this->gp;
        gp[edx] = gp[esp] + 0x18u;
        gp[eax] = this->flags.logic(gp[eax] | 0xffffffffu, 4);
        this->push(0xdfba6u, gp[edx]);
        this->push(0xdfba7u, gp[edi]);
    }

    void call_e2720() { call_direct(0xdfbb8u, 0xdfbbdu, 0xe2720u); }

    void or_bl_with_al(std::uint32_t) {
        or_bl_with_al_live();
    }

    void or_bl_with_al_live() {
        auto &gp = this->gp;
        set_low_byte(gp[ebx], this->flags.logic((gp[ebx] & 0xffu) | (gp[eax] & 0xffu), 1));
    }

    void call_deae0() {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x2cu;
        this->push(0xdfbc7u, gp[eax]);
        this->push(0xdfbc8u, gp[edi]);
        call_direct(0xdfbc9u, 0xdfbceu, 0xdeae0u);
    }

    void call_1edda0() {
        auto &gp = this->gp;
        gp[edx] = gp[ebp] + 0x70u;
        gp[esi] = gp[ebp] + 0x3dcu;
        this->push(0xdfbd7u, gp[edx]);
        gp[ecx] = gp[ebp] + 0x7cu;
        gp[eax] = gp[esp] + 0x30u;
        gp[edx] = gp[esi];
        call_direct(0xdfbe1u, 0xdfbe6u, 0x1edda0u);
    }

    void call_e4a40() {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x2cu;
        this->push(0xdfbeau, gp[eax]);
        gp[ecx] = gp[esp] + 0x1cu;
        this->push(0xdfbefu, gp[ecx]);
        this->push(0xdfbf0u, gp[edi]);
        call_direct(0xdfbf1u, 0xdfbf6u, 0xe4a40u);
    }

    std::uint32_t dec_mode(std::uint32_t mode) {
        this->gp[eax] = this->flags.increment(mode, 4, true);
        if (this->flags.zf) {
            this->reached(Branch::mode1_entry);
            return 1u;
        }
        return 0u;
    }

    bool check_mode3() {
        this->gp[eax] = this->flags.minus(this->gp[eax], 2u, 4);
        if (this->flags.zf) {
            this->reached(Branch::mode3_entry);
            return true;
        }
        this->reached(Branch::mode_other);
        return false;
    }

    void call_e3440() {
        this->push(0xdfc07u, this->gp[edi]);
        call_direct(0xdfc08u, 0xdfc0du, 0xe3440u);
    }

    void call_e61e0() {
        auto &gp = this->gp;
        gp[edx] = gp[esp] + 0x2cu;
        this->push(0xdfc13u, gp[edx]);
        gp[eax] = gp[esp] + 0x1cu;
        this->push(0xdfc18u, gp[eax]);
        gp[eax] = gp[edi];
        call_direct(0xdfc1bu, 0xdfc20u, 0xe61e0u);
    }

    void call_e65a0() {
        this->gp[eax] = this->gp[edi];
        call_direct(0xdfc2au, 0xdfc2fu, 0xe65a0u);
    }

    bool check_al_nonzero_mode1() {
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::mode1_e65a0_nz);
            return true;
        }
        return false;
    }

    void call_e6620() {
        auto &gp = this->gp;
        gp[ecx] = gp[esp] + 0x18u;
        this->push(0xdfc37u, gp[ecx]);
        this->push(0xdfc38u, gp[edi]);
        call_direct(0xdfc39u, 0xdfc3eu, 0xe6620u);
    }

    bool check_crouch_valid(std::uint32_t crouch) {
        this->flags.minus(crouch & 0xffffu, 0xffffffffu, 2);
        if (!this->flags.zf) {
            this->reached(Branch::mode1_crouch_valid);
            return true;
        }
        return false;
    }

    void call_e69a0() {
        auto &gp = this->gp;
        gp[edx] = gp[esp] + 0x18u;
        this->push(0xdfc4eu, gp[edx]);
        this->push(0xdfc4fu, gp[edi]);
        call_direct(0xdfc50u, 0xdfc55u, 0xe69a0u);
    }

    bool check_mode1_bit1(std::uint32_t) {
        auto &gp = this->gp;
        set_low_byte(gp[eax], this->flags.right(gp[eax] & 0xffu, 1u, 1, false));
        this->flags.logic(gp[eax] & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::mode1_bit1_set);
            return true;
        }
        this->reached(Branch::mode1_bit1_clear);
        return false;
    }

    void call_e6b30() {
        this->gp[esi] = this->gp[edi];
        call_direct(0xdfc65u, 0xdfc6au, 0xe6b30u);
    }

    void call_e71a0() { call_direct(0xdfc6fu, 0xdfc74u, 0xe71a0u); }

    void call_e06e0() {
        this->gp[eax] = this->gp[edi];
        call_direct(0xdfc76u, 0xdfc7bu, 0xe06e0u);
    }

    bool test_bit2_ecx_power(std::uint32_t) {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], this->flags.right(gp[ecx] & 0xffu, 2u, 1, false));
        this->flags.logic(gp[ecx] & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::power_bit2_clear);
            return false;
        }
        return true;
    }

    bool test_bit0_c1(std::uint32_t c1) {
        this->flags.logic(c1 & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::power_c1_clear);
            return false;
        }
        return true;
    }

    void call_116520() {
        this->gp[eax] = this->gp[edi];
        this->call_routed(route, 0xdfc94u, 0xdfc99u, 0x116520u);
    }

    bool check_116520_nonzero() {
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::power_116520_nz);
            return true;
        }
        this->reached(Branch::power_116520_zero);
        return false;
    }

    void call_bda50_active() {
        this->gp[eax] = this->gp[edi];
        if (!native_frame_wake_tree::transfer_port(*this, 0xdfc9fu, 0xdfca4u, this->gp[eax]))
            this->call_routed(route, 0xdfc9fu, 0xdfca4u, 0xbda50u);
    }

    std::uint32_t mask_cb_fc(std::uint32_t cb) {
        return this->flags.logic(cb & 0xfcu, 1);
    }

    void call_bda50_inactive() {
        this->gp[eax] = this->gp[edi];
        if (!native_frame_wake_tree::transfer_port(*this, 0xdfcc5u, 0xdfccau, this->gp[eax]))
            this->call_routed(route, 0xdfcc5u, 0xdfccau, 0xbda50u);
    }

    bool check_child_d4_valid(std::uint32_t child_d4) {
        this->flags.minus(child_d4, 0xffffffffu, 4);
        if (this->flags.zf) {
            this->reached(Branch::power_child_none);
            return false;
        }
        this->reached(Branch::power_child_valid);
        return true;
    }

    void call_b7e50(std::uint32_t child_d4) {
        this->push(0xdfcebu, 4u);
        this->push(0xdfcedu, child_d4);
        call_direct(0xdfceeu, 0xdfcf3u, 0xb7e50u);
    }

    void call_e8d80() {
        this->push(0xdfcf3u, this->gp[edi]);
        this->call_routed(route, 0xdfcf4u, 0xdfcf9u, 0xe8d80u);
    }

    void call_113d30() {
        auto &gp = this->gp;
        gp[ecx] = gp[esp] + 0x18u;
        this->push(0xdfcfdu, gp[ecx]);
        this->push(0xdfcfeu, gp[edi]);
        set_low_byte(gp[ebx], gp[eax]);
        call_direct(0xdfd01u, 0xdfd06u, 0x113d30u);
        set_low_byte(gp[edx], gp[eax]);
    }

    void combine_result(std::uint32_t) {
        auto &gp = this->gp;
        set_low_byte(gp[edx], this->flags.logic((gp[edx] & 0xffu) | (gp[ebx] & 0xffu), 1));
        set_low_byte(gp[eax], this->flags.logic((gp[eax] & 0xffu) | (gp[edx] & 0xffu), 1));
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xdfd10u);
        gp[esi] = this->pop(0xdfd11u);
        gp[ebp] = this->pop(0xdfd12u);
        gp[ebx] = this->pop(0xdfd13u);
        gp[esp] = this->flags.plus(gp[esp], 0x16cu, 4);
        this->ret(0xdfd1au, 4u);
        this->publish(0xdfd1au);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::run(memory, *this);
    }
};

template<class State, class Reference, class Route, class Direct>
bool bridge(State &s, Reference reference, Route route, Direct direct_child) {
    return run_owner(s, 0xdf880u, 0xdfd1au, reference_mode(), verify_mode(), coverage(), summary(),
                     reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Route, Direct>{v, cursor, trace, route, direct_child};
                     });
}

} // namespace halo2::native_unit_activity_update_detail
