#pragma once
// Pure native logic for clearing active profile emblem state (0x00192A05).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_clear_profile_emblem_state {

inline constexpr std::uint32_t kProfileTableBaseAddr = 0x55d770u;
inline constexpr std::uint32_t kProfileStrideBytes = 0xc74u;
inline constexpr std::uint32_t kEmblemActiveMask = 0x10u;
inline constexpr std::uint32_t kClearEmblemMask = 0xffffffefu;
inline constexpr std::uint32_t kEmblemClearDwords = 0x78u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kReleaseEmblemHandleTarget = 0x21dcb0u;

struct ProfileEmblemRecord {
    std::uint32_t flags;
    std::uint8_t header_04[0x14];
    std::uint32_t emblem_data[kEmblemClearDwords];
    std::uint32_t emblem_handle;
};
static_assert(offsetof(ProfileEmblemRecord, flags) == 0x0u);
static_assert(offsetof(ProfileEmblemRecord, emblem_data) == 0x18u);
static_assert(offsetof(ProfileEmblemRecord, emblem_handle) == 0x1f8u);

namespace ui_script_startup_clear_profile_emblem_state {

enum class Access : unsigned {
    flags_byte_r,
    emblem_handle_r,
    emblem_zero_w,
    flags_dword_r,
    flags_dword_w,
    emblem_handle_rmw_r,
    emblem_handle_rmw_w,
};

enum class Outcome : unsigned {
    inactive,
    cleared_no_handle,
    cleared_released_handle_forward,
    cleared_released_handle_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t slot = control.enter_and_compute_slot();
    const std::uint32_t flags_byte = memory.load8(Access::flags_byte_r, slot);
    if (!control.is_emblem_active(flags_byte)) {
        control.finish_inactive();
        return Outcome::inactive;
    }
    const std::uint32_t handle = memory.load32(
        Access::emblem_handle_r, slot + std::uint32_t(offsetof(ProfileEmblemRecord, emblem_handle)));
    const bool had_handle = control.compare_handle_valid(handle);
    if (had_handle) {
        control.call_release_handle();
    }
    const bool backward = control.direction_backward();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t dst = control.begin_emblem_clear(slot + std::uint32_t(offsetof(ProfileEmblemRecord, emblem_data)));
    for (std::uint32_t left = kEmblemClearDwords; left > 0u; --left) {
        memory.store32(Access::emblem_zero_w, dst, 0u);
        dst += step;
        control.step_clear(dst, left - 1u);
    }
    const std::uint32_t old_flags = memory.load32(Access::flags_dword_r, slot);
    const std::uint32_t new_flags = control.clear_active_flag(old_flags);
    memory.store32(Access::flags_dword_w, slot, new_flags);
    const std::uint32_t handle_addr = slot + std::uint32_t(offsetof(ProfileEmblemRecord, emblem_handle));
    const std::uint32_t old_handle = memory.load32(Access::emblem_handle_rmw_r, handle_addr);
    const std::uint32_t inv_handle = control.or_invalid_handle(old_handle);
    memory.store32(Access::emblem_handle_rmw_w, handle_addr, inv_handle);
    control.finish_cleared();
    if (!had_handle) return Outcome::cleared_no_handle;
    return backward ? Outcome::cleared_released_handle_backward : Outcome::cleared_released_handle_forward;
}

} // namespace ui_script_startup_clear_profile_emblem_state
} // namespace halo2::native_ui_script_startup_clear_profile_emblem_state
