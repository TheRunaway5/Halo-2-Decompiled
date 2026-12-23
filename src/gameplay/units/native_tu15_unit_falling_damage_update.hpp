#pragma once
// Boundary adapter for unit falling-damage update, E5C50
// (native_tu15_unit_falling_damage_update_systems.hpp).
// EAX names the unit object handle (RET 0). Calls direct children BC200 (RET 4),
// DFE30 (RET 4), 10EEB0 (RET 12), D8BB0 (RET 4), DA0D0 (RET 24), B1870 (RET 0),
// BA570 (RET 4) and dispatched children 158690 (RET 0), D8C20 (RET 8).
// HALO2_REFERENCE_UNIT_FALLING_DAMAGE_UPDATE=1 restores the translated body.
// HALO2_VERIFY_UNIT_FALLING_DAMAGE_UPDATE=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "physics/runtime/native_tu15_frame_object_velocity.hpp"
#include "gameplay/units/native_tu15_unit_falling_damage_update_systems.hpp"
#include <iterator>

namespace halo2::native_unit_falling_damage_update_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_unit_falling_damage_update;
namespace fp_math = halo2::physics_step_detail;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_UNIT_FALLING_DAMAGE_UPDATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_UNIT_FALLING_DAMAGE_UPDATE");
    return value;
}

