#pragma once
// Native TU1.5 vehicle auxiliary state flag toggle dispatch (1DA710).
// Pure logic: inspects bitmask flags at item+4 (0x104000, 0x2000, 0x80000,
// 0x100000) and conditionally forwards item+8 with mode 0 or 0x2000 to
// 0x1CC310.
#include <cstddef>
#include <cstdint>

namespace halo2::native_vehicle_aux_flag_dispatch {

inline constexpr std::uint32_t flag_dispatch_target = 0x1cc310u;
inline constexpr std::uint32_t active_gate_mask = 0x104000u;
inline constexpr std::uint8_t mode_high_byte_mask = 0x20u;
inline constexpr std::uint32_t enable_ready_mask = 0x80000u;
inline constexpr std::uint32_t secondary_flag_mask = 0x100000u;
inline constexpr std::uint32_t enable_mode_arg = 0x0u;
inline constexpr std::uint32_t disable_mode_arg = 0x2000u;

struct AuxStateItem {
    std::uint32_t reserved;
    std::uint32_t flags;
    std::uint32_t target_id;
};
static_assert(offsetof(AuxStateItem, flags) == 0x4u);
static_assert(offsetof(AuxStateItem, target_id) == 0x8u);

namespace vehicle_aux_flag_dispatch {

enum class Access : unsigned {
    item_flags_read,
    item_target_enable_read,
    item_target_disable_read,
};

enum class Outcome : unsigned {
    gate_inactive,
    low_branch_not_ready,
    low_branch_secondary_set,
    low_branch_dispatched,
    high_branch_secondary_clear,
    high_branch_dispatched,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t item = frame.ecx_val();
    const std::uint32_t flags = memory.load32(item_flags_read, item + offsetof(AuxStateItem, flags));
    if (!frame.test_mask32(flags, active_gate_mask)) {
        frame.finish_common();
        return Outcome::gate_inactive;
    }
    if (!frame.test_ah_mask(flags, mode_high_byte_mask)) {
        if (!frame.test_mask32(flags, enable_ready_mask)) {
            frame.finish_common();
            return Outcome::low_branch_not_ready;
        }
        if (frame.test_mask32(flags, secondary_flag_mask)) {
            frame.finish_common();
            return Outcome::low_branch_secondary_set;
        }
        const std::uint32_t tid = memory.load32(item_target_enable_read, item + offsetof(AuxStateItem, target_id));
        frame.call_enable_and_finish(tid, enable_mode_arg, flag_dispatch_target);
        return Outcome::low_branch_dispatched;
    }
    if (!frame.test_mask32(flags, secondary_flag_mask)) {
        frame.finish_common();
        return Outcome::high_branch_secondary_clear;
    }
    const std::uint32_t tid = memory.load32(item_target_disable_read, item + offsetof(AuxStateItem, target_id));
    frame.call_disable(tid, disable_mode_arg, flag_dispatch_target);
    frame.finish_common();
    return Outcome::high_branch_dispatched;
}

} // namespace vehicle_aux_flag_dispatch
} // namespace halo2::native_vehicle_aux_flag_dispatch
