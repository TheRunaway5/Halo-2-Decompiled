#pragma once
// Pure native domain logic for scenario atmospheric fog palette lookup (1343B0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_campaign_environment_lookup_fog_palette {

inline constexpr std::uint32_t kScenarioPtrAddr = 0x4ecc20u;

struct ScenarioFogPaletteBlock {
    std::uint8_t pad_00[0x348u];
    std::uint32_t palette_count;
    std::uint32_t palette_data;
};
static_assert(offsetof(ScenarioFogPaletteBlock, palette_count) == 0x348u);
static_assert(offsetof(ScenarioFogPaletteBlock, palette_data) == 0x34cu);

namespace campaign_environment_lookup_fog_palette {

enum class Access : unsigned {
    scenario_ptr_r,
    palette_count_r,
    palette_data_r,
};

enum class Outcome : unsigned {
    null_scenario,
    out_of_range,
    resolved_entry,
};

template<class Memory, class Adapter>
Outcome run(Memory &memory, Adapter &adapter) {
    const std::uint32_t scen = memory.load32(Access::scenario_ptr_r, kScenarioPtrAddr);
    if (adapter.clear_result_and_check_null(scen)) {
        adapter.finish();
        return Outcome::null_scenario;
    }
    if (adapter.index_is_negative()) {
        adapter.finish();
        return Outcome::out_of_range;
    }
    const std::uint32_t count = memory.load32(Access::palette_count_r, scen + offsetof(ScenarioFogPaletteBlock, palette_count));
    if (adapter.index_ge_count(count)) {
        adapter.finish();
        return Outcome::out_of_range;
    }
    const std::uint32_t data = memory.load32(Access::palette_data_r, scen + offsetof(ScenarioFogPaletteBlock, palette_data));
    adapter.compute_entry_ptr(data);
    adapter.finish();
    return Outcome::resolved_entry;
}

} // namespace campaign_environment_lookup_fog_palette
} // namespace halo2::native_campaign_environment_lookup_fog_palette
