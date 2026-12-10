#pragma once
// Pure native logic for DirectSound MCPX voice deferred update scheduling (0x00389325).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_schedule_voice_update {

inline constexpr std::uint32_t kRaiseIrqlTarget = 0x383d70u;
inline constexpr std::uint32_t kLowerIrqlTarget = 0x383d92u;
inline constexpr std::uint32_t kScheduleActiveTarget = 0x388bc2u;
inline constexpr std::uint32_t kScheduleDeferredTarget = 0x3891fau;

struct ScheduledCallItem {
    std::uint32_t flink;
    std::uint32_t blink;
    std::uint32_t flags;
};
static_assert(offsetof(ScheduledCallItem, flags) == 0x8u);

namespace sound_frontend_dpc_schedule_voice_update {

enum class Access : unsigned {
    guard_init_rmw_r,
    guard_init_rmw_w,
    arg_item_r,
    item_flags_r,
    item_flags_set_rmw_r,
    item_flags_set_rmw_w,
};

enum class Outcome : unsigned {
    active_scheduled,
    active_not_scheduled,
    deferred_scheduled,
    deferred_not_scheduled,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog_frame();
    const std::uint32_t g = memory.load32(Access::guard_init_rmw_r, ebp - 4u);
    memory.store32(Access::guard_init_rmw_w, ebp - 4u, control.clear32(g));
    const std::uint32_t apu = control.enter_irql_guard(ebp - 8u);
    const std::uint32_t item = memory.load32(Access::arg_item_r, ebp + 8u);
    const std::uint32_t flags = memory.load8(Access::item_flags_r, item + std::uint32_t(offsetof(ScheduledCallItem, flags)));
    const bool is_active = !control.test_bit1_and_push(flags, apu, item);
    const std::uint32_t ok = is_active ? control.call_schedule_active() : control.call_schedule_deferred();
    const bool scheduled = !control.capture_result_is_zero(ok);
    if (scheduled) {
        const std::uint32_t cur = memory.load32(Access::item_flags_set_rmw_r, item + std::uint32_t(offsetof(ScheduledCallItem, flags)));
        memory.store32(Access::item_flags_set_rmw_w, item + std::uint32_t(offsetof(ScheduledCallItem, flags)), control.set_bit2(cur));
    }
    control.leave_irql_and_finish(ebp - 8u);
    if (is_active) return scheduled ? Outcome::active_scheduled : Outcome::active_not_scheduled;
    return scheduled ? Outcome::deferred_scheduled : Outcome::deferred_not_scheduled;
}

} // namespace sound_frontend_dpc_schedule_voice_update
} // namespace halo2::native_sound_frontend_dpc_schedule_voice_update
