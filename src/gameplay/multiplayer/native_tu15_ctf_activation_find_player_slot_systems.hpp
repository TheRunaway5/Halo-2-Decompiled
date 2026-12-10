#pragma once
// Pure native logic for CTF active slot lookup by player ID (0x0015B3B0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ctf_activation_find_player_slot {

inline constexpr std::uint32_t kGameEngineGlobalsAddr = 0x4f63b8u;
inline constexpr std::uint32_t kMaxSlots = 9u;

struct EngineSlotTable {
    std::uint8_t pad0[0x8];
    std::uint16_t active_mask;
    std::uint8_t pad1[0x6];
    std::int16_t slot_ids[9];
};
static_assert(offsetof(EngineSlotTable, active_mask) == 0x8u);
static_assert(offsetof(EngineSlotTable, slot_ids) == 0x10u);

namespace ctf_activation_find_player_slot {

enum class Access : unsigned {
    globals_r,
    mask_l0_r,
    slot_l0_r,
    arg_l0_r,
    mask_l1_r,
    slot_l1_r,
    arg_l1_r,
    mask_l2_r,
    slot_l2_r,
    arg_l2_r,
};

enum class Outcome : unsigned {
    found_lane0,
    found_lane1,
    found_lane2,
    not_found,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.prolog_push();
    const std::uint32_t globals = memory.load32(Access::globals_r, kGameEngineGlobalsAddr);
    control.init_scan(globals + 0x12u);
    std::uint32_t base_idx = 0u;
    std::uint32_t edx_idx = 2u;
    std::uint32_t cursor = globals + 0x12u;
    while (true) {
        if (control.in_range_l0(edx_idx)) {
            const std::uint16_t mask = std::uint16_t(memory.load16(Access::mask_l0_r, globals + 8u));
            if (control.bit_active(mask, base_idx)) {
                const std::uint32_t val = memory.load16(Access::slot_l0_r, cursor - 2u);
                const std::uint32_t target = memory.load32(Access::arg_l0_r, control.esp() + 0x14u);
                if (control.match_slot(val, target)) {
                    control.finish(base_idx);
                    return Outcome::found_lane0;
                }
            }
        }
        const std::uint32_t l1_idx = control.compute_l1_idx(edx_idx);
        if (control.in_range_l1(l1_idx)) {
            const std::uint16_t mask = std::uint16_t(memory.load16(Access::mask_l1_r, globals + 8u));
            if (control.bit_active_l1(mask, l1_idx)) {
                const std::uint32_t val = memory.load16(Access::slot_l1_r, cursor);
                const std::uint32_t target = memory.load32(Access::arg_l1_r, control.esp() + 0x14u);
                if (control.match_slot(val, target)) {
                    const std::uint32_t found = control.inc_eax(base_idx);
                    control.finish(found);
                    return Outcome::found_lane1;
                }
            }
        }
        if (control.in_range_l2(edx_idx)) {
            const std::uint16_t mask = std::uint16_t(memory.load16(Access::mask_l2_r, globals + 8u));
            if (control.bit_active(mask, edx_idx)) {
                const std::uint32_t val = memory.load16(Access::slot_l2_r, cursor + 2u);
                const std::uint32_t target = memory.load32(Access::arg_l2_r, control.esp() + 0x14u);
                if (control.match_slot(val, target)) {
                    const std::uint32_t found = control.add_eax2(base_idx);
                    control.finish(found);
                    return Outcome::found_lane2;
                }
            }
        }
        if (!control.step_group(edx_idx, base_idx, cursor)) break;
    }
    control.finish(base_idx);
    return Outcome::not_found;
}

} // namespace ctf_activation_find_player_slot
} // namespace halo2::native_ctf_activation_find_player_slot
