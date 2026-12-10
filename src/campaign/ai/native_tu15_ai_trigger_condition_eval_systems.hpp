#pragma once
// Native TU1.5 AI trigger condition evaluator (29AB30).
// Pure systems logic: checks if a latch-once AI trigger (scenario+0x24C, stride
// 0x30) is already latched in the bitset at 0x510FAC; otherwise evaluates its
// condition list (stride 0x38) against clump (29AFD0) and/or prop (29AC70),
// enforces ANY (rule==0) vs ALL (rule!=0) match counts, and latches the trigger
// bit when satisfied.
#include <cstddef>
#include <cstdint>

namespace halo2::native_ai_trigger_condition_eval {

inline constexpr std::uint32_t scenario_ptr = 0x4ecc20u;
inline constexpr std::uint32_t trigger_latched_bits_ptr = 0x510facu;

inline constexpr std::uint32_t frame_size = 0x0cu;
inline constexpr std::uint32_t trigger_stride = 0x30u;
inline constexpr std::uint32_t condition_stride = 0x38u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;
inline constexpr std::uint8_t trigger_latch_once_bit = 0x01u;

struct ScenarioHeader {
    std::byte pad0[0x24c];
    std::uint32_t ai_triggers;
};
static_assert(offsetof(ScenarioHeader, ai_triggers) == 0x24cu);

struct TriggerRecord {
    std::byte pad0[0x20];
    std::uint8_t flags;
    std::byte pad21[0x03];
    std::uint16_t rule_type;
    std::byte pad26[0x02];
    std::int32_t condition_count;
    std::uint32_t conditions_ptr;
};
static_assert(offsetof(TriggerRecord, flags) == 0x20u);
static_assert(offsetof(TriggerRecord, rule_type) == 0x24u);
static_assert(offsetof(TriggerRecord, condition_count) == 0x28u);
static_assert(offsetof(TriggerRecord, conditions_ptr) == 0x2cu);
static_assert(sizeof(TriggerRecord) == trigger_stride);

enum class Access : unsigned {
    scenario_ptr_load,
    scenario_triggers_load,
    trigger_idx_arg_load,
    trigger_flags_init_load,
    latched_bits_check_ptr_load,
    latched_bits_check_word_load,
    trigger_rule_type_load,
    local_matched_init_store,
    local_flag_init_store,
    local_req_any_store,
    trigger_cond_cnt_req_load,
    local_req_all_store,
    trigger_cond_cnt_init_load,
    local_cond_idx_init_store,
    trigger_conds_ptr_load,
    prop_handle_arg_load,
    local_matched_inc_load,
    local_req_inc_cmp_load,
    local_matched_inc_store,
    local_cond_idx_loop_load,
    trigger_cond_cnt_loop_load,
    local_cond_idx_loop_store,
    local_matched_post_load,
    local_req_post_load,
    trigger_flags_latch_load,
    latched_bits_set_ptr_load,
    latched_bits_set_word_read,
    latched_bits_set_word_write,
    count,
};

template<class Memory, class Frame>
void eval_trigger_conditions(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t scen = memory.load32(scenario_ptr_load, scenario_ptr);
    const std::uint32_t triggers = memory.load32(scenario_triggers_load, scen + offsetof(ScenarioHeader, ai_triggers));
    frame.open_frame_and_save_ebp();
    const std::uint32_t trig_idx = frame.sextend_trigger_idx(
        memory.load16(trigger_idx_arg_load, frame.local(0x14u)));
    const std::uint32_t trig_off = frame.save_esi_and_scale_trigger(trig_idx);
    const std::uint32_t trig_fl = memory.load8(
        trigger_flags_init_load, trig_off + triggers + offsetof(TriggerRecord, flags));
    const std::uint32_t trig = frame.add_trigger_base_zero_eax_and_save_edi(trig_off, triggers, trig_fl);

    if (frame.trigger_is_latch_once()) {
        const std::uint32_t bits = memory.load32(latched_bits_check_ptr_load, trigger_latched_bits_ptr);
        const std::uint32_t word = memory.load32(
            latched_bits_check_word_load, frame.latch_check_word_addr(bits, trig_idx));
        if (frame.trigger_already_latched(word)) {
            frame.finish_already_latched_true();
            return;
        }
    }

    const std::uint32_t rule = memory.load16(trigger_rule_type_load, trig + offsetof(TriggerRecord, rule_type));
    frame.compare_rule_zero(rule);
    memory.store32(local_matched_init_store, frame.local(0x0cu), 0u);
    memory.store8(local_flag_init_store, frame.local(0x1cu), 0u);
    if (frame.rule_is_any()) {
        memory.store32(local_req_any_store, frame.local(0x10u), 1u);
    } else {
        const std::uint32_t req = memory.load16(
            trigger_cond_cnt_req_load, trig + offsetof(TriggerRecord, condition_count));
        memory.store16(local_req_all_store, frame.local(0x10u), req);
    }

    const std::uint32_t cnt_init = memory.load32(
        trigger_cond_cnt_init_load, trig + offsetof(TriggerRecord, condition_count));
    frame.compare_cond_cnt_zero(cnt_init);
    memory.store32(local_cond_idx_init_store, frame.local(0x14u), 0u);

    bool met = false;
    if (frame.cond_cnt_positive()) {
        std::uint32_t idx = 0u;
        for (;;) {
            const std::uint32_t conds = memory.load32(
                trigger_conds_ptr_load, trig + offsetof(TriggerRecord, conditions_ptr));
            const std::uint32_t cond = frame.compute_cond_ptr_and_cmp_clump(idx, conds);
            bool cond_hit = false;
            if (frame.has_clump_handle()) {
                cond_hit = frame.call_clump_cond_eval(cond);
            }
            if (!cond_hit) {
                const std::uint32_t prop_h = memory.load32(prop_handle_arg_load, frame.local(0x20u));
                if (frame.has_prop_handle(prop_h)) {
                    cond_hit = frame.call_prop_cond_eval();
                } else if (frame.clump_handle_is_invalid()) {
                    cond_hit = frame.call_fallback_cond_eval();
                }
            }

            if (cond_hit) {
                const std::uint32_t cur_m = memory.load32(local_matched_inc_load, frame.local(0x0cu));
                const std::uint32_t next_m = frame.inc_matched(cur_m);
                const std::uint32_t req_m = memory.load16(local_req_inc_cmp_load, frame.local(0x10u));
                frame.compare_matched_req(next_m, req_m);
                memory.store32(local_matched_inc_store, frame.local(0x0cu), next_m);
                if (frame.matched_reached_req_early()) {
                    met = true;
                    break;
                }
            }

            const std::uint32_t prev_idx = memory.load32(local_cond_idx_loop_load, frame.local(0x14u));
            const std::uint32_t cur_cnt = memory.load32(
                trigger_cond_cnt_loop_load, trig + offsetof(TriggerRecord, condition_count));
            const std::uint32_t next_idx = frame.inc_cond_idx(prev_idx);
            memory.store32(local_cond_idx_loop_store, frame.local(0x14u), next_idx);
            idx = frame.sextend_idx_and_cmp_cnt(next_idx, cur_cnt);
            if (!frame.cond_loop_continue()) break;
        }
    }

    if (!met) {
        const std::uint32_t final_m = memory.load16(local_matched_post_load, frame.local(0x0cu));
        const std::uint32_t final_req = memory.load16(local_req_post_load, frame.local(0x10u));
        if (!frame.post_loop_met(final_m, final_req)) {
            frame.finish_unmet_false();
            return;
        }
    }

    const std::uint32_t fl_latch = memory.load8(trigger_flags_latch_load, trig + offsetof(TriggerRecord, flags));
    if (!frame.should_latch_trigger(fl_latch)) {
        frame.finish_common();
        return;
    }

    const std::uint32_t bits_set = memory.load32(latched_bits_set_ptr_load, trigger_latched_bits_ptr);
    const std::uint32_t word_addr = frame.latch_set_word_addr(bits_set, trig_idx);
    const std::uint32_t old_w = memory.load32(latched_bits_set_word_read, word_addr);
    const std::uint32_t new_w = frame.pop_edi_or_bit_pop_esi(old_w);
    memory.store32(latched_bits_set_word_write, word_addr, new_w);
    frame.finish_latched_true();
}

} // namespace halo2::native_ai_trigger_condition_eval
