#pragma once
// Pure native logic for formatted named datum array creation (0x0029FF80).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_create_named_datum_array {

inline constexpr std::uint32_t kNameFormatStringAddr = 0x466e00u;
inline constexpr std::uint32_t kGameAllocatorPtrAddr = 0x51df2cu;
inline constexpr std::uint32_t kNameBufferBytes = 0x100u;
inline constexpr std::uint32_t kHeaderOverheadBytes = 0xcu;
inline constexpr std::uint32_t kCacheLineThresholdBytes = 0x20u;
inline constexpr std::uint32_t kAlignedShift = 5u;
inline constexpr std::uint32_t kDefaultShift = 0u;
inline constexpr std::uint32_t kFormatStringTarget = 0x11f390u;
inline constexpr std::uint32_t kAllocateDatumArrayTarget = 0x16e3d0u;
inline constexpr std::uint32_t kStackCleanupBytes = 4u;

struct NamedDatumFrame {
    std::uint8_t formatted_name[kNameBufferBytes];
    std::uint32_t saved_esi;
    std::uint32_t saved_edi;
    std::uint32_t return_addr;
    std::uint32_t payload_size;
};
static_assert(sizeof(NamedDatumFrame) == 0x110u);
static_assert(offsetof(NamedDatumFrame, payload_size) == 0x10cu);

namespace ui_script_startup_create_named_datum_array {

enum class Access : unsigned {
    payload_size_arg_r,
    allocator_ptr_r,
};

enum class Outcome : unsigned {
    aligned_32,
    unaligned_default,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    control.enter_and_format_name();
    const std::uint32_t payload_size = memory.load32(Access::payload_size_arg_r, control.stack_ptr() + 0x114u);
    (void)memory.load32(Access::allocator_ptr_r, kGameAllocatorPtrAddr);
    const std::uint32_t total_elem = control.add_overhead_and_cleanup_format(payload_size);
    if (control.compare_is_cache_aligned_size(total_elem)) {
        control.call_allocate_aligned(total_elem);
        return Outcome::aligned_32;
    }
    control.call_allocate_default(total_elem);
    return Outcome::unaligned_default;
}

} // namespace ui_script_startup_create_named_datum_array
} // namespace halo2::native_ui_script_startup_create_named_datum_array
