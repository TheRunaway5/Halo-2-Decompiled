#pragma once
// Boundary adapter for AI trigger condition evaluator, 29AB30
// (native_tu15_ai_trigger_condition_eval_systems.hpp).
// Register arg: EBX = clump_handle; stack args: [esp+4] trigger_idx (i16),
// [esp+8] prop_handle; returns AL (bool); RET 8.
// Direct child: 29AC70. Dispatched child: 29AFD0 (RET 12).
// HALO2_REFERENCE_AI_TRIGGER_CONDITION_EVAL=1 restores the translated body.
// HALO2_VERIFY_AI_TRIGGER_CONDITION_EVAL=1 verifies native execution against it.
#include "campaign/ai/native_tu15_ai_trigger_condition_eval_systems.hpp"
#include "gameplay/native_tu15_small_queries_common.hpp"
#include <iterator>

namespace halo2::native_ai_trigger_condition_eval_detail {

using native_object_tick_detail::Trace;
using namespace native_object_tick_detail::boundary;
using native_small_queries_detail::flag;
using native_small_queries_detail::run_owner;
using native_small_queries_detail::VerifySummary;
namespace logic = halo2::native_ai_trigger_condition_eval;
using Access = logic::Access;

inline bool reference_mode() {
    static const bool value = flag("HALO2_REFERENCE_AI_TRIGGER_CONDITION_EVAL");
    return value;
}
inline bool verify_mode() {
    static const bool value = flag("HALO2_VERIFY_AI_TRIGGER_CONDITION_EVAL");
    return value;
}

enum Branch : unsigned {
    latch_check_already_set,
    latch_check_not_set,
    rule_any,
    rule_all,
    cond_count_nonpositive,
    clump_cond_matched,
    clump_cond_unmatched,
    prop_cond_matched,
    prop_cond_unmatched,
    prop_invalid_clump_valid_skip,
    fallback_cond_matched,
    fallback_cond_unmatched,
    threshold_met_early,
    matched_need_more,
    post_loop_unmet_false,
    post_loop_met_true,
    met_not_latchable_true,
    met_latch_bit_true,
    branch_count,
};

inline std::atomic<std::uint64_t> &coverage() {
    static std::atomic<std::uint64_t> value{0};
    return value;
}
inline VerifySummary &summary() {
    static VerifySummary value{"AI trigger condition eval"};
    return value;
}

inline constexpr std::uint32_t sites[]{
    0x29ab30u, 0x29ab36u, 0x29ab40u, 0x29ab4du, 0x29ab5bu, 0x29ab72u, 0x29ab82u,
    0x29ab86u, 0x29ab8au, 0x29ab90u, 0x29ab9au, 0x29ab9eu, 0x29aba3u, 0x29aba6u,
    0x29abb0u, 0x29abcfu, 0x29abfbu, 0x29ac00u, 0x29ac05u, 0x29ac0bu, 0x29ac0fu,
    0x29ac13u, 0x29ac1eu, 0x29ac23u, 0x29ac2au, 0x29ac33u, 0x29ac4du, 0x29ac53u,
};
static_assert(std::size(sites) == unsigned(Access::count));

inline std::uint32_t sextend16(std::uint32_t raw) {
    return std::uint32_t(std::int32_t(std::int16_t(raw & 0xffffu)));
}

template<class State, class EvalProp, class Route>
struct Adapter : Port<State> {
    EvalProp &eval_prop;
    Route &route_child;

    Adapter(State &state, std::uint32_t *cursor, Trace<State> *trace, EvalProp &prop_in, Route &route_in)
        : Port<State>(state, cursor, trace, {}), eval_prop(prop_in), route_child(route_in) {}

    std::uint32_t instruction(Access access, std::uint32_t) const { return sites[unsigned(access)]; }

    void loaded(Access access, std::uint32_t, std::uint32_t value) {
        auto &gp = this->gp;
        using enum Access;
        switch (access) {
        case scenario_ptr_load:
        case trigger_conds_ptr_load:
        case prop_handle_arg_load:
        case trigger_cond_cnt_loop_load:
        case latched_bits_set_ptr_load:
        case latched_bits_set_word_read:
            gp[ecx] = value;
            break;
        case scenario_triggers_load:
            gp[edx] = value;
            break;
        case trigger_idx_arg_load:
            gp[ebp] = sextend16(value);
            break;
        case trigger_flags_init_load:
        case trigger_flags_latch_load:
            gp[ecx] = (gp[ecx] & 0xffffff00u) | (value & 0xffu);
            break;
        case latched_bits_check_ptr_load:
            gp[edi] = value;
            break;
        case trigger_cond_cnt_req_load:
            gp[edx] = (gp[edx] & 0xffff0000u) | (value & 0xffffu);
            break;
        case local_matched_inc_load:
        case local_cond_idx_loop_load:
            gp[eax] = value;
            break;
        case local_matched_post_load:
            gp[ecx] = (gp[ecx] & 0xffff0000u) | (value & 0xffffu);
            break;
        default:
            break;
        }
    }

