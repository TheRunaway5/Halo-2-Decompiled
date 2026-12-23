#pragma once
// Pure native logic for stream descriptor reset (0x000848B0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_reset_stream_descriptor {

inline constexpr std::uint32_t kStackCleanupBytes = 12u;
inline constexpr std::uint32_t kInvalidHandle = 0xffffffffu;

struct StreamDescriptorArgs {
    std::uint32_t return_addr;
    std::uint32_t mode_word;
    std::uint32_t context_ptr;
    std::uint32_t callback_ptr;
};
static_assert(offsetof(StreamDescriptorArgs, mode_word) == 0x4u);
static_assert(offsetof(StreamDescriptorArgs, context_ptr) == 0x8u);
static_assert(offsetof(StreamDescriptorArgs, callback_ptr) == 0xcu);

struct StreamDescriptor {
    std::uint32_t backing_ptr;
    std::uint16_t state_flags;
    std::uint16_t reserved_06;
    std::uint16_t mode_word;
    std::uint16_t status_0a;
    std::uint16_t status_0c;
    std::uint16_t status_0e;
    std::uint32_t handle_10;
    std::uint32_t cursor_14;
    std::uint32_t cursor_18;
    std::uint32_t cursor_1c;
    std::uint32_t handle_20;
    std::uint32_t context_ptr;
    std::uint32_t callback_ptr;
    std::uint32_t combined_capacity;
    std::uint32_t primary_size;
    std::uint32_t secondary_size;
};
static_assert(offsetof(StreamDescriptor, backing_ptr) == 0x0u);
static_assert(offsetof(StreamDescriptor, state_flags) == 0x4u);
static_assert(offsetof(StreamDescriptor, mode_word) == 0x8u);
static_assert(offsetof(StreamDescriptor, status_0a) == 0xau);
static_assert(offsetof(StreamDescriptor, status_0c) == 0xcu);
static_assert(offsetof(StreamDescriptor, status_0e) == 0xeu);
static_assert(offsetof(StreamDescriptor, handle_10) == 0x10u);
static_assert(offsetof(StreamDescriptor, cursor_14) == 0x14u);
static_assert(offsetof(StreamDescriptor, cursor_18) == 0x18u);
static_assert(offsetof(StreamDescriptor, cursor_1c) == 0x1cu);
static_assert(offsetof(StreamDescriptor, handle_20) == 0x20u);
static_assert(offsetof(StreamDescriptor, context_ptr) == 0x24u);
static_assert(offsetof(StreamDescriptor, callback_ptr) == 0x28u);
static_assert(offsetof(StreamDescriptor, combined_capacity) == 0x2cu);
static_assert(offsetof(StreamDescriptor, primary_size) == 0x30u);
static_assert(offsetof(StreamDescriptor, secondary_size) == 0x34u);

namespace ui_script_startup_reset_stream_descriptor {

enum class Access : unsigned {
    backing_w,
    mode_arg_r,
    mode_w,
    context_arg_r,
    context_w,
    callback_arg_r,
    callback_w,
    state_flags_w,
    status_0a_w,
    status_0c_w,
    status_0e_w,
    handle_10_w,
    handle_20_w,
    combined_w,
    primary_w,
    secondary_w,
    cursor_14_zero_w,
    cursor_18_zero_w,
    cursor_1c_zero_w,
    cursor_14_inv_w,
    cursor_18_inv_w,
    cursor_1c_final_w,
};

enum class Outcome : unsigned {
    reset,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t desc = control.descriptor_ptr();
    const std::uint32_t esp_entry = control.stack_ptr();
    memory.store32(Access::backing_w, desc + std::uint32_t(offsetof(StreamDescriptor, backing_ptr)),
                   control.backing_ptr());
    const std::uint32_t mode = memory.load16(Access::mode_arg_r, esp_entry + std::uint32_t(offsetof(StreamDescriptorArgs, mode_word)));
    memory.store16(Access::mode_w, desc + std::uint32_t(offsetof(StreamDescriptor, mode_word)), mode);
    const std::uint32_t ctx = memory.load32(Access::context_arg_r, esp_entry + std::uint32_t(offsetof(StreamDescriptorArgs, context_ptr)));
    memory.store32(Access::context_w, desc + std::uint32_t(offsetof(StreamDescriptor, context_ptr)), ctx);
    const std::uint32_t cb = memory.load32(Access::callback_arg_r, esp_entry + std::uint32_t(offsetof(StreamDescriptorArgs, callback_ptr)));
    control.begin_zero_phase();
    memory.store32(Access::callback_w, desc + std::uint32_t(offsetof(StreamDescriptor, callback_ptr)), cb);
    const std::uint32_t cursor_block = control.prepare_cursor_block(desc + std::uint32_t(offsetof(StreamDescriptor, cursor_14)));
    memory.store16(Access::state_flags_w, desc + std::uint32_t(offsetof(StreamDescriptor, state_flags)), 0u);
    memory.store16(Access::status_0a_w, desc + std::uint32_t(offsetof(StreamDescriptor, status_0a)), 0u);
    memory.store16(Access::status_0c_w, desc + std::uint32_t(offsetof(StreamDescriptor, status_0c)), 0u);
    memory.store16(Access::status_0e_w, desc + std::uint32_t(offsetof(StreamDescriptor, status_0e)), 0u);
    memory.store32(Access::handle_10_w, desc + std::uint32_t(offsetof(StreamDescriptor, handle_10)), kInvalidHandle);
    memory.store32(Access::handle_20_w, desc + std::uint32_t(offsetof(StreamDescriptor, handle_20)), kInvalidHandle);
    memory.store32(Access::combined_w, desc + std::uint32_t(offsetof(StreamDescriptor, combined_capacity)), 0u);
    memory.store32(Access::primary_w, desc + std::uint32_t(offsetof(StreamDescriptor, primary_size)), 0u);
    memory.store32(Access::secondary_w, desc + std::uint32_t(offsetof(StreamDescriptor, secondary_size)), 0u);
    control.select_cursor_base(cursor_block);
    memory.store32(Access::cursor_14_zero_w, cursor_block, 0u);
    memory.store32(Access::cursor_18_zero_w, cursor_block + 4u, 0u);
    memory.store32(Access::cursor_1c_zero_w, cursor_block + 8u, 0u);
    control.pop_saved_cursor_zero();
    memory.store32(Access::cursor_14_inv_w, cursor_block, kInvalidHandle);
    memory.store32(Access::cursor_18_inv_w, cursor_block + 4u, kInvalidHandle);
    memory.store32(Access::cursor_1c_final_w, desc + std::uint32_t(offsetof(StreamDescriptor, cursor_1c)), 0u);
    control.finish();
    return Outcome::reset;
}

} // namespace ui_script_startup_reset_stream_descriptor
} // namespace halo2::native_ui_script_startup_reset_stream_descriptor
