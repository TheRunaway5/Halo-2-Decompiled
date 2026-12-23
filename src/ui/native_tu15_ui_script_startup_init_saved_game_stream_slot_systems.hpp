#pragma once
// Pure native logic for saved-game stream slot initialization (0x0025D886).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_init_saved_game_stream_slot {

inline constexpr std::uint32_t kInitDynamicStreamTarget = 0x84890u;
inline constexpr std::uint32_t kDefaultSecondarySize = 0x70008u;
inline constexpr std::uint32_t kDefaultPrimarySize = 0x20000u;
inline constexpr std::uint32_t kDefaultQuotaBytes = 0x1499700u;

struct SavedGameStreamSlot {
    std::uint8_t header[0x3c];
    std::uint32_t backing_field_3c;
    std::uint32_t path_buf_ptr;
    std::uint32_t version_tag;
    std::uint32_t field_48;
    std::uint32_t field_4c;
    std::uint32_t field_50;
    std::uint32_t callback_fn;
    std::uint32_t field_58;
    std::uint32_t quota_bytes;
    std::uint8_t active_flag;
    std::uint8_t pad_61;
    std::uint16_t path_head;
};
static_assert(offsetof(SavedGameStreamSlot, backing_field_3c) == 0x3cu);
static_assert(offsetof(SavedGameStreamSlot, path_buf_ptr) == 0x40u);
static_assert(offsetof(SavedGameStreamSlot, version_tag) == 0x44u);
static_assert(offsetof(SavedGameStreamSlot, field_48) == 0x48u);
static_assert(offsetof(SavedGameStreamSlot, field_4c) == 0x4cu);
static_assert(offsetof(SavedGameStreamSlot, field_50) == 0x50u);
static_assert(offsetof(SavedGameStreamSlot, field_58) == 0x58u);
static_assert(offsetof(SavedGameStreamSlot, quota_bytes) == 0x5cu);
static_assert(offsetof(SavedGameStreamSlot, active_flag) == 0x60u);
static_assert(offsetof(SavedGameStreamSlot, path_head) == 0x62u);

namespace ui_script_startup_init_saved_game_stream_slot {

enum class Access : unsigned {
    field_58_w,
    quota_w,
    active_flag_w,
    path_head_w,
    backing_3c_w,
    path_ptr_w,
    version_tag_w,
    field_48_w,
    field_4c_w,
    field_50_w,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t slot = control.enter_and_prepare();
    const std::uint32_t path_addr = slot + std::uint32_t(offsetof(SavedGameStreamSlot, path_head));
    const std::uint32_t backing_addr = slot + std::uint32_t(offsetof(SavedGameStreamSlot, backing_field_3c));
    memory.store32(Access::field_58_w, slot + std::uint32_t(offsetof(SavedGameStreamSlot, field_58)), 0u);
    memory.store32(Access::quota_w, slot + std::uint32_t(offsetof(SavedGameStreamSlot, quota_bytes)), kDefaultQuotaBytes);
    memory.store8(Access::active_flag_w, slot + std::uint32_t(offsetof(SavedGameStreamSlot, active_flag)), 0u);
    memory.store16(Access::path_head_w, path_addr, 0u);
    memory.store32(Access::backing_3c_w, backing_addr, 0u);
    memory.store32(Access::path_ptr_w, slot + std::uint32_t(offsetof(SavedGameStreamSlot, path_buf_ptr)), path_addr);
    memory.store32(Access::version_tag_w, slot + std::uint32_t(offsetof(SavedGameStreamSlot, version_tag)), 1u);
    memory.store32(Access::field_48_w, slot + std::uint32_t(offsetof(SavedGameStreamSlot, field_48)), 0u);
    memory.store32(Access::field_4c_w, slot + std::uint32_t(offsetof(SavedGameStreamSlot, field_4c)), 0u);
    memory.store32(Access::field_50_w, slot + std::uint32_t(offsetof(SavedGameStreamSlot, field_50)), 0u);
    control.call_init_dynamic_stream_and_finish();
    return Outcome::initialized;
}

} // namespace ui_script_startup_init_saved_game_stream_slot
} // namespace halo2::native_ui_script_startup_init_saved_game_stream_slot
