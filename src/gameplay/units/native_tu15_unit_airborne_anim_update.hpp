#pragma once
// Boundary adapter for unit airborne animation update, E61E0
// (native_tu15_unit_airborne_anim_update_systems.hpp).
// EAX = unit handle; stack args: [esp+4] out_anim_state_ptr, [esp+8] control_ptr (RET 8).
// Calls direct children E65A0 (RET 0), C1A70 (RET 4), BC380 (RET 4), 111B10 (RET 28),
// E5E60 (RET 0), 1EDDA0 (RET 4) and dispatched child 111A20 (RET 8).
// HALO2_REFERENCE_UNIT_AIRBORNE_ANIM_UPDATE=1 restores the translated body.
// HALO2_VERIFY_UNIT_AIRBORNE_ANIM_UPDATE=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_unit_airborne_anim_update_systems.hpp"
#include <iterator>

namespace halo2::native_unit_airborne_anim_update_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_unit_airborne_anim_update;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_UNIT_AIRBORNE_ANIM_UPDATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_UNIT_AIRBORNE_ANIM_UPDATE");
    return value;
}

enum Branch : unsigned {
    e65a0_init_false,
    e65a0_init_true,
    unit_c1_set,
    unit_c1_clear,
    obj_bit29_clear,
    obj_bit29_set,
    clear_handle_none,
    clear_handle_valid,
    clear_112_none,
    clear_112_valid,
    recheck_bit29_clear,
    recheck_bit29_set,
    anim_0_none,
    anim_0_valid,
    anim_6_none,
    anim_6_valid,
    anim_11_clear,
    anim_11_set,
    set29_already_set,
    set29_clear,
    set29_is_42,
    set29_not_42,
    set29_handle_none,
    set29_handle_valid,
    set29_112_none,
    set29_112_valid,
    byte_34b_zero,
    byte_34b_nonzero,
    byte_34b_not_one,
    byte_34b_is_one,
    e65a0_second_false,
    e65a0_second_true,
    anim_42_missing,
    anim_42_present,
    cur_not_42,
    cur_is_42,
    anim_6c_clear,
    anim_6c_set,
    fallback_not_42,
    fallback_is_42,
    tail_bit2_set,
    tail_bit2_clear,
    tail_def10_clear,
    tail_def10_set,
    tail_39d_zero,
    tail_39d_nonzero,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Unit airborne anim update"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xe61f0u, 0xe61f5u, 0xe61f8u, 0xe6201u, 0xe6205u,
    0xe6207u, 0xe6217u, 0xe621du, 0xe6223u, 0xe6235u,
    0xe6242u, 0xe6248u, 0xe624bu, 0xe624fu, 0xe6258u,
    0xe6265u, 0xe626eu, 0xe6282u, 0xe6286u, 0xe6286u,
    0xe62c8u, 0xe62d2u, 0xe62d8u, 0xe62deu, 0xe62e3u,
    0xe62e6u, 0xe62eau, 0xe62f5u, 0xe6302u, 0xe630bu,
    0xe630bu, 0xe6312u, 0xe6320u, 0xe632au, 0xe632eu,
    0xe6334u, 0xe633bu, 0xe633fu, 0xe6343u, 0xe6378u,
    0xe6388u, 0xe638eu, 0xe638eu, 0xe6392u, 0xe6396u,
    0xe63a1u, 0xe63adu, 0xe63b5u, 0xe63c6u, 0xe63d0u,
    0xe63d4u, 0xe63d8u, 0xe63dfu, 0xe63e3u, 0xe63f1u,
    0xe63f5u, 0xe6403u, 0xe6409u, 0xe640cu, 0xe6410u,
    0xe641du, 0xe6423u, 0xe642au, 0xe642eu, 0xe643eu,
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
        case object_headers_init:
        case tag_instances_init:
        case object_data_clear29:
        case unit_ptr_clear29:
        case unit_reload_after_c1a70:
        case anim_field_0:
        case object_headers_set29:
        case unit_ptr_set29:
        case out_state_34b_ptr:
        case control_ptr_load:
        case out_state_fb_ptr_eax:
            gp[eax] = value;
            break;
        case flag_out_early_load:
        case unit_34b_load:
        case flag_out_fb_load:
            set_low_byte(gp[eax], value);
            break;
        case object_data_init:
        case unit_def_ptr:
        case obj_flags_clear29_check:
        case out_state_42_ptr:
        case out_state_fb_ptr_ecx:
            gp[ecx] = value;
            break;
        case unit_ptr_init:
            gp[edi] = value;
            break;
        case unit_def_datum:
        case object_headers_clear29:
        case obj_flags_clear29_recheck:
        case object_data_set29:
        case obj_flags_set29_check:
        case unit_def_tail_load:
        case unit_def_1f0_tail:
        case object_headers_tail:
        case object_data_tail:
        case unit_ptr_tail:
            gp[edx] = value;
            break;
        case unit_10a_tail:
            set_low_byte(gp[edx], value);
            break;
        case anim_mgr_offset:
            gp[ebp] = sextend16(value);
            break;
        case unit_39d_tail:
            set_low_byte(gp[ebx], value);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::frame_size, 4);
        this->push(0xe61e3u, gp[ebx]);
        this->push(0xe61e4u, gp[ebp]);
        gp[ebx] = gp[eax];
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        this->push(0xe61ecu, gp[esi]);
        gp[esi] = gp[eax] + gp[eax] * 2u;
    }

    std::uint32_t save_edi_and_slot_offset() {
        auto &gp = this->gp;
        this->push(0xe61fdu, gp[edi]);
        return gp[esi] = this->flags.shift(gp[esi], 2u, 4);
    }

    std::uint32_t tag_offset(std::uint32_t) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(gp[edx] & 0xffffu, 4);
        return gp[edx] = this->flags.shift(gp[edx], 4u, 4);
    }

    void prepare_first_e65a0() { this->gp[eax] = this->gp[ebx]; }

    std::uint32_t compute_anim_mgr(std::uint32_t) {
        return this->gp[ebp] = this->flags.plus(this->gp[ebp], this->gp[edi], 4);
    }

    void call_direct(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->call(pc, next, target, [&](State &v) { direct_child(v, target); });
    }

    void call_dispatch(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->call(pc, next, target, [&](State &v) { dispatch_child(v, target, pc); });
    }

    bool call_e65a0_initial() {
        call_direct(0xe6228u, 0xe622du, 0xe65a0u);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::e65a0_init_false);
            return false;
        }
        this->reached(Branch::e65a0_init_true);
        return true;
    }

    bool is_unit_c1_clear(std::uint32_t val) {
        this->flags.logic(val & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::unit_c1_set);
            return false;
        }
        this->reached(Branch::unit_c1_clear);
        return true;
    }

    bool test_obj_bit29_clear_path(std::uint32_t) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.right(gp[ecx], 0x1du, 4, false);
        this->flags.logic(gp[ecx] & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::obj_bit29_clear);
            return false;
        }
        this->reached(Branch::obj_bit29_set);
        return true;
    }

    bool handle_not_none_clear29() {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(gp[ecx] | logic::none_handle, 4);
        this->flags.minus(gp[ebx], gp[ecx], 4);
        if (this->flags.zf) {
            this->reached(Branch::clear_handle_none);
            return false;
        }
        this->reached(Branch::clear_handle_valid);
        return true;
    }

    bool field_112_not_none_clear29(std::uint32_t raw) {
        this->flags.minus(raw & 0xffffu, this->gp[ecx] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::clear_112_none);
            return false;
        }
        this->reached(Branch::clear_112_valid);
        return true;
    }

    bool recheck_obj_bit29(std::uint32_t) {
        auto &gp = this->gp;
        gp[edx] = this->flags.right(gp[edx], 0x1du, 4, false);
        this->flags.logic(gp[edx] & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::recheck_bit29_clear);
            return false;
        }
        this->reached(Branch::recheck_bit29_set);
        return true;
    }

    void call_c1a70() {
        this->push(0xe6279u, 0u);
        this->gp[eax] = this->gp[ebx];
        call_direct(0xe627du, 0xe6282u, 0xc1a70u);
    }

    std::uint32_t clear_bit29(std::uint32_t cur) {
        return this->flags.logic(cur & logic::bit29_clear_mask, 4);
    }

    void trigger_airborne_transition_and_return() {
        auto &gp = this->gp;
        this->push(0xe628du, logic::bc380_scale);
        gp[esi] = gp[ebx];
        call_direct(0xe6294u, 0xe6299u, 0xbc380u);
        this->push(0xe6299u, 0u);
        this->push(0xe629bu, 0u);
        this->push(0xe629du, logic::actions::anim_airborne);
        this->push(0xe62a2u, logic::actions::anim_mode_any);
        this->push(0xe62a7u, logic::actions::anim_mode_any);
        this->push(0xe62acu, logic::actions::anim_mode_any);
        this->push(0xe62b1u, gp[ebx]);
        gp[eax] = logic::anim_overlay_flags;
        call_direct(0xe62b7u, 0xe62bcu, 0x111b10u);
        gp[edi] = this->pop(0xe62bcu);
        gp[esi] = this->pop(0xe62bdu);
        gp[ebp] = this->pop(0xe62beu);
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0xe62c1u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0xe62c5u, 8u);
        this->publish(0xe62c5u);
    }

    bool anim_field0_is_none(std::uint32_t f0) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(gp[ecx] | logic::none_handle, 4);
        this->flags.minus(f0, gp[ecx], 4);
        if (this->flags.zf) {
            this->reached(Branch::anim_0_none);
            return true;
        }
        this->reached(Branch::anim_0_valid);
        return false;
    }

    bool anim_field6_is_none(std::uint32_t f6) {
        this->flags.minus(f6 & 0xffffu, this->gp[ecx] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::anim_6_none);
            return true;
        }
        this->reached(Branch::anim_6_valid);
        return false;
    }

    bool anim_field11_nonzero(std::uint32_t f11) {
        this->flags.logic(f11 & 0x0au, 1);
        if (this->flags.zf) {
            this->reached(Branch::anim_11_clear);
            return false;
        }
        this->reached(Branch::anim_11_set);
        return true;
    }

    bool obj_bit29_clear_for_set(std::uint32_t) {
        auto &gp = this->gp;
        gp[edx] = this->flags.right(gp[edx], 0x1du, 4, false);
        this->flags.logic(gp[edx] & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::set29_already_set);
            return false;
        }
        this->reached(Branch::set29_clear);
        return true;
    }

    bool anim_action_not_42_for_set(std::uint32_t cur_act) {
        this->flags.minus(cur_act, logic::actions::anim_airborne, 4);
        if (this->flags.zf) {
            this->reached(Branch::set29_is_42);
            return false;
        }
        this->reached(Branch::set29_not_42);
        return true;
    }

    bool handle_not_none_set29() {
        this->flags.minus(this->gp[ebx], this->gp[ecx], 4);
        if (this->flags.zf) {
            this->reached(Branch::set29_handle_none);
            return false;
        }
        this->reached(Branch::set29_handle_valid);
        return true;
    }

    bool field_112_not_none_set29(std::uint32_t f112) {
        this->flags.minus(f112 & 0xffffu, this->gp[ecx] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::set29_112_none);
            return false;
        }
        this->reached(Branch::set29_112_valid);
        return true;
    }

    std::uint32_t set_bit29(std::uint32_t cur) {
        return this->flags.logic(cur | logic::bit29_mask, 4);
    }

    void finish_early_flag() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe6316u);
        gp[esi] = this->pop(0xe6317u);
        gp[ebp] = this->pop(0xe6318u);
        gp[ebx] = this->pop(0xe6319u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0xe631du, 8u);
        this->publish(0xe631du);
    }

    bool is_34b_nonzero(std::uint32_t) {
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::byte_34b_zero);
            return false;
        }
        this->reached(Branch::byte_34b_nonzero);
        return true;
    }

    bool is_34b_one(std::uint32_t val) {
        this->flags.minus(val & 0xffu, 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::byte_34b_not_one);
            return false;
        }
        this->reached(Branch::byte_34b_is_one);
        return true;
    }

    void finish_34b_one() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe634cu);
        gp[esi] = this->pop(0xe634du);
        gp[ebp] = this->pop(0xe634eu);
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0xe6351u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0xe6355u, 8u);
        this->publish(0xe6355u);
    }

    bool call_e65a0_second() {
        this->gp[eax] = this->gp[ebx];
        call_direct(0xe635au, 0xe635fu, 0xe65a0u);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::e65a0_second_false);
            return false;
        }
        this->reached(Branch::e65a0_second_true);
        return true;
    }

    bool query_has_anim_42() {
        this->push(0xe6363u, logic::actions::anim_airborne);
        this->push(0xe6368u, logic::actions::anim_mode_any);
        this->gp[eax] = this->gp[ebx];
        call_dispatch(0xe636fu, 0xe6374u, 0x111a20u);
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::anim_42_missing);
            return false;
        }
        this->reached(Branch::anim_42_present);
        return true;
    }

    bool cur_action_is_42(std::uint32_t cur_act) {
        this->flags.minus(cur_act, logic::actions::anim_airborne, 4);
        if (!this->flags.zf) {
            this->reached(Branch::cur_not_42);
            return false;
        }
        this->reached(Branch::cur_is_42);
        return true;
    }

    void call_e5e60() {
        this->gp[eax] = this->gp[ebx];
        call_direct(0xe6383u, 0xe6388u, 0xe5e60u);
    }

    bool is_anim_6c_set(std::uint32_t val) {
        this->flags.logic(val & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::anim_6c_clear);
            return false;
        }
        this->reached(Branch::anim_6c_set);
        return true;
    }

    std::uint32_t clear_anim_6c_bit0(std::uint32_t cur) {
        return this->flags.logic((cur & 0xffu) & 0xfeu, 1);
    }

    void set_al_one_for_tail() { set_low_byte(this->gp[eax], 1u); }

    bool fallback_cur_action_is_42(std::uint32_t cur_act) {
        this->flags.minus(cur_act, logic::actions::anim_airborne, 4);
        if (!this->flags.zf) {
            this->reached(Branch::fallback_not_42);
            return false;
        }
        this->reached(Branch::fallback_is_42);
        return true;
    }

    void zero_xmm0() { this->s.xmm[0] = _mm_xor_ps(this->s.xmm[0], this->s.xmm[0]); }

    void push_unit_70() {
        this->gp[edx] = this->gp[edi] + 0x70u;
        this->push(0xe63b4u, this->gp[edx]);
    }

    void stage_1edda0_regs() {
        this->gp[ecx] = this->gp[edi] + 0x7cu;
        this->gp[edx] = this->gp[edi] + 0x3dcu;
    }

    void call_1edda0() { call_direct(0xe63cbu, 0xe63d0u, 0x1edda0u); }

    bool tail_obj_bit2_clear(std::uint32_t) {
        auto &gp = this->gp;
        set_low_byte(gp[edx], this->flags.right(gp[edx] & 0xffu, 2u, 1, false));
        this->flags.logic(gp[edx] & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::tail_bit2_set);
            return false;
        }
        this->reached(Branch::tail_bit2_clear);
        return true;
    }

    bool tail_def_bit10_set(std::uint32_t) {
        auto &gp = this->gp;
        gp[edx] = this->flags.right(gp[edx], 0x0au, 4, false);
        this->flags.logic(gp[edx] & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::tail_def10_clear);
            return false;
        }
        this->reached(Branch::tail_def10_set);
        return true;
    }

    bool tail_39d_nonzero(std::uint32_t) {
        this->flags.logic(this->gp[ebx] & 0xffu, 1);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::tail_39d_zero);
            return false;
        }
        this->reached(Branch::tail_39d_nonzero);
        return true;
    }

    void pop_inner_for_tail_override() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe641au);
        gp[esi] = this->pop(0xe641bu);
        gp[ebp] = this->pop(0xe641cu);
    }

    void finish_tail_override() {
        auto &gp = this->gp;
        set_low_byte(gp[eax], 1u);
        gp[ebx] = this->pop(0xe6434u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0xe6438u, 8u);
        this->publish(0xe6438u);
    }

    void pop_inner_for_tail_clear() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe643bu);
        gp[esi] = this->pop(0xe643cu);
        gp[ebp] = this->pop(0xe643du);
    }

    void finish_tail_clear() {
        auto &gp = this->gp;
        gp[ebx] = this->pop(0xe6442u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0xe6446u, 8u);
        this->publish(0xe6446u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::run(memory, *this);
    }
};

template<class State, class Reference, class Dispatch, class Direct>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, Direct direct_child) {
    return run_owner(s, 0xe61e0u, 0xe6446u, reference_mode(), verify_mode(), coverage(), summary(),
                     reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Dispatch, Direct>{v, cursor, trace, dispatch_child, direct_child};
                     });
}

} // namespace halo2::native_unit_airborne_anim_update_detail
