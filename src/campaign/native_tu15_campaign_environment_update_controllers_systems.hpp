#pragma once
// Pure native domain logic for ticking all campaign environment controllers (1378E0).
#include <cstdint>

namespace halo2::native_campaign_environment_update_controllers {

inline constexpr std::uint32_t kEnvControllersPtrAddr = 0x4f3010u;
inline constexpr std::uint32_t kScenarioPtrAddr = 0x4ecc20u;
inline constexpr std::uint32_t kGameTimeGlobalsPtrAddr = 0x51df54u;
inline constexpr std::uint32_t kOneFloatAddr = 0x46a0d0u;
inline constexpr std::uint32_t kCosineEaseTarget = 0x137730u;

namespace campaign_environment_update_controllers {

enum class Access : unsigned {
    bank_ptr_r,
    scenario_ptr_r,
    ctrl_count_init_r,
    time_globals_ptr_r,
    time_init_flag_r,
    time_ticks_r,
    time_tick_len_r,
    one_const_r,
    p1_entries_r,
    p1_flags_r,
    p1_end_time_cmp_r,
    p1_start_time_cmp_r,
    p1_end_time_sub_r,
    p1_start_time_sub1_r,
    p1_start_time_sub2_r,
    p1_target_val_r,
    p1_start_val_r,
    p1_cur_time_w,
    p1_cur_val_w,
    p1_func_ptr_r,
    p1_func_type_r,
    p1_flags_w,
    p1_count_r,
    p1_bank_reload_r,
    p2_count_init_r,
    p2_idx_init_w,
    p2_dt_r,
    p2_flags_r,
    p2_entries_r,
    p2_parent_idx_r,
    p2_parent_idx_reload_r,
    p2_parent_in1_r,
    p2_parent_in2_r,
    p2_bank_reload_r,
    p2_parent_val_r,
    p2_accum_r,
    p2_accum_w,
    p2_idx_r,
    p2_count_r,
    p2_idx_w,
};

enum class Outcome : unsigned {
    null_bank,
    null_or_empty_scenario,
    updated_controllers,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.push_ecx();
    const std::uint32_t bank = memory.load32(Access::bank_ptr_r, kEnvControllersPtrAddr);
    if (adapter.is_zero32(bank)) {
        adapter.finish_no_bank();
        return Outcome::null_bank;
    }
    adapter.push_ebx();
    const std::uint32_t scen = memory.load32(Access::scenario_ptr_r, kScenarioPtrAddr);
    if (adapter.is_zero32(scen)) {
        adapter.finish_no_scen();
        return Outcome::null_or_empty_scenario;
    }
    const std::uint32_t cnt0 = memory.load32(Access::ctrl_count_init_r, scen + 0x3c0u);
    if (adapter.is_le_zero32(cnt0)) {
        adapter.finish_no_scen();
        return Outcome::null_or_empty_scenario;
    }
    const std::uint32_t tglob = memory.load32(Access::time_globals_ptr_r, kGameTimeGlobalsPtrAddr);
    const bool has_tglob = !adapter.test_tglob_and_zero_xmm3(tglob);
    bool computed_time = false;
    if (has_tglob) {
        const std::uint8_t inited = memory.load8(Access::time_init_flag_r, tglob);
        if (!adapter.is_zero8_cmp(inited)) {
            const std::uint32_t ticks = memory.load32(Access::time_ticks_r, tglob + 8u);
            const std::uint32_t tlen = memory.load32(Access::time_tick_len_r, tglob + 4u);
            adapter.compute_time_xmm5(ticks, tlen);
            computed_time = true;
        }
    }
    if (!computed_time) {
        adapter.set_zero_time_xmm5();
    }

