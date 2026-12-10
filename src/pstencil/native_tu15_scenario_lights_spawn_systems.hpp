#pragma once
// Native TU1.5 scenario placement lights initializer (C29F0).
// Iterates scenario light placement entries ([0x4ECC20]+0xE8 count, +0xEC array
// stride 0x6C), resolves each entry's palette index against the scenario light
// palette (+0xF0 count, +0xF4 array stride 0x28), and spawns valid lights via
// direct 0xC2550 (RET 0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_scenario_lights_spawn {

inline constexpr std::uint32_t scenario_global = 0x4ecc20u;
inline constexpr std::uint32_t light_placement_stride = 0x6cu;
inline constexpr std::uint32_t light_palette_stride = 0x28u;
inline constexpr std::uint32_t invalid_datum = 0xffffffffu;
inline constexpr std::uint32_t flag_mode_a = 5u;
inline constexpr std::uint32_t flag_mode_b = 4u;
inline constexpr std::uint32_t light_spawn_target = 0xc2550u;

struct ScenarioLightsBlocksLayout {
    std::byte pad_00[0xe8];
    std::uint32_t placement_count; // +0xe8
    std::uint32_t placement_data;  // +0xec
    std::uint32_t palette_count;   // +0xf0
    std::uint32_t palette_data;    // +0xf4
};
static_assert(offsetof(ScenarioLightsBlocksLayout, placement_count) == 0xe8u);
static_assert(offsetof(ScenarioLightsBlocksLayout, placement_data) == 0xecu);
static_assert(offsetof(ScenarioLightsBlocksLayout, palette_count) == 0xf0u);
static_assert(offsetof(ScenarioLightsBlocksLayout, palette_data) == 0xf4u);

struct LightPlacementEntryLayout {
    std::int16_t palette_index; // +0x00
    std::byte pad_02[0x6a];
};
static_assert(offsetof(LightPlacementEntryLayout, palette_index) == 0x0u);
static_assert(sizeof(LightPlacementEntryLayout) == light_placement_stride);

struct LightPaletteEntryLayout {
    std::byte pad_00[0x4];
    std::uint32_t light_tag_datum; // +0x04
    std::byte pad_08[0x20];
};
static_assert(offsetof(LightPaletteEntryLayout, light_tag_datum) == 0x4u);
static_assert(sizeof(LightPaletteEntryLayout) == light_palette_stride);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct scenario_lights_spawn {
    enum class Access : unsigned {
        scenario_ptr_init,
        local_flag_zero,
        local_flag_one,
        placement_count_init,
        placement_data_ptr,
        placement_palette_idx,
        palette_count_read,
        palette_data_ptr,
        palette_tag_datum,
        local_flag_reload,
        scenario_ptr_reload,
        placement_count_reload,
    };

    enum class Outcome : unsigned {
        empty_placements,
        processed_placements,
    };

    struct Kept {
        std::uint32_t count_addr;
        std::uint32_t palette_data;
        std::uint32_t index;
        std::uint32_t byte_offset;
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t mode_arg) {
        using enum Access;

        frame.push_local_ecx();
        const bool is_mode_a = frame.cmp_mode_a(mode_arg);
        std::uint32_t scenario = memory.load32(scenario_ptr_init, scenario_global);
        if (is_mode_a) {
            frame.mark_mode_a();
            memory.store8(local_flag_one, frame.esp_offset(0u), 1u);
        } else {
            const bool is_mode_b = frame.cmp_mode_b(mode_arg);
            memory.store8(local_flag_zero, frame.esp_offset(0u), 0u);
            if (is_mode_b) {
                frame.mark_mode_b();
                memory.store8(local_flag_one, frame.esp_offset(0u), 1u);
            } else {
                frame.mark_mode_other();
            }
        }

        const std::uint32_t count_addr = at(scenario, offsetof(ScenarioLightsBlocksLayout, placement_count));
        const std::uint32_t initial_count = memory.load32(placement_count_init, count_addr);
        if (!frame.save_loop_regs_and_check_positive(count_addr, initial_count)) {
            frame.close_empty();
            return Outcome::empty_placements;
        }

        Kept kept{count_addr, 0u, 0u, 0u};
        frame.push_ebp_edi_zero();

        for (;;) {
            const std::uint32_t placements = memory.load32(
                placement_data_ptr, at(scenario, offsetof(ScenarioLightsBlocksLayout, placement_data)));
            const std::uint32_t pal_idx = widen16(memory.load16(
                placement_palette_idx, at(placements + kept.byte_offset, offsetof(LightPlacementEntryLayout, palette_index))));
            const std::uint32_t light_ptr = frame.add_placement_ptr(placements, kept.byte_offset);

            bool should_spawn = true;
            if (frame.is_invalid_datum(pal_idx)) {
                frame.mark_skip_palette_none();
                should_spawn = false;
            } else if (frame.is_negative(pal_idx)) {
                frame.mark_skip_palette_neg();
                should_spawn = false;
            } else {
                const std::uint32_t pal_cnt = memory.load32(
                    palette_count_read, at(scenario, offsetof(ScenarioLightsBlocksLayout, palette_count)));
                if (frame.is_ge_signed(pal_idx, pal_cnt)) {
                    frame.mark_skip_palette_oob();
                    should_spawn = false;
                }
            }

            if (should_spawn) {
                kept.palette_data = memory.load32(
                    palette_data_ptr, at(scenario, offsetof(ScenarioLightsBlocksLayout, palette_data)));
                const std::uint32_t pal_entry = frame.compute_palette_entry(kept.palette_data, pal_idx);
                const std::uint32_t tag_datum = memory.load32(
                    palette_tag_datum, at(pal_entry, offsetof(LightPaletteEntryLayout, light_tag_datum)));
                if (frame.is_invalid_datum(tag_datum)) {
                    frame.mark_skip_tag_none();
                } else {
                    frame.mark_spawned_light();
                    frame.push_light_ptr(light_ptr);
                    const std::uint32_t flag_word = memory.load32(local_flag_reload, frame.esp_offset(0x14u));
                    frame.call_light_spawn(flag_word, kept);
                    scenario = memory.load32(scenario_ptr_reload, scenario_global);
                }
            }

            const std::uint32_t cur_count = memory.load32(placement_count_reload, kept.count_addr);
            if (!frame.advance_and_more(cur_count, kept)) break;
        }

        frame.close_processed();
        return Outcome::processed_placements;
    }
};

} // namespace halo2::native_scenario_lights_spawn
