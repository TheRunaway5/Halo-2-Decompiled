#pragma once
// Boundary adapter for unit damage-ping state update, E69A0
// (native_tu15_unit_ping_state_update_systems.hpp).
// Stack arguments: [esp+4] unit handle, [esp+8] out_state pointer (RET 8).
// Calls direct child E72E0 (RET 12) and dispatched child 111A20 (RET 8).
// HALO2_REFERENCE_UNIT_PING_STATE_UPDATE=1 restores the translated body.
// HALO2_VERIFY_UNIT_PING_STATE_UPDATE=1 verifies native execution against it.
#include "gameplay/native_tu15_small_queries_common.hpp"
#include "gameplay/units/native_tu15_unit_ping_state_update_systems.hpp"
#include <iterator>

namespace halo2::native_unit_ping_state_update_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_unit_ping_state_update;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_UNIT_PING_STATE_UPDATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_UNIT_PING_STATE_UPDATE");
    return value;
}

enum Branch : unsigned {
    timer_lt_dur,
    timer_ge_dur,
    timer_gt_one,
    timer_le_one,
    ping_not_expired,
    ping_expired,
    ping_type_nonzero,
    ping_type_zero,
    action_match_14,
    action_match_15,
    action_match_16,
    action_match_17,
    action_no_match,
    below_half_dur,
    ge_half_dur,
    globals_null,
    globals_nonnull,
    globals_flag_set,
    globals_flag_clear,
    first_ping_tick,
    not_first_ping_tick,
    not_at_limit,
    at_limit,
    ping_inactive_exit,
    ping_active,
    anim_match_3f,
    anim_match_6b2,
    anim_other,
    has_anim_false,
    has_anim_true,
    ping_type_heavy,
    ping_type_not_heavy,
    ping_type_light,
    ping_type_other_out,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"Unit ping state update"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0xe69a1u, 0xe69acu, 0xe69b2u, 0xe69bcu, 0xe69c0u,
    0xe69c6u, 0xe69d3u, 0xe69f2u, 0xe6a00u, 0xe6a03u,
    0xe6a07u, 0xe6a0eu, 0xe6a14u, 0xe6a1au, 0xe6a23u,
    0xe6a27u, 0xe6a4au, 0xe6a50u, 0xe6a5cu, 0xe6a5fu,
    0xe6a63u, 0xe6a6au, 0xe6a70u, 0xe6a76u, 0xe6a7fu,
    0xe6a84u, 0xe6a8du, 0xe6a93u, 0xe6aa9u, 0xe6ab2u,
    0xe6abbu, 0xe6accu, 0xe6ae3u, 0xe6aeau, 0xe6af6u,
    0xe6b03u, 0xe6b0au, 0xe6b1bu, 0xe6b1fu,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
}
inline std::uint32_t sextend8(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int8_t(raw & 0xffu)));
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
        case arg_unit_handle:
        case unit_ptr_cancel:
        case game_state_ptr:
        case anim_current_action:
        case arg_handle_anim_check:
        case out_state_ptr_alt:
            gp[eax] = value;
            break;
        case anim_mgr_offset:
            gp[eax] = sextend16(value);
            break;
        case object_headers_ptr:
            gp[ebp] = value;
            break;
        case object_data_init:
        case unit_ptr_expire:
        case out_state_ptr_cancel:
        case out_action_cancel:
        case object_data_cancel:
        case out_state_ptr_heavy:
            gp[ecx] = value;
            break;
        case unit_ptr_init:
            gp[esi] = value;
            break;
        case ping_type_out_load:
            set_low_word(gp[esi], value);
            break;
        case ping_timer_load:
            set_low_byte(gp[ebx], value);
            break;
        case ping_duration_load:
        case cancel_duration_load:
            set_low_byte(gp[edx], value);
            break;
        case cancel_timer_load:
            set_low_byte(gp[ecx], value);
            break;
        case object_data_expire:
        case arg_handle_event:
        case out_state_ptr_light:
            gp[edx] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void push_scratch_slot() { this->push(0xe69a0u, this->gp[ecx]); }

    void save_ebx_and_mask(std::uint32_t) {
        auto &gp = this->gp;
        this->push(0xe69a5u, gp[ebx]);
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        this->push(0xe69abu, gp[ebp]);
    }

    std::uint32_t compute_entry_offset() {
        auto &gp = this->gp;
        gp[eax] = gp[eax] + gp[eax] * 2u;
        gp[eax] = this->flags.shift(gp[eax], 2u, 4);
        this->push(0xe69bbu, gp[esi]);
        return gp[eax];
    }

    std::uint32_t increment_timer_and_compare(std::uint32_t, std::uint32_t) {
        auto &gp = this->gp;
        set_low_byte(gp[ebx], this->flags.increment(gp[ebx] & 0xffu, 1, false));
        set_low_byte(gp[ecx], gp[ebx]);
        this->flags.minus(gp[ecx] & 0xffu, gp[edx] & 0xffu, 1);
        this->push(0xe69d2u, gp[edi]);
        return gp[ebx] & 0xffu;
    }

    std::uint32_t compute_reached_limit() {
        auto &gp = this->gp;
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::timer_lt_dur);
            gp[edi] = sextend8(gp[edx]);
        } else {
            this->reached(Branch::timer_ge_dur);
            this->flags.minus(gp[ecx] & 0xffu, 1u, 1);
            gp[edi] = 1u;
            if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
                this->reached(Branch::timer_gt_one);
            } else {
                this->reached(Branch::timer_le_one);
                gp[edi] = sextend8(gp[ecx]);
            }
        }
        gp[ebx] = sextend8(gp[ecx]);
        this->flags.minus(gp[edi], gp[ebx], 4);
        return this->flags.zf ? 1u : 0u;
    }

    bool prepare_sentinels_and_check_expired() {
        auto &gp = this->gp;
        gp[edi] = this->flags.logic(gp[edi] | 0xffffffffu, 4);
        gp[ebx] = this->flags.logic(0u, 4);
        this->flags.minus(gp[ecx] & 0xffu, gp[edx] & 0xffu, 1);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::ping_not_expired);
            return false;
        }
        this->reached(Branch::ping_expired);
        return true;
    }

    bool is_ping_type_zero(std::uint32_t raw) {
        this->flags.minus(raw & 0xffffu, this->gp[ebx] & 0xffffu, 2);
        if (!this->flags.zf) {
            this->reached(Branch::ping_type_nonzero);
            return false;
        }
        this->reached(Branch::ping_type_zero);
        return true;
    }

    bool is_cancellable_action(std::uint32_t action) {
        this->flags.minus(action, logic::actions::ping_cancel_0, 4);
        if (this->flags.zf) {
            this->reached(Branch::action_match_14);
            return true;
        }
        this->flags.minus(action, logic::actions::ping_cancel_1, 4);
        if (this->flags.zf) {
            this->reached(Branch::action_match_15);
            return true;
        }
        this->flags.minus(action, logic::actions::ping_cancel_2, 4);
        if (this->flags.zf) {
            this->reached(Branch::action_match_16);
            return true;
        }
        this->flags.minus(action, logic::actions::ping_cancel_3, 4);
        if (this->flags.zf) {
            this->reached(Branch::action_match_17);
            return true;
        }
        this->reached(Branch::action_no_match);
        return false;
    }

    bool reached_half_duration(std::uint32_t, std::uint32_t) {
        auto &gp = this->gp;
        set_low_byte(gp[edx], this->flags.right(gp[edx] & 0xffu, 1u, 1, true));
        this->flags.minus(gp[ecx] & 0xffu, gp[edx] & 0xffu, 1);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::below_half_dur);
            return false;
        }
        this->reached(Branch::ge_half_dur);
        return true;
    }

    bool game_state_is_null(std::uint32_t gs) {
        this->flags.minus(gs, this->gp[ebx], 4);
        if (this->flags.zf) {
            this->reached(Branch::globals_null);
            return true;
        }
        this->reached(Branch::globals_nonnull);
        return false;
    }

    bool game_state_flag_clear(std::uint32_t flag_byte) {
        this->flags.minus(flag_byte & 0xffu, this->gp[ebx] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::globals_flag_set);
            return false;
        }
        this->reached(Branch::globals_flag_clear);
        return true;
    }

    bool is_first_ping_tick(std::uint32_t cur_timer) {
        this->flags.minus(cur_timer & 0xffu, 1u, 1);
        if (this->flags.zf) {
            this->reached(Branch::first_ping_tick);
            return true;
        }
        this->reached(Branch::not_first_ping_tick);
        return false;
    }

    bool reached_limit_nonzero(std::uint32_t limit_byte) {
        this->flags.minus(limit_byte & 0xffu, this->gp[ebx] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::not_at_limit);
            return false;
        }
        this->reached(Branch::at_limit);
        return true;
    }

    void emit_ping_event(std::uint32_t handle) {
        this->push(0xe6a97u, logic::event_scale_one);
        this->push(0xe6a9cu, logic::event_kind);
        this->push(0xe6a9eu, handle);
        this->gp[edx] = logic::event_channel;
        this->call(0xe6aa4u, 0xe6aa9u, 0xe72e0u, [&](State &v) { direct_child(v, 0xe72e0u); });
    }

    bool is_ping_inactive(std::uint32_t ping_type) {
        this->flags.minus(ping_type & 0xffffu, this->gp[edi] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::ping_inactive_exit);
            return true;
        }
        this->reached(Branch::ping_active);
        return false;
    }

    std::uint32_t add_anim_mgr_offset(std::uint32_t) {
        return this->gp[eax] = this->flags.plus(this->gp[eax], this->gp[esi], 4);
    }

    bool wants_alt_ping_anim(std::uint32_t anim_action) {
        this->flags.minus(anim_action, logic::actions::anim_check_0, 4);
        if (this->flags.zf) {
            this->reached(Branch::anim_match_3f);
            return true;
        }
        this->flags.minus(anim_action, logic::actions::anim_ping_alt, 4);
        if (this->flags.zf) {
            this->reached(Branch::anim_match_6b2);
            return true;
        }
        this->reached(Branch::anim_other);
        return false;
    }

    bool query_alt_ping_anim(std::uint32_t) {
        this->push(0xe6ad0u, logic::actions::anim_ping_alt);
        this->push(0xe6ad5u, logic::actions::anim_mode_any);
        this->call(0xe6adau, 0xe6adfu, 0x111a20u,
                   [&](State &v) { dispatch_child(v, 0x111a20u, 0xe6adau); });
        this->flags.logic(this->gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::has_anim_false);
            return false;
        }
        this->reached(Branch::has_anim_true);
        return true;
    }

    void pop_inner_for_alt() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe6ae7u);
        gp[esi] = this->pop(0xe6ae8u);
        gp[ebp] = this->pop(0xe6ae9u);
    }

    void finish_after_alt_store() {
        auto &gp = this->gp;
        gp[ebx] = this->pop(0xe6af1u);
        gp[ecx] = this->pop(0xe6af2u);
        this->ret(0xe6af3u, 8u);
        this->publish(0xe6af3u);
    }

    bool is_ping_heavy(std::uint32_t) {
        this->flags.minus(this->gp[esi] & 0xffffu, 1u, 2);
        if (this->flags.zf) {
            this->reached(Branch::ping_type_heavy);
            return true;
        }
        this->reached(Branch::ping_type_not_heavy);
        return false;
    }

    void pop_inner_for_heavy() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe6b07u);
        gp[esi] = this->pop(0xe6b08u);
        gp[ebp] = this->pop(0xe6b09u);
    }

    void finish_after_heavy_store() {
        auto &gp = this->gp;
        gp[ebx] = this->pop(0xe6b11u);
        gp[ecx] = this->pop(0xe6b12u);
        this->ret(0xe6b13u, 8u);
        this->publish(0xe6b13u);
    }

    bool is_ping_light(std::uint32_t) {
        this->flags.minus(this->gp[esi] & 0xffffu, this->gp[ebx] & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::ping_type_light);
            return true;
        }
        this->reached(Branch::ping_type_other_out);
        return false;
    }

    void finish_default() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0xe6b26u);
        gp[esi] = this->pop(0xe6b27u);
        gp[ebp] = this->pop(0xe6b28u);
        gp[ebx] = this->pop(0xe6b29u);
        gp[ecx] = this->pop(0xe6b2au);
        this->ret(0xe6b2bu, 8u);
        this->publish(0xe6b2bu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::run(memory, *this);
    }
};

template<class State, class Reference, class Dispatch, class Direct>
bool bridge(State &s, Reference reference, Dispatch dispatch_child, Direct direct_child) {
    return run_owner(s, 0xe69a0u, 0xe6b2bu, reference_mode(), verify_mode(), coverage(), summary(),
                     reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
                         return Adapter<State, Dispatch, Direct>{v, cursor, trace, dispatch_child, direct_child};
                     });
}

} // namespace halo2::native_unit_ping_state_update_detail
