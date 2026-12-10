#pragma once
// Pure native logic for CTF objective marker table reset (0x0015D750).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_clear_objective_markers {

inline constexpr std::uint32_t kGameGlobalsAddr = 0x4f3218u;
inline constexpr std::uint32_t kScenarioAddr = 0x4ecc20u;
inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kDeleteObjectTarget = 0xba570u;
inline constexpr std::uint32_t kInvalidDatum = 0xffffffffu;

struct ObjectiveMarkerSlot {
    std::uint32_t object_datum;
    std::uint16_t reset_flag;
    std::uint16_t clear_flag;
};
static_assert(offsetof(ObjectiveMarkerSlot, object_datum) == 0x0u);
static_assert(offsetof(ObjectiveMarkerSlot, reset_flag) == 0x4u);
static_assert(offsetof(ObjectiveMarkerSlot, clear_flag) == 0x6u);
static_assert(sizeof(ObjectiveMarkerSlot) == 0x8u);

struct ScenarioMarkerHeader {
    std::uint8_t pad0[0x120];
    std::int32_t marker_count;
};
static_assert(offsetof(ScenarioMarkerHeader, marker_count) == 0x120u);

namespace ctf_activation_clear_objective_markers {

enum class Access : unsigned {
    game_globals_r,
    mode_r,
    variant_flags_r,
    scenario_r,
    engine_globals_r,
    round_r,
    count_init_r,
    slot_datum_r,
    slot_datum_w,
    slot_flag1_w,
    slot_flag2_w,
    count_loop_r,
};

enum class Outcome : unsigned {
    mode4_early,
    nonzero_round_skip,
    zero_markers,
    cleared_markers,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control, std::uint32_t markers_base) {
    const std::uint32_t gg = memory.load32(Access::game_globals_r, kGameGlobalsAddr);
    const std::uint8_t mode = std::uint8_t(memory.load8(Access::mode_r, gg + 0xcu));
    if (control.is_mode_four(mode)) {
        control.finish_no_pop();
        return Outcome::mode4_early;
    }
    const std::uint32_t vflags = memory.load32(Access::variant_flags_r, gg + 0x184u);
    const bool bit3 = control.test_variant_bit3_and_push_ebx(vflags);
    const std::uint32_t scenario = memory.load32(Access::scenario_r, kScenarioAddr);
    if (!bit3) {
        const std::uint32_t eg = memory.load32(Access::engine_globals_r, kGameEngineGlobalsAddr);
        const std::uint16_t cur_round = std::uint16_t(memory.load16(Access::round_r, eg + 0x6eu));
        if (!control.is_round_zero(cur_round)) {
            control.finish_pop_ebx();
            return Outcome::nonzero_round_skip;
        }
    }
    const std::uint32_t count0 = memory.load32(Access::count_init_r, scenario + 0x120u);
    if (!control.enter_marker_loop(count0)) {
        control.finish_pop_ebp_ebx();
        return Outcome::zero_markers;
    }
    std::uint32_t raw_idx = 0u;
    std::uint32_t sext_idx = 0u;
    while (true) {
        const std::uint32_t slot_addr = markers_base + sext_idx * 8u;
        const std::uint32_t datum = memory.load32(Access::slot_datum_r, slot_addr);
        if (!control.is_invalid(datum)) {
            control.call_delete_object(datum);
            memory.store32(Access::slot_datum_w, slot_addr, kInvalidDatum);
        }
        raw_idx = control.inc_ebp(raw_idx);
        memory.store16(Access::slot_flag1_w, slot_addr + 4u, 1u);
        memory.store16(Access::slot_flag2_w, slot_addr + 6u, 0u);
        const std::uint32_t count = memory.load32(Access::count_loop_r, scenario + 0x120u);
        sext_idx = control.sext_bp_to_esi(raw_idx);
        if (!control.lt_count(sext_idx, count)) break;
    }
    control.finish_pop_all();
    return Outcome::cleared_markers;
}

} // namespace ctf_activation_clear_objective_markers
} // namespace halo2::native_ctf_activation_clear_objective_markers