    void stored(Access, std::uint32_t, std::uint32_t) {}

    std::uint32_t local(std::uint32_t offset) const { return this->gp[esp] + offset; }
    std::uint32_t sextend_trigger_idx(std::uint32_t) const { return this->gp[ebp]; }

    void open_frame_and_save_ebp() {
        this->gp[esp] = this->flags.minus(this->gp[esp], logic::frame_size, 4);
        this->push(0x29ab3fu, this->gp[ebp]);
    }

    std::uint32_t save_esi_and_scale_trigger(std::uint32_t trig_idx) {
        auto &gp = this->gp;
        this->push(0x29ab45u, gp[esi]);
        gp[esi] = trig_idx + trig_idx * 2u;
        gp[esi] = this->flags.shift(gp[esi], 4u, 4);
        return gp[esi];
    }

    std::uint32_t add_trigger_base_zero_eax_and_save_edi(std::uint32_t off, std::uint32_t base, std::uint32_t fl) {
        auto &gp = this->gp;
        gp[esi] = this->flags.plus(off, base, 4);
        gp[eax] = this->flags.logic(0u, 4);
        this->flags.logic((fl & 0xffu) & logic::trigger_latch_once_bit, 1);
        this->push(0x29ab58u, gp[edi]);
        return gp[esi];
    }

    bool trigger_is_latch_once() const { return !this->flags.zf; }

    std::uint32_t latch_check_word_addr(std::uint32_t bits, std::uint32_t trig_idx) {
        auto &gp = this->gp;
        gp[ecx] = trig_idx;
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[edx] = 1u;
        gp[edx] = this->flags.shift(gp[edx], gp[ecx] & 0xffu, 4);
        gp[ecx] = trig_idx;
        gp[ecx] = this->flags.right(gp[ecx], 5u, 4, true);
        return bits + gp[ecx] * 4u;
    }

    bool trigger_already_latched(std::uint32_t word) {
        this->flags.logic(word & this->gp[edx], 4);
        if (!this->flags.zf) {
            this->reached(Branch::latch_check_already_set);
            return true;
        }
        this->reached(Branch::latch_check_not_set);
        return false;
    }