    std::uint32_t live_bank = bank;
    if (adapter.enter_pass1_check(cnt0)) {
        const std::uint32_t one = memory.load32(Access::one_const_r, kOneFloatAddr);
        std::uint32_t ctrl_cursor = adapter.init_pass1(one, bank);
        std::uint32_t i = 0u;
        std::uint32_t desc_off = 0u;
        for (;;) {
            const std::uint32_t entries = memory.load32(Access::p1_entries_r, scen + 0x3c4u);
            const std::uint8_t fl_raw = memory.load8(Access::p1_flags_r, ctrl_cursor + 0xcu);
            const std::uint32_t desc = adapter.add_desc_off(entries, desc_off);
            if (adapter.flag_bit0(fl_raw)) {
                const std::uint32_t end_t = memory.load32(Access::p1_end_time_cmp_r, ctrl_cursor + 4u);
                const std::uint32_t start_t = memory.load32(Access::p1_start_time_cmp_r, ctrl_cursor + 0u);
                if (adapter.end_gt_start_and_init_xmm1(end_t, start_t)) {
                    const std::uint32_t et2 = memory.load32(Access::p1_end_time_sub_r, ctrl_cursor + 4u);
                    const std::uint32_t st1 = memory.load32(Access::p1_start_time_sub1_r, ctrl_cursor + 0u);
                    const std::uint32_t st2 = memory.load32(Access::p1_start_time_sub2_r, ctrl_cursor + 0u);
                    adapter.compute_t_ratio(et2, st1, st2);
                    if (adapter.flag_bit1(fl_raw)) {
                        adapter.call_cosine_ease();
                    } else {
                        adapter.clamp_t_linear();
                    }
                    const std::uint32_t target_v = memory.load32(Access::p1_target_val_r, ctrl_cursor - 8u);
                    const std::uint32_t start_v = memory.load32(Access::p1_start_val_r, ctrl_cursor - 0xcu);
                    adapter.blend_value(target_v, start_v);
                }
                memory.store32(Access::p1_cur_time_w, ctrl_cursor - 4u, adapter.xmm5_bits());
                memory.store32(Access::p1_cur_val_w, ctrl_cursor - 0x10u, adapter.xmm1_bits());
            }
            const std::uint32_t func_ptr = memory.load32(Access::p1_func_ptr_r, desc + 0x10u);
            const std::uint8_t ftype = memory.load8(Access::p1_func_type_r, func_ptr);
            const std::uint8_t new_fl = adapter.update_bit2(fl_raw, ftype);
            memory.store8(Access::p1_flags_w, ctrl_cursor + 0xcu, new_fl);
            const std::uint32_t cnt = memory.load32(Access::p1_count_r, scen + 0x3c0u);
            if (!adapter.advance_pass1(i, ctrl_cursor, desc_off, cnt)) break;
        }
        live_bank = memory.load32(Access::p1_bank_reload_r, kEnvControllersPtrAddr);
    }

    // Pass 2
    std::uint32_t p2_cnt = memory.load32(Access::p2_count_init_r, scen + 0x3c0u);
    const bool run_p2 = adapter.init_pass2_compare(p2_cnt);
    memory.store32(Access::p2_idx_init_w, adapter.esp_off(0x10u), 0u);
    if (run_p2) {
        const std::uint32_t dt = memory.load32(Access::p2_dt_r, adapter.esp_off(0x18u));
        std::uint32_t accum_ptr = adapter.init_pass2_loop(dt, live_bank);
        std::uint32_t desc_off = 0u;
        for (;;) {
            const std::uint8_t fl = memory.load8(Access::p2_flags_r, accum_ptr + 4u);
            const bool active = adapter.test_bit0(fl);
            const std::uint32_t entries = memory.load32(Access::p2_entries_r, scen + 0x3c4u);
            if (active) {
                const std::uint16_t pidx_raw = static_cast<std::uint16_t>(memory.load16(Access::p2_parent_idx_r, entries + desc_off + 0x14u));
                if (adapter.parent_idx_valid(pidx_raw, p2_cnt)) {
                    const std::uint16_t pidx2_raw = static_cast<std::uint16_t>(memory.load16(Access::p2_parent_idx_reload_r, entries + desc_off + 0x14u));
                    const std::uint32_t pdesc = adapter.compute_parent_desc(entries, pidx2_raw);
                    const std::uint16_t pin1 = static_cast<std::uint16_t>(memory.load16(Access::p2_parent_in1_r, pdesc + 0x14u));
                    if (adapter.is_neg_one16(pin1)) {
                        const std::uint16_t pin2 = static_cast<std::uint16_t>(memory.load16(Access::p2_parent_in2_r, pdesc + 0x16u));
                        if (adapter.is_neg_one16(pin2)) {
                            const std::uint32_t b2 = memory.load32(Access::p2_bank_reload_r, kEnvControllersPtrAddr);
                            const std::uint32_t pslot_off = adapter.shift_pidx_5();
                            const std::uint32_t pval = memory.load32(Access::p2_parent_val_r, b2 + pslot_off + 4u);
                            const std::uint32_t cur_acc = memory.load32(Access::p2_accum_r, accum_ptr);
                            const std::uint32_t next_acc = adapter.accum_mul_add(pval, cur_acc);
                            memory.store32(Access::p2_accum_w, accum_ptr, next_acc);
                        }
                    }
                }
            }
            const std::uint32_t cur_i = memory.load32(Access::p2_idx_r, adapter.esp_off(0x10u));
            p2_cnt = memory.load32(Access::p2_count_r, scen + 0x3c0u);
            const std::uint32_t next_i = adapter.advance_pass2(cur_i, accum_ptr, desc_off, p2_cnt);
            memory.store32(Access::p2_idx_w, adapter.esp_off(0x10u), next_i);
            if (!adapter.p2_continues()) break;
        }
    }
    adapter.finish_full();
    return Outcome::updated_controllers;
}

} // namespace campaign_environment_update_controllers
} // namespace halo2::native_campaign_environment_update_controllers
