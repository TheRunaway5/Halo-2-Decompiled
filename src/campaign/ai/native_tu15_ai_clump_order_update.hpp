#pragma once
// Boundary adapter for AI clump order propagation and transition update, 20ACC0
// (native_tu15_ai_clump_order_update_systems.hpp).
// Stack args: [esp+4] clump_handle, [esp+8] forced_order; RET 8.
// Direct children: 29A9E0 (RET 16), 20ACC0 (self, RET 8), 20AEA0 (RET 4), 213D30 (RET 24).
// Dispatched children: 211690 (RET 8), 20B0F0 (RET 4).
// HALO2_REFERENCE_AI_CLUMP_ORDER_UPDATE=1 restores the translated body.
// HALO2_VERIFY_AI_CLUMP_ORDER_UPDATE=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_clump_order_update_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_clump_order_update_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_clump_order_update;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_CLUMP_ORDER_UPDATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_CLUMP_ORDER_UPDATE");
    return value;
}

enum Branch : unsigned {
    initial_handle_invalid,
    initial_handle_valid,
    no_forced_order,
    has_forced_order,
    forced_inactive_overwrite,
    forced_cur_order_invalid_overwrite,
    forced_squad_keeps_order,
    forced_squad_allows_overwrite,
    forced_word_invalid_skip_script,
    forced_order_entry_invalid,
    forced_call_211690,
    eval_inactive_skip,
    eval_cur_order_invalid_skip,
    eval_pending_invalid_call_29a9e0,
    eval_29a9e0_invalid,
    eval_delay_positive_schedule,
    eval_delay_nonpositive_apply,
    eval_pending_timer_positive_wait,
    eval_pending_timer_expired_apply,
    apply_order_invalid_unreachable,
    apply_zone_invalid_skip_213d30,
    apply_zone_valid_call_213d30,
    no_child_clump,
    recurse_child_clump,
    no_props,
    prop_continue,
    prop_done,
    sibling_continue,
    sibling_done,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI clump order update"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20acc0u, 0x20acd6u, 0x20ace0u, 0x20ace6u, 0x20aceau, 0x20ad09u, 0x20ad10u, 0x20ad1au,
    0x20ad20u, 0x20ad2cu, 0x20ad33u, 0x20ad39u, 0x20ad3du, 0x20ad41u, 0x20ad44u, 0x20ad4du,
    0x20ad51u, 0x20ad57u, 0x20ad5du, 0x20ad6bu, 0x20ad78u, 0x20ad7eu, 0x20ad85u, 0x20ad8bu,
    0x20ad9bu, 0x20ada2u, 0x20adaeu, 0x20adb6u, 0x20adc0u, 0x20adc7u, 0x20adeau, 0x20adf4u,
    0x20adf8u, 0x20adfdu, 0x20ae01u, 0x20ae64u, 0x20ae6eu, 0x20ae08u, 0x20ae17u, 0x20ae20u,
    0x20ae26u, 0x20ae41u, 0x20ae4au, 0x20ae50u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline void set_low_byte(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffffff00u) | (value & 0xffu);
}
inline void set_low_word(std::uint32_t &reg, std::uint32_t value) {
    reg = (reg & 0xffff0000u) | (value & 0xffffu);
}
inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class Direct, class Route>
struct Adapter : Port<State> {
    Direct &direct_child;
    Route &route_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, Direct &direct_in, Route &route_in)
        : Port<State>(state, cursor, trace, {}), direct_child(direct_in), route_child(route_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case handle_arg_init:
        case handle_arg_loop:
        case gametime_ptr_load:
        case apply_handle_reload:
        case props_ptr_loop:
            gp[edx] = value;
            break;
        case clumps_ptr_loop:
        case clumps_data_loop:
        case forced_scenario_ptr:
        case forced_squads_data:
        case apply_scenario_ptr:
        case apply_order_script_load:
            gp[ecx] = value;
            break;
        case forced_order_arg_load:
        case eval_zone_immediate_load:
        case props_data_loop:
            gp[ebx] = value;
            break;
        case forced_active_load:
        case eval_active_load:
            set_low_byte(gp[eax], value);
            break;
        case forced_cur_order_load:
        case eval_pending_order_load:
            set_low_word(gp[eax], value);
            break;
        case gametime_tick_load:
        case apply_orders_data_load:
        case first_child_load:
        case first_prop_load:
            gp[eax] = value;
            break;
        case apply_squads_data:
            gp[esi] = value;
            break;
        case apply_order_entry_load:
        case prop_next_load:
            gp[eax] = sextend16(value);
            break;
        case eval_cur_order_load:
        case eval_delay_out_load:
        case eval_zone_out_load:
            set_low_word(gp[ecx], value);
            break;
        case eval_pending_zone_load:
            set_low_word(gp[ebx], value);
            break;
        case next_sibling_load:
            gp[ebp] = value;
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

    bool initial_handle_valid(std::uint32_t handle) {
        this->flags.minus(handle, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::initial_handle_invalid);
            return false;
        }
        this->reached(Branch::initial_handle_valid);
        return true;
    }

    void save_callee_regs() {
        auto &gp = this->gp;
        this->push(0x20acd0u, gp[ebx]);
        this->push(0x20acd1u, gp[ebp]);
        this->push(0x20acd2u, gp[esi]);
        this->push(0x20acd3u, gp[edi]);
    }

    std::uint32_t compute_clump_and_init_prop_order(std::uint32_t handle, std::uint32_t data, std::uint32_t forced) {
        auto &gp = this->gp;
        gp[edi] = handle;
        gp[edi] = this->flags.logic(gp[edi] & 0xffffu, 4);
        gp[eax] = gp[edi];
        gp[eax] = this->flags.product(gp[eax], logic::clump_stride);
        gp[esi] = this->flags.logic(gp[esi] | logic::invalid_handle, 4);
        this->flags.minus(forced, logic::invalid_handle, 4);
        gp[ebp] = gp[eax] + data;
        return gp[ebp];
    }

    bool has_forced_order() {
        if (this->flags.zf) {
            this->reached(Branch::no_forced_order);
            return false;
        }
        this->reached(Branch::has_forced_order);
        return true;
    }

    bool forced_order_active(std::uint32_t active) {
        this->flags.logic(active & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::forced_inactive_overwrite);
            return false;
        }
        return true;
    }

    bool forced_cur_order_valid(std::uint32_t cur_ord) {
        this->flags.minus(cur_ord & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::forced_cur_order_invalid_overwrite);
            return false;
        }
        return true;
    }

    std::uint32_t scale_squad_eax(std::uint32_t ord) {
        auto &gp = this->gp;
        gp[eax] = sextend16(ord);
        gp[eax] = this->flags.product(gp[eax], logic::squad_stride);
        return gp[eax];
    }

    bool squad_keeps_order(std::uint32_t sq_fl) {
        this->flags.logic((sq_fl & 0xffu) & logic::squad_keep_order_bit, 1);
        if (!this->flags.zf) {
            this->reached(Branch::forced_squad_keeps_order);
            return true;
        }
        this->reached(Branch::forced_squad_allows_overwrite);
        return false;
    }

    void set_eax_minus_one_and_cmp_forced(std::uint32_t forced) {
        auto &gp = this->gp;
        gp[eax] = this->flags.logic(gp[eax] | logic::invalid_handle, 4);
        this->flags.minus(forced & 0xffffu, gp[eax] & 0xffffu, 2);
    }

    bool forced_order_word_valid() {
        if (this->flags.zf) {
            this->reached(Branch::forced_word_invalid_skip_script);
            return false;
        }
        return true;
    }

    std::uint32_t compute_forced_squad_ptr(std::uint32_t forced, std::uint32_t squads) {
        auto &gp = this->gp;
        gp[eax] = sextend16(forced);
        gp[eax] = this->flags.product(gp[eax], logic::squad_stride);
        gp[eax] = this->flags.plus(gp[eax], squads, 4);
        return gp[eax];
    }

    bool order_entry_valid(std::uint32_t entry_idx) {
        this->flags.minus(entry_idx & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::forced_order_entry_invalid);
            return false;
        }
        this->reached(Branch::forced_call_211690);
        return true;
    }

    std::uint32_t set_clump_tag_edi() {
        this->gp[edi] = this->flags.logic(this->gp[edi] | logic::clump_tag_bit, 4);
        return this->gp[edi];
    }

    std::uint32_t sextend_order_entry_eax(std::uint32_t) const { return this->gp[eax]; }

    std::uint32_t scale_order_entry_5(std::uint32_t idx) {
        this->gp[edx] = idx + idx * 4u;
        return this->gp[edx];
    }

    void call_211690(std::uint32_t script_id) {
        this->push(0x20ad8fu, 0u);
        this->push(0x20ad91u, script_id);
        this->call_routed(route_child, 0x20ad92u, 0x20ad97u, 0x211690u);
    }

    void set_propagated_order_to_forced() {
        this->gp[esi] = this->gp[ebx];
    }

    bool eval_order_active(std::uint32_t active) {
        this->flags.logic(active & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::eval_inactive_skip);
            return false;
        }
        return true;
    }

    bool eval_cur_order_valid(std::uint32_t cur_ord) {
        this->flags.minus(cur_ord & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::eval_cur_order_invalid_skip);
            return false;
        }
        return true;
    }

    void zero_eax() {
        this->gp[eax] = this->flags.logic(0u, 4);
    }

    void compare_pending_invalid(std::uint32_t pending) {
        this->flags.minus(pending & 0xffffu, logic::invalid_index16, 2);
    }

    bool pending_order_is_invalid() {
        if (this->flags.zf) {
            this->reached(Branch::eval_pending_invalid_call_29a9e0);
            return true;
        }
        return false;
    }

    std::uint32_t call_29a9e0(std::uint32_t clump_handle) {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x14u;
        this->push(0x20add4u, gp[eax]);
        gp[eax] = gp[esp] + 0x14u; // NOTE: after push above, esp+0x14 is original esp+0x10 (delay out)!
        this->push(0x20add9u, gp[eax]);
        this->push(0x20addau, clump_handle);
        this->push(0x20addbu, logic::invalid_handle);
        gp[eax] = gp[ecx];
        this->call(0x20addfu, 0x20ade4u, 0x29a9e0u, [&](State &v) { direct_child(v, 0x29a9e0u); });
        return gp[eax] & 0xffffu;
    }

    bool selected_order_valid(std::uint32_t ord) {
        this->flags.minus(ord & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::eval_29a9e0_invalid);
            return false;
        }
        return true;
    }

    bool delay_positive(std::uint32_t delay) {
        this->flags.logic(delay & 0xffffu, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::eval_delay_nonpositive_apply);
            return false;
        }
        this->reached(Branch::eval_delay_positive_schedule);
        return true;
    }

    bool timer_still_positive(std::uint32_t timer) {
        this->flags.minus(timer & 0xffffu, 0u, 2);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            this->reached(Branch::eval_pending_timer_positive_wait);
            return true;
        }
        this->reached(Branch::eval_pending_timer_expired_apply);
        return false;
    }

    void set_propagated_order_invalid() {
        this->gp[esi] = this->flags.logic(this->gp[esi] | logic::invalid_handle, 4);
    }

    bool apply_order_valid(std::uint32_t ord) {
        this->flags.minus(ord & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::apply_order_invalid_unreachable);
            return false;
        }
        return true;
    }

    void call_20b0f0(std::uint32_t, std::uint32_t ord) {
        this->gp[esi] = sextend16(ord);
        this->push(0x20ae75u, 1u);
        this->call_routed(route_child, 0x20ae77u, 0x20ae7cu, 0x20b0f0u);
    }

    bool zone_word_valid() {
        this->flags.minus(this->gp[ebx] & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::apply_zone_invalid_skip_213d30);
            return false;
        }
        this->reached(Branch::apply_zone_valid_call_213d30);
        return true;
    }

    void call_213d30() {
        auto &gp = this->gp;
        this->push(0x20ae82u, 0u);
        this->push(0x20ae84u, logic::invalid_handle);
        gp[edi] = this->flags.logic(gp[edi] | logic::clump_tag_bit, 4);
        this->push(0x20ae8cu, gp[edi]);
        this->push(0x20ae8du, logic::invalid_handle);
        this->push(0x20ae8fu, logic::invalid_handle);
        this->push(0x20ae91u, gp[ebx]);
        this->call(0x20ae92u, 0x20ae97u, 0x213d30u, [&](State &v) { direct_child(v, 0x213d30u); });
    }

    bool has_child_clump(std::uint32_t first_child) {
        this->flags.minus(first_child, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_child_clump);
            return false;
        }
        this->reached(Branch::recurse_child_clump);
        return true;
    }

    void recurse_child(std::uint32_t first_child) {
        this->push(0x20ae10u, this->gp[esi]);
        this->push(0x20ae11u, first_child);
        this->call(0x20ae12u, 0x20ae17u, 0x20acc0u, [&](State &v) { direct_child(v, 0x20acc0u); });
    }

    bool has_props(std::uint32_t first_prop) {
        this->flags.minus(first_prop, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::no_props);
            return false;
        }
        return true;
    }

    std::uint32_t prepare_and_call_20aea0(std::uint32_t prop_h, std::uint32_t p_data) {
        auto &gp = this->gp;
        gp[edi] = prop_h;
        gp[edi] = this->flags.logic(gp[edi] & 0xffffu, 4);
        gp[edi] = this->flags.product(gp[edi], logic::prop_stride);
        this->push(0x20ae37u, prop_h);
        gp[eax] = gp[esi];
        gp[edi] = this->flags.plus(gp[edi], p_data, 4);
        this->call(0x20ae3cu, 0x20ae41u, 0x20aea0u, [&](State &v) { direct_child(v, 0x20aea0u); });
        return gp[edi];
    }

    std::uint32_t sextend_next_prop(std::uint32_t) const { return this->gp[eax]; }

    bool more_props(std::uint32_t next_prop) {
        this->flags.minus(next_prop, logic::invalid_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::prop_continue);
            return true;
        }
        this->reached(Branch::prop_done);
        return false;
    }

    void compare_next_sibling(std::uint32_t next_sib) {
        this->flags.minus(next_sib, logic::invalid_handle, 4);
    }

    bool has_next_sibling() {
        if (!this->flags.zf) {
            this->reached(Branch::sibling_continue);
            return true;
        }
        this->reached(Branch::sibling_done);
        return false;
    }

    void finish_loop() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20ae5au);
        gp[esi] = this->pop(0x20ae5bu);
        gp[ebp] = this->pop(0x20ae5cu);
        gp[ebx] = this->pop(0x20ae5du);
        finish_early();
    }

    void finish_early() {
        auto &gp = this->gp;
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x20ae61u, 8u);
        this->publish(0x20ae61u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::update_clump_orders(memory, *this);
    }
};

template<class State, class Reference, class Direct, class Route>
bool bridge(State &s, Reference reference, Direct direct_child, Route route_child) {
    return run_owner(s, 0x20acc0u, 0x20ae61u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Direct, Route>{v, cursor, trace, direct_child, route_child};
        });
}

} // namespace halo2::native_ai_clump_order_update_detail
