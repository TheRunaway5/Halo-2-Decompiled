#pragma once
// Pure native logic for releasing profile custom bitmap handles (0x00193B22).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_release_profile_custom_bitmaps {

inline constexpr std::uint32_t kProfileTableBaseAddr = 0x55d770u;
inline constexpr std::uint32_t kProfileStrideBytes = 0xc74u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kReleaseBitmapTarget = 0x6cd00u;

struct ProfileCustomBitmaps {
    std::uint8_t prefix[0xc14];
    std::uint32_t primary_bitmap;
    std::uint32_t secondary_bitmap;
};
static_assert(offsetof(ProfileCustomBitmaps, primary_bitmap) == 0xc14u);
static_assert(offsetof(ProfileCustomBitmaps, secondary_bitmap) == 0xc18u);

namespace ui_script_startup_release_profile_custom_bitmaps {

enum class Access : unsigned {
    primary_handle_r,
    primary_rmw_r,
    primary_rmw_w,
    secondary_handle_r,
    secondary_rmw_r,
    secondary_rmw_w,
};

enum class Outcome : unsigned {
    null_slot,
    neither_valid,
    primary_only,
    secondary_only,
    both_valid,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    std::uint32_t slot = 0u;
    if (!control.enter_and_resolve_slot(slot)) {
        control.finish_null();
        return Outcome::null_slot;
    }
    const std::uint32_t primary_addr = control.select_primary_slot(
        slot + std::uint32_t(offsetof(ProfileCustomBitmaps, primary_bitmap)));
    const std::uint32_t primary_val = memory.load32(Access::primary_handle_r, primary_addr);
    const bool rel_a = control.compare_primary_valid(primary_val);
    if (rel_a) {
        control.call_release_primary();
        const std::uint32_t cur = memory.load32(Access::primary_rmw_r, primary_addr);
        memory.store32(Access::primary_rmw_w, primary_addr, control.or_invalid(cur));
    }
    const std::uint32_t secondary_addr = control.select_secondary_slot(
        slot + std::uint32_t(offsetof(ProfileCustomBitmaps, secondary_bitmap)));
    const std::uint32_t secondary_val = memory.load32(Access::secondary_handle_r, secondary_addr);
    const bool rel_b = control.compare_secondary_valid(secondary_val);
    if (rel_b) {
        control.call_release_secondary();
        const std::uint32_t cur = memory.load32(Access::secondary_rmw_r, secondary_addr);
        memory.store32(Access::secondary_rmw_w, secondary_addr, control.or_invalid(cur));
    }
    control.finish_released();
    if (rel_a && rel_b) return Outcome::both_valid;
    if (rel_a) return Outcome::primary_only;
    if (rel_b) return Outcome::secondary_only;
    return Outcome::neither_valid;
}

} // namespace ui_script_startup_release_profile_custom_bitmaps
} // namespace halo2::native_ui_script_startup_release_profile_custom_bitmaps