    void finish_already_latched_true() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x29ab77u);
        gp[esi] = this->pop(0x29ab78u);
        gp[eax] = (gp[eax] & 0xffffff00u) | 1u;
        gp[ebp] = this->pop(0x29ab7bu);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x29ab7fu, 8u);
        this->publish(0x29ab7fu);
    }

    void compare_rule_zero(std::uint32_t rule) {
        this->flags.minus(rule & 0xffffu, this->gp[eax] & 0xffffu, 2);
    }

    bool rule_is_any() {
        if (this->flags.zf) {
            this->reached(Branch::rule_any);
            return true;
        }
        this->reached(Branch::rule_all);
        return false;
    }

    void compare_cond_cnt_zero(std::uint32_t cnt) {
        this->flags.minus(cnt, this->gp[eax], 4);
    }

    bool cond_cnt_positive() {
        if (this->flags.zf || (this->flags.sf != this->flags.of)) {
            this->reached(Branch::cond_count_nonpositive);
            return false;
        }
        return true;
    }

    std::uint32_t compute_cond_ptr_and_cmp_clump(std::uint32_t idx, std::uint32_t conds) {
        auto &gp = this->gp;
        gp[eax] = this->flags.product(idx, logic::condition_stride);
        gp[eax] = this->flags.plus(gp[eax], conds, 4);
        this->flags.minus(gp[ebx], logic::invalid_handle, 4);
        gp[edi] = gp[eax];
        return gp[edi];
    }

    bool has_clump_handle() const { return !this->flags.zf; }

    bool call_clump_cond_eval(std::uint32_t cond) {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x1cu;
        this->push(0x29abc3u, gp[eax]);
        this->push(0x29abc4u, gp[ebx]);
        this->push(0x29abc5u, cond);
        this->call_routed(route_child, 0x29abc6u, 0x29abcbu, 0x29afd0u);
        this->flags.logic(gp[eax] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::clump_cond_matched);
            return true;
        }
        this->reached(Branch::clump_cond_unmatched);
        return false;
    }

    bool has_prop_handle(std::uint32_t prop_h) {
        this->flags.minus(prop_h, logic::invalid_handle, 4);
        return !this->flags.zf;
    }

    bool call_prop_cond_eval() {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x1cu;
        this->call(0x29abdcu, 0x29abe1u, 0x29ac70u, eval_prop);
        this->flags.logic(gp[eax] & 0xffu, 1);
        if (!this->flags.zf) {
            this->reached(Branch::prop_cond_matched);
            return true;
        }
        this->reached(Branch::prop_cond_unmatched);
        return false;
    }

    bool clump_handle_is_invalid() {
        this->flags.minus(this->gp[ebx], logic::invalid_handle, 4);
        if (!this->flags.zf) {
            this->reached(Branch::prop_invalid_clump_valid_skip);
            return false;
        }
        return true;
    }

    bool call_fallback_cond_eval() {
        auto &gp = this->gp;
        gp[eax] = gp[esp] + 0x1cu;
        gp[ecx] = this->flags.logic(gp[ecx] | gp[ebx], 4);
        this->call(0x29abf2u, 0x29abf7u, 0x29ac70u, eval_prop);
        this->flags.logic(gp[eax] & 0xffu, 1);
        if (this->flags.zf) {
            this->reached(Branch::fallback_cond_unmatched);
            return false;
        }
        this->reached(Branch::fallback_cond_matched);
        return true;
    }

    std::uint32_t inc_matched(std::uint32_t cur) {
        this->gp[eax] = this->flags.increment(cur, 4, false);
        return this->gp[eax];
    }

    void compare_matched_req(std::uint32_t next_m, std::uint32_t req_m) {
        this->flags.minus(next_m & 0xffffu, req_m & 0xffffu, 2);
    }

    bool matched_reached_req_early() {
        if (this->flags.sf == this->flags.of) {
            this->reached(Branch::threshold_met_early);
            return true;
        }
        this->reached(Branch::matched_need_more);
        return false;
    }

    std::uint32_t inc_cond_idx(std::uint32_t prev) {
        this->gp[eax] = this->flags.increment(prev, 4, false);
        return this->gp[eax];
    }

    std::uint32_t sextend_idx_and_cmp_cnt(std::uint32_t next_idx, std::uint32_t cnt) {
        this->gp[eax] = sextend16(next_idx);
        this->flags.minus(this->gp[eax], cnt, 4);
        return this->gp[eax];
    }

    bool cond_loop_continue() const { return this->flags.sf != this->flags.of; }

    bool post_loop_met(std::uint32_t final_m, std::uint32_t final_req) {
        this->flags.minus(final_m & 0xffffu, final_req & 0xffffu, 2);
        if (this->flags.sf != this->flags.of) {
            this->reached(Branch::post_loop_unmet_false);
            return false;
        }
        this->reached(Branch::post_loop_met_true);
        return true;
    }

    bool should_latch_trigger(std::uint32_t fl) {
        auto &gp = this->gp;
        gp[eax] = (gp[eax] & 0xffffff00u) | logic::trigger_latch_once_bit;
        this->flags.logic((gp[eax] & 0xffu) & (fl & 0xffu), 1);
        if (this->flags.zf) {
            this->reached(Branch::met_not_latchable_true);
            return false;
        }
        this->reached(Branch::met_latch_bit_true);
        return true;
    }

    std::uint32_t latch_set_word_addr(std::uint32_t bits, std::uint32_t trig_idx) {
        auto &gp = this->gp;
        gp[edx] = trig_idx;
        gp[edx] = this->flags.right(gp[edx], 5u, 4, true);
        gp[edx] = bits + gp[edx] * 4u;
        gp[ecx] = trig_idx;
        gp[ecx] = this->flags.logic(gp[ecx] & 0x1fu, 4);
        gp[esi] = 1u;
        gp[esi] = this->flags.shift(gp[esi], gp[ecx] & 0xffu, 4);
        return gp[edx];
    }

    std::uint32_t pop_edi_or_bit_pop_esi(std::uint32_t old_w) {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x29ac4fu);
        gp[ecx] = this->flags.logic(old_w | gp[esi], 4);
        gp[esi] = this->pop(0x29ac52u);
        return gp[ecx];
    }

    void finish_latched_true() {
        auto &gp = this->gp;
        gp[ebp] = this->pop(0x29ac55u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x29ac59u, 8u);
        this->publish(0x29ac59u);
    }

    void finish_unmet_false() {
        this->gp[eax] = (this->gp[eax] & 0xffffff00u) | this->flags.logic(0u, 1);
        finish_common();
    }

    void finish_common() {
        auto &gp = this->gp;
        gp[edi] = this->pop(0x29ac5eu);
        gp[esi] = this->pop(0x29ac5fu);
        gp[ebp] = this->pop(0x29ac60u);
        gp[esp] = this->flags.plus(gp[esp], logic::frame_size, 4);
        this->ret(0x29ac64u, 8u);
        this->publish(0x29ac64u);
    }

    void run() {
        Memory<Adapter> memory{*this};
        logic::eval_trigger_conditions(memory, *this);
    }
};

template<class State, class Reference, class EvalProp, class Route>
bool bridge(State &s, Reference reference, EvalProp eval_prop, Route route_child) {
    return run_owner(s, 0x29ab30u, 0x29ac64u, reference_mode(), verify_mode(), coverage(), summary(),
        reference, [&](State &v, std::uint32_t *cursor, Trace<State> *trace) {
            return Adapter<State, EvalProp, Route>{v, cursor, trace, eval_prop, route_child};
        });
}

} // namespace halo2::native_ai_trigger_condition_eval_detail