enum Branch : unsigned {
    unit_flag_immune,
    unit_flag_vulnerable,
    def_flag_immune,
    def_flag_vulnerable,
    obj_flag_immune,
    obj_flag_vulnerable,
    early_mode_skip,
    early_mode_active,
    no_surface_vel,
    has_surface_vel,
    surface_vel_false,
    surface_vel_true,
    platform_vel_false,
    platform_vel_true,
    skip_parent_immune,
    check_parent_vehicle,
    no_parent,
    has_parent,
    parent_not_vehicle,
    parent_is_vehicle,
    vehicle_protects_exit,
    vehicle_vulnerable,
    not_airborne_exit,
    airborne_check_vel,
    vel_safe_exit,
    vel_lethal,
    lethal_but_immune,
    lethal_check_obj_flag,
    lethal_obj_bit2_set,
    lethal_apply_damage,
    no_player_reset,
    has_player_reset,
    post_mode_skip,
    post_mode_active,
    post_flag18_clear,
    post_flag18_set,
    post_has_player,
    post_no_player,
    post_keep_object,
    post_delete_object,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Unit falling damage update"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xe5c56u, 0xe5c5eu, 0xe5c64u, 0xe5c73u, 0xe5c77u,
    0xe5c7du, 0xe5c89u, 0xe5c8fu, 0xe5c91u, 0xe5c9fu,
    0xe5ca3u, 0xe5cb1u, 0xe5cc4u, 0xe5ccau, 0xe5ce1u,
    0xe5ce9u, 0xe5d06u, 0xe5d1du, 0xe5d27u, 0xe5d37u,
    0xe5d3au, 0xe5d3eu, 0xe5d50u, 0xe5d52u, 0xe5d60u,
    0xe5d64u, 0xe5d82u, 0xe5d88u, 0xe5d95u, 0xe5d9cu,
    0xe5daeu, 0xe5dbcu, 0xe5dbcu, 0xe5dc3u, 0xe5dd3u,
    0xe5ddbu, 0xe5deau, 0xe5df7u, 0xe5dffu, 0xe5e1bu,
    0xe5e21u, 0xe5e27u, 0xe5e31u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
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
        case game_globals_ptr:
        case unit_def_datum:
        case unit_def_flags:
        case parent_def_ptr:
        case falling_damage_tag:
        case game_options_post:
            gp[edx] = value;
            break;
        case object_headers_ptr:
        case falling_globals_reload:
            gp[ebp] = value;
            break;
        case object_data_init:
        case unit_flags_134:
        case unit_def_ptr:
        case game_options_early:
        case tag_instances_parent:
            gp[ecx] = value;
            break;
        case unit_ptr_init:
            gp[esi] = value;
            break;
        case falling_globals_ptr:
        case tag_instances_unit:
        case parent_handle:
        case object_data_parent:
        case parent_ptr:
        case parent_def_datum:
        case parent_def_flags:
        case object_flags_4:
            gp[eax] = value;
            break;
        case obj_flags_10a_immune:
            set_low_byte(gp[eax], value);
            break;
        case unit_flags_348:
            set_low_word(gp[edx], value);
            break;
        case parent_type_byte:
        case obj_flags_10a_lethal:
            set_low_byte(gp[ecx], value);
            break;
        case damage_flags_read:
            gp[ebx] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
    }

    void save_ebx_ebp() {
        this->push(0xe5c5cu, this->gp[ebx]);
        this->push(0xe5c5du, this->gp[ebp]);
    }

    std::uint32_t save_esi_edi_and_slot() {
        auto &gp = this->gp;
        this->push(0xe5c67u, gp[esi]);
        this->push(0xe5c68u, gp[edi]);
        gp[edi] = gp[eax];
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = gp[eax] + gp[eax] * 2u;
        return gp[eax];
    }

    bool test_unit_immune_flag(std::uint32_t) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.right(gp[ecx], 9u, 4, false);
        this->flags.logic(gp[ecx] & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::unit_flag_immune);
            return true;
        }
        this->reached(Branch::unit_flag_vulnerable);
        return false;
    }

    std::uint32_t tag_offset_edx(std::uint32_t) {
        auto &gp = this->gp;
        gp[edx] = this->flags.logic(gp[edx] & 0xffffu, 4);
        return gp[edx] = this->flags.shift(gp[edx], 4u, 4);
    }

    bool test_def_immune_flag(std::uint32_t) {
        auto &gp = this->gp;
        gp[edx] = this->flags.right(gp[edx], 2u, 4, false);
        this->flags.logic(gp[edx] & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::def_flag_immune);
            return true;
        }
        this->reached(Branch::def_flag_vulnerable);
        return false;
    }

    bool test_obj_immune_flag(std::uint32_t) {
        auto &gp = this->gp;
        set_low_byte(gp[eax], this->flags.right(gp[eax] & 0xffu, 7u, 1, false));
        this->flags.logic(gp[eax] & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::obj_flag_immune);
            return true;
        }
        this->reached(Branch::obj_flag_vulnerable);
        return false;
    }

    void set_immune_flag(bool immune) {
        if (immune) {
            set_low_byte(this->gp[ebx], 1u);
        } else {
            set_low_byte(this->gp[ebx], this->flags.logic(0u, 1));
        }
    }

    bool early_mode_skips(std::uint32_t mode) {
        this->flags.minus(mode, logic::game_mode_skip, 4);
        if (this->flags.zf) {
            this->reached(Branch::early_mode_skip);
            return true;
        }
        this->reached(Branch::early_mode_active);
        return false;
    }

    void call_direct(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->call(pc, next, target, [&](State &v) { direct_child(v, target); });
    }

    void call_dispatch(std::uint32_t pc, std::uint32_t next, std::uint32_t target) {
        this->call(pc, next, target, [&](State &v) { dispatch_child(v, target, pc); });
    }

    void query_velocity_init() {
        auto &gp = this->gp;
        this->push(0xe5cd4u, 0u);
        gp[ecx] = gp[esp] + 0x18u;
        gp[eax] = gp[edi];
        if (!native_frame_object_velocity::transfer_port(*this, 0xe5cdcu, 0xe5ce1u))
            call_direct(0xe5cdcu, 0xe5ce1u, 0xbc200u);
    }

    void load_vz(std::uint32_t bits) {
        this->s.xmm[5] = _mm_set_ss(fp_math::f(bits));
    }

    void clear_edx() {
        this->gp[edx] = this->flags.logic(0u, 4);
    }

    bool has_surface_velocity_flag(std::uint32_t) {
        auto &gp = this->gp;
        gp[edx] = this->flags.right(gp[edx], 0xbu, 4, false);
        this->flags.logic(gp[edx] & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::no_surface_vel);
            return false;
        }
        this->reached(Branch::has_surface_vel);
        return true;
    }

    bool query_surface_velocity() {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x20u;
        this->push(0xe5cfcu, gp[eax]);
        call_direct(0xe5cfdu, 0xe5d02u, 0xdfe30u);
        this->flags.logic(gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::surface_vel_false);
            return false;
        }
        this->reached(Branch::surface_vel_true);
        return true;
    }

    void sub_vz(std::uint32_t bits) {
        this->s.xmm[5] = _mm_sub_ss(this->s.xmm[5], _mm_set_ss(fp_math::f(bits)));
    }

    bool query_platform_velocity() {
        auto &gp = this->gp;
        this->push(0xe5d0cu, 0u);
        gp[ecx] = gp[esp] + 0x18u;
        this->push(0xe5d12u, gp[ecx]);
        this->push(0xe5d13u, gp[edi]);
        call_direct(0xe5d14u, 0xe5d19u, 0x10eeb0u);
        this->flags.logic(gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::platform_vel_false);
            return false;
        }
        this->reached(Branch::platform_vel_true);
        return true;
    }

    bool skip_parent_because_immune() {
        this->flags.logic(this->gp[ebx] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::skip_parent_immune);
            return true;
        }
        this->reached(Branch::check_parent_vehicle);
        return false;
    }

    bool has_parent_handle(std::uint32_t handle) {
        this->flags.minus(handle, logic::none_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_parent);
            return false;
        }
        this->reached(Branch::has_parent);
        return true;
    }

    std::uint32_t parent_slot_index(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        return gp[edx] = gp[eax] + gp[eax] * 2u;
    }

    bool parent_is_vehicle(std::uint32_t) {
        auto &gp = this->gp;
        gp[edx] = 1u;
        gp[edx] = this->flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
        this->flags.logic(gp[edx] & 2u, 1);
        if (this->flags.zf) {
            this->reached(Branch::parent_not_vehicle);
            return false;
        }
        this->reached(Branch::parent_is_vehicle);
        return true;
    }

    std::uint32_t tag_offset_eax(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        return gp[eax] = this->flags.shift(gp[eax], 4u, 4);
    }

    bool vehicle_protects_occupants(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(gp[eax], 6u, 4, false);
        this->flags.logic(gp[eax] & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::vehicle_protects_exit);
            return true;
        }
        this->reached(Branch::vehicle_vulnerable);
        return false;
    }

    void query_velocity_vehicle() {
        auto &gp = this->gp;
        this->push(0xe5d75u, 0u);
        gp[ecx] = gp[esp] + 0x18u;
        gp[eax] = gp[edi];
        if (!native_frame_object_velocity::transfer_port(*this, 0xe5d7du, 0xe5d82u))
            call_direct(0xe5d7du, 0xe5d82u, 0xbc200u);
    }

    bool is_airborne(std::uint32_t airborne) {
        this->flags.minus(airborne & 0xffu, 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::not_airborne_exit);
            return false;
        }
        this->reached(Branch::airborne_check_vel);
        return true;
    }

    bool exceeds_terminal_velocity(std::uint32_t term_bits) {
        auto &x = this->s.xmm;
        x[0] = _mm_xor_ps(x[0], x[0]);
        x[0] = _mm_sub_ss(x[0], _mm_set_ss(fp_math::f(term_bits)));
        this->flags.scalar_compare(x[0], x[5], false);
        if (this->flags.cf || this->flags.zf) {
            this->reached(Branch::vel_safe_exit);
            return false;
        }
        this->reached(Branch::vel_lethal);
        return true;
    }

    bool should_check_lethal_damage() {
        this->flags.logic(this->gp[ebx] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::lethal_but_immune);
            return false;
        }
        this->reached(Branch::lethal_check_obj_flag);
        return true;
    }

    bool can_apply_lethal_damage(std::uint32_t) {
        auto &gp = this->gp;
        set_low_byte(gp[ecx], this->flags.right(gp[ecx] & 0xffu, 2u, 1, false));
        this->flags.logic(gp[ecx] & 1u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::lethal_obj_bit2_set);
            return false;
        }
        this->reached(Branch::lethal_apply_damage);
        return true;
    }

    std::uint32_t or_flag_349(std::uint32_t raw) {
        return this->flags.logic((raw & 0xffu) | 0x80u, 1);
    }

    bool has_player_for_view_reset(std::uint32_t handle) {
        this->flags.minus(handle, logic::none_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_player_reset);
            return false;
        }
        this->reached(Branch::has_player_reset);
        return true;
    }

    void reset_player_view() {
        this->gp[eax] = this->gp[edi];
        call_dispatch(0xe5dceu, 0xe5dd3u, 0x158690u);
    }

    void prepare_damage_init(std::uint32_t dmg_tag) {
        this->push(0xe5dd6u, dmg_tag);
        this->gp[edx] = this->gp[esp] + 0x28u;
    }

    void init_damage_data() {
        call_direct(0xe5de5u, 0xe5deau, 0xd8bb0u);
    }

    std::uint32_t stage_damage_apply(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x2cu;
        this->push(0xe5df2u, gp[eax]);
        gp[ebx] = this->flags.logic(gp[ebx] | 4u, 4);
        this->push(0xe5df6u, gp[edi]);
        return gp[ebx];
    }

    void apply_falling_damage() {
        auto &gp = this->gp;
        call_dispatch(0xe5e03u, 0xe5e08u, 0xd8c20u);
        this->push(0xe5e08u, 0u);
        this->push(0xe5e0au, logic::none_handle);
        this->push(0xe5e0cu, logic::none_handle);
        this->push(0xe5e0eu, logic::none_handle);
        this->push(0xe5e10u, gp[edi]);
        gp[ecx] = gp[esp] + 0x38u;
        this->push(0xe5e15u, gp[ecx]);
        call_direct(0xe5e16u, 0xe5e1bu, 0xda0d0u);
    }

    bool post_mode_skips(std::uint32_t mode) {
        this->flags.minus(mode, logic::game_mode_skip, 4);
        if (this->flags.zf) {
            this->reached(Branch::post_mode_skip);
            return true;
        }
        this->reached(Branch::post_mode_active);
        return false;
    }

    bool has_post_delete_flag(std::uint32_t) {
        auto &gp = this->gp;
        gp[eax] = this->flags.right(gp[eax], 0x12u, 4, false);
        this->flags.logic(gp[eax] & 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::post_flag18_clear);
            return false;
        }
        this->reached(Branch::post_flag18_set);
        return true;
    }

    bool post_has_no_player(std::uint32_t handle) {
        this->flags.minus(handle, logic::none_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::post_has_player);
            return false;
        }
        this->reached(Branch::post_no_player);
        return true;
    }

    bool can_delete_falling_unit() {
        auto &gp = this->gp;
        gp[eax] = gp[edi];
        call_direct(0xe5e3cu, 0xe5e41u, 0xb1870u);
        this->flags.logic(gp[eax] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::post_keep_object);
            return false;
        }
        this->reached(Branch::post_delete_object);
        return true;
    }

    void delete_falling_unit() {
        this->push(0xe5e45u, this->gp[edi]);
        call_direct(0xe5e46u, 0xe5e4bu, 0xba570u);
    }

    void finish() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe5e4bu);
        gp[esi] = this->pop(0xe5e4cu);
        gp[ebp] = this->pop(0xe5e4du);
        gp[ebx] = this->pop(0xe5e4eu);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0xe5e55u, 0u);
        this->publish(0xe5e55u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::run(memory, *this);
    }
};

template<class State, class Reference, class Dispatch, class Direct>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, Direct direct_child) {
    return run_owner(s, 0xe5c50u, 0xe5e55u, reference_mode(), verify_mode(), coverage(), summary(),
                     reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Dispatch, Direct>{v, cursor, trace, dispatch_child, direct_child};
                     });
}

} // namespace halo2::native_unit_falling_damage_update_detail
