#pragma once
// Native TU1.5 checked VirtualAlloc wrapper (11E150).
// Pure logic: calls VirtualAlloc thunk (33785C) with NULL base, requested size,
// flags 0x101000, and PAGE_READWRITE (0x4); invokes failure handler 0x2D817E on null.
#include <cstddef>
#include <cstdint>

namespace halo2::native_virtual_alloc_checked {

inline constexpr std::uint32_t alloc_protect_rw = 0x4u;
inline constexpr std::uint32_t alloc_flags = 0x101000u;
inline constexpr std::uint32_t alloc_base_null = 0x0u;
inline constexpr std::uint32_t fail_handler_target = 0x2dbc2eu;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

namespace virtual_alloc_checked {

enum class Access : unsigned {
    arg_size_read,
};

enum class Outcome : unsigned {
    succeeded,
    failed_null,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t sz = memory.load32(arg_size_read, frame.esp_off(0x4u));
    const std::uint32_t ptr = frame.push_and_call_alloc(sz, alloc_protect_rw, alloc_flags, alloc_base_null);
    const bool is_null = frame.is_null_ptr(ptr);
    if (is_null) {
        frame.call_fail_handler(fail_handler_target);
    }
    frame.finish();
    return is_null ? Outcome::failed_null : Outcome::succeeded;
}

} // namespace virtual_alloc_checked
} // namespace halo2::native_virtual_alloc_checked
