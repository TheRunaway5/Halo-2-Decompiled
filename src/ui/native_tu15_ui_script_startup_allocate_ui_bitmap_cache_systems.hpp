#pragma once
// Pure native logic for UI bitmap cache buffers allocation (0x00168BA3).
#include <cstddef>
#include <cstdint>

namespace halo2::native_ui_script_startup_allocate_ui_bitmap_cache {

inline constexpr std::uint32_t kCacheHeaderSizeBytes = 0x8330u;
inline constexpr std::uint32_t kCachePixelsSizeBytes = 0x8000u;
inline constexpr std::uint32_t kCachePixelsAlignShift = 4u;
inline constexpr std::uint32_t kCachePixelsPtrAddr = 0x4f6494u;
inline constexpr std::uint32_t kCacheHeaderPtrAddr = 0x4f6498u;
inline constexpr std::uint32_t kAllocPoolTarget = 0x126850u;
inline constexpr std::uint32_t kAllocAlignedPoolTarget = 0x126890u;

struct UiBitmapCachePointers {
    std::uint32_t pixels_ptr;
    std::uint32_t header_ptr;
};
static_assert(offsetof(UiBitmapCachePointers, pixels_ptr) == 0x0u);
static_assert(offsetof(UiBitmapCachePointers, header_ptr) == 0x4u);

namespace ui_script_startup_allocate_ui_bitmap_cache {

enum class Access : unsigned {
    header_ptr_w,
    pixels_ptr_w,
};

enum class Outcome : unsigned {
    allocated,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t header = control.allocate_header();
    control.push_align_shift();
    memory.store32(Access::header_ptr_w, kCacheHeaderPtrAddr, header);
    const std::uint32_t pixels = control.allocate_pixels();
    memory.store32(Access::pixels_ptr_w, kCachePixelsPtrAddr, pixels);
    control.finish();
    return Outcome::allocated;
}

} // namespace ui_script_startup_allocate_ui_bitmap_cache
} // namespace halo2::native_ui_script_startup_allocate_ui_bitmap_cache
