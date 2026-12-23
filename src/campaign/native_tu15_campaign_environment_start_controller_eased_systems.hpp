#pragma once
// Pure native domain logic for starting cosine-eased environment controller transition (137C60).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_environment_start_controller_eased {

inline constexpr std::uint32_t kEnvControllersPtrAddr = 0x4f3010u;
inline constexpr std::uint32_t kScenarioPtrAddr = 0x4ecc20u;
inline constexpr std::uint32_t kScenarioControllerStride = 0x18u;
inline constexpr std::uint32_t kStartLinearTarget = 0x137bf0u;

namespace campaign_environment_start_controller_eased {

enum class Access : unsigned {
    arg_dur_r,
    arg_idx_w,
    bank_ptr_r,
    scenario_ptr_r,
    ctrl_count_r,
    ctrl_entries_r,
    entry_id_r,
    miss_flags_r,
    miss_flags_w,
    miss_ret_idx_r,
    bank_last_id_w,
    hit_flags_rmw_r,
    hit_flags_rmw_w,
    hit_ret_idx_r,
};

enum class Outcome : unsigned {
    linear_start_failed,
    early_guard_or_empty,
    search_exhausted,
    marked_eased,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.enter();
    const std::uint32_t dur = memory.load32(Access::arg_dur_r, adapter.esp_off(8u));
    const std::uint32_t idx = adapter.call_start_linear(dur);
    const bool failed = adapter.is_neg_one32(idx);
    memory.store32(Access::arg_idx_w, adapter.esp_off(8u), idx);
    if (failed) {
        adapter.finish_failed();
        return Outcome::linear_start_failed;
    }
    adapter.push_ebp();
    const std::uint32_t bank = memory.load32(Access::bank_ptr_r, kEnvControllersPtrAddr);
    bool fell_to_rmw = false;
    bool matched_entry = false;
    std::uint32_t target_ctrl = 0u;
    if (adapter.clear_eax_and_is_null(bank)) {
        fell_to_rmw = true;
    } else {
        const std::uint32_t scen = memory.load32(Access::scenario_ptr_r, kScenarioPtrAddr);
        if (adapter.is_zero32(scen) || adapter.target_id_is_zero()) {
            fell_to_rmw = true;
        } else {
            adapter.push_edi();
            const std::uint32_t count = memory.load32(Access::ctrl_count_r, scen + 0x3c0u);
            if (!adapter.init_loop_and_has_entries(count)) {
                adapter.pop_edi_for_rmw();
                fell_to_rmw = true;
            } else {
                adapter.push_esi();
                std::uint32_t cursor = memory.load32(Access::ctrl_entries_r, scen + 0x3c4u);
                std::uint32_t i = 0u;
                bool found = false;
                for (;;) {
                    const std::uint32_t entry_id = memory.load32(Access::entry_id_r, cursor);
                    if (!adapter.is_zero32(entry_id) && adapter.matches_target(entry_id)) {
                        found = true;
                        break;
                    }
                    if (!adapter.advance_loop(i, cursor, count)) break;
                }
                if (!found) {
                    const std::uint8_t fl = memory.load8(Access::miss_flags_r, target_ctrl + 0x1cu);
                    const std::uint8_t updated = adapter.pop_esi_edi_set_bit1_pop_ebp(fl);
                    memory.store8(Access::miss_flags_w, target_ctrl + 0x1cu, updated);
                    memory.load32(Access::miss_ret_idx_r, adapter.esp_off(8u));
                    adapter.finish_exhausted();
                    return Outcome::search_exhausted;
                }
                const bool neg_one = adapter.is_neg_one32(i);
                memory.store32(Access::bank_last_id_w, bank, adapter.target_id());
                if (!neg_one) {
                    target_ctrl = adapter.compute_ctrl_ptr(bank, i);
                    matched_entry = true;
                }
                adapter.pop_esi_edi_for_rmw();
                fell_to_rmw = true;
            }
        }
    }
    (void)fell_to_rmw;
    const std::uint8_t old_fl = memory.load8(Access::hit_flags_rmw_r, target_ctrl + 0x1cu);
    const std::uint8_t new_fl = adapter.or_bit1_rmw(old_fl);
    memory.store8(Access::hit_flags_rmw_w, target_ctrl + 0x1cu, new_fl);
    memory.load32(Access::hit_ret_idx_r, adapter.esp_off(0xcu));
    adapter.finish_after_rmw();
    return matched_entry ? Outcome::marked_eased : Outcome::early_guard_or_empty;
}

} // namespace campaign_environment_start_controller_eased
} // namespace halo2::native_campaign_environment_start_controller_eased
