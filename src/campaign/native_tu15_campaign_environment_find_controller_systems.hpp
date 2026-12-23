#pragma once
// Pure native domain logic for scenario weather/fog controller lookup by string ID (137800).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_environment_find_controller {

inline constexpr std::uint32_t kEnvControllersPtrAddr = 0x4f3010u;
inline constexpr std::uint32_t kScenarioPtrAddr = 0x4ecc20u;
inline constexpr std::uint32_t kScenarioControllerStride = 0x18u;

struct ScenarioControllerBlock {
    std::uint8_t pad_00[0x3c0u];
    std::uint32_t count;
    std::uint32_t entries_ptr;
};
static_assert(offsetof(ScenarioControllerBlock, count) == 0x3c0u);
static_assert(offsetof(ScenarioControllerBlock, entries_ptr) == 0x3c4u);

namespace campaign_environment_find_controller {

enum class Access : unsigned {
    bank_ptr_r,
    scenario_ptr_r,
    ctrl_count_r,
    ctrl_entries_r,
    entry_id_r,
    out_idx_not_found_w,
    bank_last_id_w,
    out_idx_found_w,
};

enum class Outcome : unsigned {
    not_found_no_out,
    not_found_with_out,
    found_no_out,
    found_with_out,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    adapter.push_ebp();
    const std::uint32_t bank = memory.load32(Access::bank_ptr_r, kEnvControllersPtrAddr);
    const bool bank_null = adapter.test_bank_and_push_esi_edi(bank);
    if (!bank_null) {
        const std::uint32_t scen = memory.load32(Access::scenario_ptr_r, kScenarioPtrAddr);
        if (!adapter.is_zero32(scen) && !adapter.target_id_is_zero()) {
            const std::uint32_t count = memory.load32(Access::ctrl_count_r, scen + offsetof(ScenarioControllerBlock, count));
            if (adapter.init_loop_and_has_entries(count)) {
                std::uint32_t cursor = memory.load32(Access::ctrl_entries_r, scen + offsetof(ScenarioControllerBlock, entries_ptr));
                std::uint32_t idx = 0u;
                for (;;) {
                    const std::uint32_t entry_id = memory.load32(Access::entry_id_r, cursor);
                    if (!adapter.is_zero32(entry_id) && adapter.matches_target(entry_id)) {
                        const bool is_neg_one = adapter.is_neg_one_idx(idx);
                        memory.store32(Access::bank_last_id_w, bank, adapter.target_id());
                        if (!is_neg_one) {
                            const std::uint32_t out_ptr = adapter.out_index_ptr();
                            const bool has_out = !adapter.is_zero32(out_ptr);
                            if (has_out) {
                                memory.store32(Access::out_idx_found_w, out_ptr, idx);
                            }
                            adapter.finish_found(bank, idx);
                            return has_out ? Outcome::found_with_out : Outcome::found_no_out;
                        }
                        break;
                    }
                    if (!adapter.advance_loop(idx, cursor, count)) break;
                }
            }
        }
    }
    const std::uint32_t out_ptr = adapter.out_index_ptr();
    const bool has_out = !adapter.is_zero32(out_ptr);
    if (has_out) {
        memory.store32(Access::out_idx_not_found_w, out_ptr, 0xffffffffu);
    }
    adapter.finish_not_found();
    return has_out ? Outcome::not_found_with_out : Outcome::not_found_no_out;
}

} // namespace campaign_environment_find_controller
} // namespace halo2::native_campaign_environment_find_controller
