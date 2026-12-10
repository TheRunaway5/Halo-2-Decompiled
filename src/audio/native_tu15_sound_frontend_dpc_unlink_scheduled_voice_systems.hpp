#pragma once
// Pure native logic for DirectSound MCPX scheduled voice unlink (0x00389148).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_unlink_scheduled_voice {

inline constexpr std::uint32_t kRaiseIrqlTarget = 0x383d70u;
inline constexpr std::uint32_t kLowerIrqlTarget = 0x383d92u;
inline constexpr std::uint32_t kRemoveListEntryTarget = 0x383d40u;
inline constexpr std::uint32_t kCancelDeferredItemTarget = 0x388be7u;

struct DeferredCallItem {
    std::uint32_t flink;
    std::uint32_t blink;
    std::uint32_t flags;
};
static_assert(offsetof(DeferredCallItem, flags) == 0x8u);

namespace sound_frontend_dpc_unlink_scheduled_voice {

enum class Access : unsigned {
    guard_init_rmw_r,
    guard_init_rmw_w,
    arg_item_r,
    item_flags_r,
    item_flags_clr_rmw_r,
    item_flags_clr_rmw_w,
};

enum class Outcome : unsigned {
    not_scheduled,
    unlinked_list_entry,
    canceled_deferred_item,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog_frame();
    const std::uint32_t g = memory.load32(Access::guard_init_rmw_r, ebp - 4u);
    memory.store32(Access::guard_init_rmw_w, ebp - 4u, control.clear32(g));
    const std::uint32_t apu = control.enter_irql_guard(ebp - 8u);
    const std::uint32_t item = memory.load32(Access::arg_item_r, ebp + 8u);
    const std::uint32_t flags = memory.load32(Access::item_flags_r, item + std::uint32_t(offsetof(DeferredCallItem, flags)));

    Outcome outcome = Outcome::not_scheduled;
    if (!control.test_mask8(flags, 2u)) {
        const bool is_list_entry = !control.test_mask8(flags, 1u);
        control.push_item(item);
        if (is_list_entry) {
            control.call_remove_entry();
            outcome = Outcome::unlinked_list_entry;
        } else {
            control.call_cancel_deferred(apu);
            outcome = Outcome::canceled_deferred_item;
        }
    }
    const std::uint32_t cur = memory.load32(Access::item_flags_clr_rmw_r, item + std::uint32_t(offsetof(DeferredCallItem, flags)));
    memory.store32(Access::item_flags_clr_rmw_w, item + std::uint32_t(offsetof(DeferredCallItem, flags)), control.clear_bit2(cur));
    control.leave_irql_and_finish(ebp - 8u);
    return outcome;
}

} // namespace sound_frontend_dpc_unlink_scheduled_voice
} // namespace halo2::native_sound_frontend_dpc_unlink_scheduled_voice
