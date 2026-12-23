#pragma once
// Pure native logic for UI global flags & screens initialization (0x001976CF).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_init_ui_globals_and_screens {

inline constexpr std::uint32_t kUiFlagsBlockSizeBytes = 3u;
inline constexpr std::uint32_t kUiFlagsBlockPtrAddr = 0x51df98u;
inline constexpr std::uint32_t kUiPauseFlagBAddr = 0x4fadb1u;
inline constexpr std::uint32_t kUiPauseFlagAAddr = 0x4fadb0u;
inline constexpr std::uint32_t kAllocPoolTarget = 0x126850u;
inline constexpr std::uint32_t kInitDialogStateTarget = 0x25a71cu;
inline constexpr std::uint32_t kInitToastBufferTarget = 0x25b5cau;
inline constexpr std::uint32_t kInitAlertBufferTarget = 0x1ab975u;
inline constexpr std::uint32_t kInitUiScreenGlobalsTarget = 0x13bc10u;

struct UiPauseFlagsPair {
    std::uint8_t flag_a;
    std::uint8_t flag_b;
};
static_assert(offsetof(UiPauseFlagsPair, flag_a) == 0x0u);
static_assert(offsetof(UiPauseFlagsPair, flag_b) == 0x1u);

namespace ui_script_startup_init_ui_globals_and_screens {

enum class Access : unsigned {
    flags_ptr_w,
    pause_flag_b_w,
    pause_flag_a_w,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t block = control.allocate_flags_block();
    memory.store32(Access::flags_ptr_w, kUiFlagsBlockPtrAddr, block);
    memory.store8(Access::pause_flag_b_w, kUiPauseFlagBAddr, 0u);
    memory.store8(Access::pause_flag_a_w, kUiPauseFlagAAddr, 0u);
    control.call_init_subsystems_and_tail();
    return Outcome::initialized;
}

} // namespace ui_script_startup_init_ui_globals_and_screens
} // namespace halo2::native_ui_script_startup_init_ui_globals_and_screens
