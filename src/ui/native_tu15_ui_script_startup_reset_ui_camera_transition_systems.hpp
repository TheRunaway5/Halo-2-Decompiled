#pragma once
// Pure native logic for UI camera transition state reset (0x00231048).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_ui_camera_transition {

inline constexpr std::uint32_t kCameraTransitionStateAddr = 0x50eca8u;
inline constexpr std::uint32_t kClearTransitionTarget = 0x2c390u;
inline constexpr std::uint32_t kDefaultTransitionCallback = 0x2316e7u;
inline constexpr std::uint32_t kInvalidState = 0xffffffffu;

struct UiCameraTransitionState {
    std::uint32_t active_state;
    std::uint32_t update_callback;
};
static_assert(offsetof(UiCameraTransitionState, active_state) == 0x0u);
static_assert(offsetof(UiCameraTransitionState, update_callback) == 0x4u);

namespace ui_script_startup_reset_ui_camera_transition {

enum class Access : unsigned {
    state_rmw_r,
    state_rmw_w,
    callback_w,
};

enum class Outcome : unsigned {
    reset,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.call_clear_transition(kCameraTransitionStateAddr);
    const std::uint32_t prev = memory.load32(Access::state_rmw_r, kCameraTransitionStateAddr);
    memory.store32(Access::state_rmw_w, kCameraTransitionStateAddr, control.or_invalid(prev));
    memory.store32(Access::callback_w,
                   kCameraTransitionStateAddr + std::uint32_t(offsetof(UiCameraTransitionState, update_callback)),
                   kDefaultTransitionCallback);
    control.finish();
    return Outcome::reset;
}

} // namespace ui_script_startup_reset_ui_camera_transition
} // namespace halo2::native_ui_script_startup_reset_ui_camera_transition
