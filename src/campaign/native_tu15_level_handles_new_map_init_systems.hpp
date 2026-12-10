#pragma once
// Native TU1.5 level-handles new-map initialization driver (1A59D0).
// Marks and resets both level-handle datum tables (0x4FAFBC and 0x4FAFB8 via
// 16E600), scans co-op flags (1A5960), populates filtered scenario handles
// (1A5F10), and populates campaign level handles (1A6020).
#include <cstddef>
#include <cstdint>

namespace halo2::native_level_handles_new_map_init {

inline constexpr std::uint32_t kCampaignTablePtrAddr = 0x4fafb8u;
inline constexpr std::uint32_t kScenarioTablePtrAddr = 0x4fafbcu;

inline constexpr std::uint32_t kResetDatumTableTarget = 0x16e600u;
inline constexpr std::uint32_t kScanCoopFlagsTarget = 0x1a5960u;
inline constexpr std::uint32_t kPopulateFilteredTarget = 0x1a5f10u;
inline constexpr std::uint32_t kPopulateCampaignTarget = 0x1a6020u;

struct DatumTableHeader {
    std::byte pad0[0x29];
    std::uint8_t valid;
};
static_assert(offsetof(DatumTableHeader, valid) == 0x29u);

struct level_handles_new_map_init {
    enum class Access : unsigned {
        scenario_table_reset_read,
        scenario_table_valid_write,
        campaign_table_reset_read,
        campaign_table_valid_write,
        scenario_table_pop_read,
        campaign_table_pop_read,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Abi>
    static Outcome run(Memory &memory, Abi &abi) {
        abi.push_esi();
        const std::uint32_t tbl_s0 = memory.load32(Access::scenario_table_reset_read, kScenarioTablePtrAddr);
        memory.store8(Access::scenario_table_valid_write, tbl_s0 + offsetof(DatumTableHeader, valid), 1u);
        abi.call_reset_scenario_table(kResetDatumTableTarget);

        const std::uint32_t tbl_c0 = memory.load32(Access::campaign_table_reset_read, kCampaignTablePtrAddr);
        memory.store8(Access::campaign_table_valid_write, tbl_c0 + offsetof(DatumTableHeader, valid), 1u);
        abi.call_reset_campaign_table(kResetDatumTableTarget);

        abi.call_scan_coop_flags(kScanCoopFlagsTarget);

        const std::uint32_t tbl_s1 = memory.load32(Access::scenario_table_pop_read, kScenarioTablePtrAddr);
        abi.call_populate_filtered(tbl_s1, 1u, kPopulateFilteredTarget);

        const std::uint32_t tbl_c1 = memory.load32(Access::campaign_table_pop_read, kCampaignTablePtrAddr);
        abi.call_populate_campaign(tbl_c1, kPopulateCampaignTarget);

        abi.finish();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_level_handles_new_map_init
