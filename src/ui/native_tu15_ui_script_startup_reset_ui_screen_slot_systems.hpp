#pragma once
// Pure native logic for resetting a single UI screen slot (0x0013D722).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_ui_screen_slot {

inline constexpr std::uint32_t kScreenSlotsBaseAddr = 0x4f32a0u;
inline constexpr std::uint32_t kSlotStrideBytes = 0x270u;
inline constexpr std::uint32_t kSlotDwordCount = 0x9cu;
inline constexpr std::uint32_t kInvalidSlotId = 0xffffffffu;

struct UiScreenSlot {
    std::uint32_t id_00;
    std::uint32_t id_04;
    std::uint32_t id_08;
    std::uint32_t id_0c;
    std::uint32_t id_10;
    std::uint32_t id_14;
    std::uint32_t id_18;
    std::uint8_t payload[kSlotStrideBytes - 0x1cu];
};
static_assert(offsetof(UiScreenSlot, id_00) == 0x0u);
static_assert(offsetof(UiScreenSlot, id_04) == 0x4u);
static_assert(offsetof(UiScreenSlot, id_08) == 0x8u);
static_assert(offsetof(UiScreenSlot, id_0c) == 0xcu);
static_assert(offsetof(UiScreenSlot, id_10) == 0x10u);
static_assert(offsetof(UiScreenSlot, id_14) == 0x14u);
static_assert(offsetof(UiScreenSlot, id_18) == 0x18u);
static_assert(sizeof(UiScreenSlot) == kSlotStrideBytes);

namespace ui_script_startup_reset_ui_screen_slot {

enum class Access : unsigned {
    slot_zero_w,
    id_00_w,
    id_04_w,
    id_08_w,
    id_0c_w,
    id_10_w,
    id_14_w,
    id_18_w,
};

enum class Outcome : unsigned {
    reset_forward,
    reset_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t offset = control.scale_slot_index();
    const std::uint32_t slot = control.enter_and_prepare(kScreenSlotsBaseAddr + offset);
    const bool backward = control.direction_backward();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t dst = slot;
    for (std::uint32_t left = kSlotDwordCount; left > 0u; --left) {
        memory.store32(Access::slot_zero_w, dst, 0u);
        dst += step;
        control.step_clear(dst, left - 1u);
    }
    control.mark_invalid_and_pop_edi();
    memory.store32(Access::id_00_w, slot + std::uint32_t(offsetof(UiScreenSlot, id_00)), kInvalidSlotId);
    memory.store32(Access::id_04_w, kScreenSlotsBaseAddr + std::uint32_t(offsetof(UiScreenSlot, id_04)) + offset, kInvalidSlotId);
    memory.store32(Access::id_08_w, kScreenSlotsBaseAddr + std::uint32_t(offsetof(UiScreenSlot, id_08)) + offset, kInvalidSlotId);
    memory.store32(Access::id_0c_w, kScreenSlotsBaseAddr + std::uint32_t(offsetof(UiScreenSlot, id_0c)) + offset, kInvalidSlotId);
    memory.store32(Access::id_10_w, kScreenSlotsBaseAddr + std::uint32_t(offsetof(UiScreenSlot, id_10)) + offset, kInvalidSlotId);
    memory.store32(Access::id_14_w, kScreenSlotsBaseAddr + std::uint32_t(offsetof(UiScreenSlot, id_14)) + offset, kInvalidSlotId);
    memory.store32(Access::id_18_w, kScreenSlotsBaseAddr + std::uint32_t(offsetof(UiScreenSlot, id_18)) + offset, kInvalidSlotId);
    control.finish();
    return backward ? Outcome::reset_backward : Outcome::reset_forward;
}

} // namespace ui_script_startup_reset_ui_screen_slot
} // namespace halo2::native_ui_script_startup_reset_ui_screen_slot
