#pragma once
// Boundary adapter for AI prop order update and ending-condition evaluator,
// 20AEA0 (native_tu15_ai_prop_order_update_systems.hpp).
// Register arg: EAX = forced_order; stack arg: [esp+4] prop_handle; RET 4.
// Direct children: 20CFF0, 29A9E0 (RET 16), 29AB30 (RET 8).
// Dispatched children: 20B150 (RET 8), 203B60 (RET 0), 1EC820 (RET 4).
// HALO2_REFERENCE_AI_PROP_ORDER_UPDATE=1 restores the translated body.
// HALO2_VERIFY_AI_PROP_ORDER_UPDATE=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_prop_order_update_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_prop_order_update_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_prop_order_update;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_PROP_ORDER_UPDATE");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_PROP_ORDER_UPDATE");
    return value;
}

enum Branch : unsigned {
    forced_not_active_overwrite,
    forced_cur_invalid_overwrite,
    forced_squad_keeps_order,
    forced_squad_allows_overwrite,
    eval_inactive_skip,
    eval_no_order_skip,
    pending_timer_wait,
    pending_timer_ready,
    eval_29a9e0_invalid,
    eval_delay_positive_schedule,
    eval_delay_nonpositive_apply,
    apply_order_invalid_unreachable,
    apply_no_zone_skip,
    apply_zone_call,
    s2_has_pending_exit,
    s2_already_triggered_exit,
    s2_no_order_exit,
    s2_null_squad_exit,
    s2_group_a_empty_exit,
    s2_group_b_empty_exit,
    cond_rule_any,
    cond_rule_all,
    cond_count_nonpositive_exit,
    cond_expr_invalid_skip,
    cond_not_satisfied_next,
    cond_threshold_reached,
    cond_satisfied_need_more,
    cond_loop_unmet_exit,
    trigger_no_zone,
    trigger_with_zone,
    notify_ai_disabled,
    notify_list_end,
    notify_actor_step,
    trigger_zone_invalid_skip,
    trigger_zone_call,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI prop order update"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x20aea5u, 0x20aebau, 0x20aebfu, 0x20aecau, 0x20aecfu, 0x20aedcu, 0x20aee4u, 0x20aeeau,
    0x20aefeu, 0x20af07u, 0x20af13u, 0x20af1bu, 0x20af25u, 0x20af2cu, 0x20af4cu, 0x20af56u,
    0x20af5au, 0x20af5fu, 0x20af63u, 0x20af69u, 0x20af8au, 0x20af95u, 0x20afa2u, 0x20afb0u,
    0x20afb6u, 0x20afc6u, 0x20afd0u, 0x20afd9u, 0x20afe2u, 0x20afe5u, 0x20afe9u, 0x20afefu,
    0x20aff9u, 0x20affdu, 0x20b002u, 0x20b005u, 0x20b011u, 0x20b019u, 0x20b023u, 0x20b031u,
    0x20b03au, 0x20b03fu, 0x20b044u, 0x20b04au, 0x20b04eu, 0x20b052u, 0x20b067u, 0x20b078u,
    0x20b082u, 0x20b08bu, 0x20b090u, 0x20b096u, 0x20b0a2u, 0x20b0a8u, 0x20b0bcu, 0x20b0bfu,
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
        case prop_handle_arg_load:
        case s2_cond_set_ptr_load:
            gp[ebp] = value;
            break;
        case props_array_load:
        case forced_scenario_load:
        case forced_squads_load:
        case local_matched_inc_load:
        case local_cond_idx_reload:
        case local_squad_ptr_reload:
            gp[eax] = value;
            break;
        case forced_cur_order_load:
        case eval_pending_order_load:
        case s2_cur_order_load:
        case cond_count_req_load:
        case cond_expr_index_load:
            set_low_word(gp[eax], value);
            break;
        case eval_cur_order_load:
        case local_out_delay_load:
        case local_out_zone_sched_load:
            set_low_word(gp[ecx], value);
            break;
        case eval_pending_zone_load:
            set_low_word(gp[edi], value);
            break;
        case local_out_zone_apply_load:
        case s2_squads_load:
            gp[edi] = value;
            break;
        case s2_triggered_load:
        case notify_ai_enabled_load:
            set_low_byte(gp[eax], value);
            break;
        case s2_scenario_load:
        case prop_handle_cond_reload:
        case notify_ai_globals_load:
        case notify_actors_data_load:
            gp[edx] = value;
            break;
        case cond_entries_ptr_load:
        case cond_entry_flags_load:
        case cond_count_loop_load:
        case notify_actors_array_load:
            gp[ecx] = value;
            break;
        case cond_zone_flag_load:
            set_low_word(gp[ebp], value);
            break;
        case prop_handle_trigger_reload:
            gp[ebx] = value;
            break;
        case iter_next_actor_load:
        case notify_actor_next_load:
            gp[esi] = value;
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }

    void open_frame_and_save_ebx_ebp() {
        auto &gp = this->gp;
        gp[esp] = this->flags.minus(gp[esp], logic::frame_size, 4);
        this->push(0x20aea3u, gp[ebx]);
        this->push(0x20aea4u, gp[ebp]);
    }

    std::uint32_t save_esi_scale_prop_and_save_forced(std::uint32_t prop_handle) {
        auto &gp = this->gp;
        this->push(0x20aea9u, gp[esi]);
        gp[esi] = prop_handle;
        gp[esi] = this->flags.logic(gp[esi] & 0xffffu, 4);
        gp[esi] = this->flags.product(gp[esi], logic::prop_stride);
        gp[ebx] = gp[eax];
        return gp[esi];
    }

    std::uint32_t add_props_base_cmp_forced_and_save_edi(std::uint32_t prop_off, std::uint32_t props_data) {
        auto &gp = this->gp;
        gp[esi] = this->flags.plus(prop_off, props_data, 4);
        this->flags.minus(gp[ebx], logic::invalid_handle, 4);
        this->push(0x20aec5u, gp[edi]);
        set_low_byte(gp[ecx], logic::flags2_order_active_bit);
        return gp[esi];
    }

    bool has_forced_order() const { return !this->flags.zf; }

    bool forced_prop_is_active(std::uint32_t f2) {
        this->flags.logic((f2 & 0xffu) & (this->gp[ecx] & 0xffu), 1);
        if (this->flags.zf) {
            this->reached(Branch::forced_not_active_overwrite);
            return false;
        }
        return true;
    }

    bool forced_cur_order_valid(std::uint32_t cur_ord) {
        this->flags.minus(cur_ord & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::forced_cur_invalid_overwrite);
            return false;
        }
        return true;
    }

    void sextend_forced_cur_order(std::uint32_t cur_ord) {
        this->gp[edx] = sextend16(cur_ord);
    }

    std::uint32_t scale_forced_squad() {
        this->gp[edx] = this->flags.product(this->gp[edx], logic::squad_stride);
        return this->gp[edx];
    }

    bool forced_squad_keeps_order(std::uint32_t sq_fl) {
        this->flags.logic((sq_fl & 0xffu) & logic::squad_keep_order_bit, 1);
        if (!this->flags.zf) {
            this->reached(Branch::forced_squad_keeps_order);
            return true;
        }
        this->reached(Branch::forced_squad_allows_overwrite);
        return false;
    }

    void call_forced_order_apply(std::uint32_t prop_handle) {
        this->push(0x20aef1u, 0u);
        this->push(0x20aef3u, prop_handle);
        this->call_routed(route_child, 0x20aef4u, 0x20aef9u, 0x20b150u);
    }

    bool eval_prop_is_active(std::uint32_t f2) {
        this->flags.logic((f2 & 0xffu) & (this->gp[ecx] & 0xffu), 1);
        if (this->flags.zf) {
            this->reached(Branch::eval_inactive_skip);
            return false;
        }
        return true;
    }

    bool eval_cur_order_valid(std::uint32_t cur_ord) {
        this->flags.minus(cur_ord & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::eval_no_order_skip);
            return false;
        }
        return true;
    }

    std::uint32_t zero_eax() {
        this->gp[eax] = this->flags.logic(0u, 4);
        return 0u;
    }

    void compare_pending_order(std::uint32_t pend) {
        this->flags.minus(pend & 0xffffu, logic::invalid_index16, 2);
    }

    bool pending_order_is_invalid() const { return this->flags.zf; }

    bool pending_timer_expired(std::uint32_t timer) {
        this->flags.minus(timer & 0xffffu, 0u, 2);
        if (!this->flags.zf && (this->flags.sf == this->flags.of)) {
            this->reached(Branch::pending_timer_wait);
            return false;
        }
        this->reached(Branch::pending_timer_ready);
        return true;
    }

    std::uint32_t call_evaluate_order(std::uint32_t prop_handle) {
        auto &gp = this->gp;
        gp[edx] = gp[esp] + 0x14u;
        this->push(0x20af36u, gp[edx]);
        gp[eax] = gp[esp] + 0x14u;
        this->push(0x20af3bu, gp[eax]);
        this->push(0x20af3cu, logic::invalid_handle);
        this->push(0x20af3eu, prop_handle);
        gp[eax] = gp[ecx];
        this->call(0x20af41u, 0x20af46u, 0x29a9e0u, [&](State &v) { direct_child(v, 0x29a9e0u); });
        return gp[eax];
    }

    bool evaluated_order_valid(std::uint32_t ord) {
        this->flags.minus(ord & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::eval_29a9e0_invalid);
            return false;
        }
        return true;
    }

    bool eval_delay_positive(std::uint32_t delay) {
        this->flags.logic(delay & 0xffffu, 2);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::eval_delay_nonpositive_apply);
            return false;
        }
        this->reached(Branch::eval_delay_positive_schedule);
        return true;
    }

    bool apply_order_valid(std::uint32_t ord) {
        this->flags.minus(ord & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::apply_order_invalid_unreachable);
            return false;
        }
        return true;
    }

    void call_apply_order_and_optional_zone(std::uint32_t prop_handle, std::uint32_t ord) {
        auto &gp = this->gp;
        this->push(0x20af73u, 1u);
        this->push(0x20af75u, prop_handle);
        gp[ebx] = ord;
        this->call_routed(route_child, 0x20af78u, 0x20af7du, 0x20b150u);
        this->flags.minus(gp[edi] & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::apply_no_zone_skip);
            return;
        }
        this->reached(Branch::apply_zone_call);
        gp[eax] = prop_handle;
        this->call_routed(route_child, 0x20af85u, 0x20af8au, 0x203b60u);
    }

    bool s2_no_pending_order(std::uint32_t pend) {
        this->flags.minus(pend & 0xffffu, logic::invalid_index16, 2);
        if (!this->flags.zf) {
            this->reached(Branch::s2_has_pending_exit);
            return false;
        }
        return true;
    }

    bool s2_not_triggered(std::uint32_t triggered) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(0u, 4);
        this->flags.minus(triggered & 0xffu, 0u, 1);
        if (!this->flags.zf) {
            this->reached(Branch::s2_already_triggered_exit);
            return false;
        }
        return true;
    }

    bool s2_cur_order_valid(std::uint32_t cur_ord) {
        this->flags.minus(cur_ord & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::s2_no_order_exit);
            return false;
        }
        return true;
    }

    std::uint32_t compute_s2_squad_ptr(std::uint32_t cur_ord, std::uint32_t squads) {
        auto &gp = this->gp;
        gp[eax] = sextend16(cur_ord);
        gp[eax] = this->flags.product(gp[eax], logic::squad_stride);
        gp[eax] = this->flags.plus(gp[eax], squads, 4);
        this->flags.minus(gp[eax], gp[ecx], 4);
        return gp[eax];
    }

    bool s2_squad_nonnull() {
        if (this->flags.zf) {
            this->reached(Branch::s2_null_squad_exit);
            return false;
        }
        return true;
    }

    bool s2_group_a_positive(std::uint32_t cnt) {
        this->flags.minus(cnt, this->gp[ecx], 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::s2_group_a_empty_exit);
            return false;
        }
        return true;
    }

    bool s2_group_b_positive(std::uint32_t cnt) {
        this->flags.minus(cnt, this->gp[ecx], 4);
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::s2_group_b_empty_exit);
            return false;
        }
        return true;
    }

    void compare_rule_zero(std::uint32_t rule) {
        this->flags.minus(rule & 0xffffu, this->gp[ecx] & 0xffffu, 2);
    }

    bool cond_rule_is_any() {
        if (this->flags.zf) {
            this->reached(Branch::cond_rule_any);
            return true;
        }
        this->reached(Branch::cond_rule_all);
        return false;
    }

    void compare_cond_count_zero(std::uint32_t cnt) {
        this->flags.minus(cnt, this->gp[ecx], 4);
    }

    bool cond_count_positive() {
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::cond_count_nonpositive_exit);
            return false;
        }
        return true;
    }

    std::uint32_t compute_cond_entry_ptr(std::uint32_t entries, std::uint32_t idx) {
        auto &gp = this->gp;
        gp[edi] = entries + idx * 8u;
        gp[eax] = this->flags.logic(0u, 4);
        return gp[edi];
    }

    bool cond_expr_valid(std::uint32_t expr) {
        this->flags.minus(expr & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::cond_expr_invalid_skip);
            return false;
        }
        return true;
    }

    void call_eval_condition(std::uint32_t prop_handle, std::uint32_t) {
        auto &gp = this->gp;
        this->push(0x20b027u, prop_handle);
        this->push(0x20b028u, gp[eax]);
        gp[ebx] = this->flags.logic(gp[ebx] | logic::invalid_handle, 4);
        this->call(0x20b02cu, 0x20b031u, 0x29ab30u, [&](State &v) { direct_child(v, 0x29ab30u); });
    }

    bool cond_result_satisfied(std::uint32_t entry_fl) {
        auto &gp = this->gp;
        gp[ecx] = this->flags.logic(entry_fl & 1u, 4);
        this->flags.minus(gp[eax] & 0xffu, gp[ecx] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::cond_not_satisfied_next);
            return false;
        }
        return true;
    }

    std::uint32_t inc_matched(std::uint32_t cur) {
        this->gp[eax] = this->flags.increment(cur, 4, false);
        return this->gp[eax];
    }

    void compare_matched_req(std::uint32_t next_m, std::uint32_t req_m) {
        this->flags.minus(next_m & 0xffffu, req_m & 0xffffu, 2);
    }

    bool matched_reached_req() {
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::cond_threshold_reached);
            return true;
        }
        this->reached(Branch::cond_satisfied_need_more);
        return false;
    }

    std::uint32_t inc_cond_idx(std::uint32_t prev) {
        this->gp[eax] = this->flags.increment(prev, 4, false);
        return this->gp[eax];
    }

    std::uint32_t sextend_cond_idx_and_cmp(std::uint32_t next_idx, std::uint32_t total_cnt) {
        this->gp[eax] = sextend16(next_idx);
        this->flags.minus(this->gp[eax], total_cnt, 4);
        return this->gp[eax];
    }

    bool cond_loop_continue() const { return this->flags.sf != this->flags.of; }

    void finish_unmet() {
        auto &gp = this->gp;
        this->reached(Branch::cond_loop_unmet_exit);
        gp[edi] = this->pop(0x20b05du);
        gp[esi] = this->pop(0x20b05eu);
        gp[ebp] = this->pop(0x20b05fu);
        gp[ebx] = this->pop(0x20b060u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x20b064u, 4u);
        this->publish(0x20b064u);
    }

    void compute_trigger_zone(std::uint32_t zflag) {
        auto &gp = this->gp;
        this->flags.logic(zflag & 0xffffu, 2);
        if (this->flags.zf) {
            this->reached(Branch::trigger_no_zone);
            gp[edi] = this->flags.logic(gp[edi] | logic::invalid_handle, 4);
        } else {
            this->reached(Branch::trigger_with_zone);
            gp[edi] = gp[ebp] + logic::condition_zone_bias;
        }
    }

    void prepare_iter_call(std::uint32_t prop_handle) {
        this->gp[eax] = prop_handle;
        this->gp[ecx] = this->gp[esp] + 0x20u;
    }

    void call_init_actor_iter() {
        this->call(0x20b086u, 0x20b08bu, 0x20cff0u, [&](State &v) { direct_child(v, 0x20cff0u); });
    }

    bool notify_ai_enabled(std::uint32_t enabled) {
        this->flags.logic(enabled & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::notify_ai_disabled);
            return false;
        }
        return true;
    }

    bool notify_has_actor(std::uint32_t actor_handle) {
        this->flags.minus(actor_handle, logic::invalid_handle, 4);
        if (this->flags.zf) {
            this->reached(Branch::notify_list_end);
            return false;
        }
        this->reached(Branch::notify_actor_step);
        return true;
    }

    std::uint32_t compute_notify_actor_ptr(std::uint32_t actor_handle, std::uint32_t actors_data) {
        auto &gp = this->gp;
        gp[eax] = actor_handle;
        gp[eax] = this->flags.logic(gp[eax] & 0xffffu, 4);
        gp[eax] = this->flags.product(gp[eax], logic::actor_stride);
        gp[eax] = this->flags.plus(gp[eax], actors_data, 4);
        return gp[eax];
    }

    std::uint32_t copy_actor_to_ecx(std::uint32_t actor_handle) {
        this->gp[ecx] = actor_handle;
        return actor_handle;
    }

    void call_notify_actor(std::uint32_t actor_handle) {
        this->push(0x20b0c3u, actor_handle);
        this->call_routed(route_child, 0x20b0c4u, 0x20b0c9u, 0x1ec820u);
    }

    void call_trigger_optional_zone(std::uint32_t prop_handle) {
        this->flags.minus(this->gp[edi] & 0xffffu, logic::invalid_index16, 2);
        if (this->flags.zf) {
            this->reached(Branch::trigger_zone_invalid_skip);
            return;
        }
        this->reached(Branch::trigger_zone_call);
        this->gp[eax] = prop_handle;
        this->call_routed(route_child, 0x20b0d3u, 0x20b0d8u, 0x203b60u);
    }

    void finish_common() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x20b0d8u);
        gp[esi] = this->pop(0x20b0d9u);
        gp[ebp] = this->pop(0x20b0dau);
        gp[ebx] = this->pop(0x20b0dbu);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x20b0dfu, 4u);
        this->publish(0x20b0dfu);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::update_prop_order(memory, *this);
    }
};

template<class State, class Reference, class Direct, class Route>
bool bridge(State &s, Reference reference, Direct direct_child, Route route_child) {
    return run_owner(s, 0x20aea0u, 0x20b0dfu, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, Direct, Route>{v, cursor, trace, direct_child, route_child};
        });
}

} // namespace halo2::native_ai_prop_order_update_detail
