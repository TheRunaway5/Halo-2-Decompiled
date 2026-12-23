#pragma once
// Pure native logic for resetting a profile slot runtime block (0x00193B63).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_profile_slot_runtime {

inline constexpr std::uint32_t kProfileTableBaseAddr = 0x55d770u;
inline constexpr std::uint32_t kProfileStrideBytes = 0xc74u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;
inline constexpr std::uint32_t kResetPayloadTarget = 0x193bc3u;
inline constexpr std::uint32_t kReleaseSessionHandleTarget = 0x65710u;
inline constexpr std::uint32_t kClearEmblemTarget = 0x192a05u;

struct ProfileSlotRuntime {
    std::uint32_t flags_00;
    std::uint32_t session_handle;
    std::uint32_t state_words[3];
    std::uint32_t handle_14;
    std::uint8_t mid_18[0x1e4];
    std::uint32_t field_1fc;
    std::uint32_t field_200;
    std::uint8_t mid_204[0xa18];
    std::uint16_t field_c1c;
    std::uint8_t tail_c1e[0x52];
    std::uint32_t field_c70;
};
static_assert(offsetof(ProfileSlotRuntime, flags_00) == 0x0u);
static_assert(offsetof(ProfileSlotRuntime, session_handle) == 0x4u);
static_assert(offsetof(ProfileSlotRuntime, state_words) == 0x8u);
static_assert(offsetof(ProfileSlotRuntime, handle_14) == 0x14u);
static_assert(offsetof(ProfileSlotRuntime, field_1fc) == 0x1fcu);
static_assert(offsetof(ProfileSlotRuntime, field_200) == 0x200u);
static_assert(offsetof(ProfileSlotRuntime, field_c1c) == 0xc1cu);
static_assert(offsetof(ProfileSlotRuntime, field_c70) == 0xc70u);

namespace ui_script_startup_reset_profile_slot_runtime {

enum class Access : unsigned {
    session_handle_r,
    session_rmw_a_r,
    session_rmw_a_w,
    session_rmw_b_r,
    session_rmw_b_w,
    flags_00_w,
    state_0_w,
    state_1_w,
    state_2_w,
    handle_14_rmw_r,
    handle_14_rmw_w,
    field_1fc_w,
    field_200_w,
    field_c1c_w,
    field_c70_w,
};

enum class Outcome : unsigned {
    no_session_forward,
    no_session_backward,
    released_session_forward,
    released_session_backward,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t slot = control.enter_and_reset_payload();
    const std::uint32_t sess_addr = slot + std::uint32_t(offsetof(ProfileSlotRuntime, session_handle));
    const std::uint32_t sess = memory.load32(Access::session_handle_r, sess_addr);
    const bool had_session = control.compare_session_valid(sess);
    if (had_session) {
        control.call_release_session();
        const std::uint32_t cur = memory.load32(Access::session_rmw_a_r, sess_addr);
        memory.store32(Access::session_rmw_a_w, sess_addr, control.or_invalid(cur));
    }
    control.call_clear_emblem();
    const std::uint32_t cur_sess = memory.load32(Access::session_rmw_b_r, sess_addr);
    memory.store32(Access::session_rmw_b_w, sess_addr, control.or_invalid(cur_sess));
    control.zero_ecx();
    memory.store32(Access::flags_00_w, slot + std::uint32_t(offsetof(ProfileSlotRuntime, flags_00)), 0u);
    const bool backward = control.direction_backward();
    const std::uint32_t step = backward ? 0xfffffffcu : 4u;
    std::uint32_t dst = control.begin_state_words(slot + std::uint32_t(offsetof(ProfileSlotRuntime, state_words)));
    memory.store32(Access::state_0_w, dst, 0u); dst += step; control.set_edi(dst);
    memory.store32(Access::state_1_w, dst, 0u); dst += step; control.set_edi(dst);
    memory.store32(Access::state_2_w, dst, 0u); dst += step; control.set_edi(dst);
    const std::uint32_t h14_addr = slot + std::uint32_t(offsetof(ProfileSlotRuntime, handle_14));
    const std::uint32_t old_h14 = memory.load32(Access::handle_14_rmw_r, h14_addr);
    memory.store32(Access::handle_14_rmw_w, h14_addr, control.or_invalid(old_h14));
    control.pop_edi();
    memory.store32(Access::field_1fc_w, slot + std::uint32_t(offsetof(ProfileSlotRuntime, field_1fc)), 0u);
    memory.store32(Access::field_200_w, slot + std::uint32_t(offsetof(ProfileSlotRuntime, field_200)), 0u);
    memory.store16(Access::field_c1c_w, slot + std::uint32_t(offsetof(ProfileSlotRuntime, field_c1c)), 0u);
    memory.store32(Access::field_c70_w, slot + std::uint32_t(offsetof(ProfileSlotRuntime, field_c70)), 0u);
    control.finish();
    if (had_session) {
        return backward ? Outcome::released_session_backward : Outcome::released_session_forward;
    }
    return backward ? Outcome::no_session_backward : Outcome::no_session_forward;
}

} // namespace ui_script_startup_reset_profile_slot_runtime
} // namespace halo2::native_ui_script_startup_reset_profile_slot_runtime
