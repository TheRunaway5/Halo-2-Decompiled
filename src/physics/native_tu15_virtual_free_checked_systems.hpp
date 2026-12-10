#pragma once
// Native TU1.5 checked VirtualFree wrapper (11E180).
// Pure logic: calls VirtualFree thunk (33788A) with base pointer, size 0, and
// MEM_RELEASE (0x8000); invokes failure handler 0x2D817E when VirtualFree returns 0.
#include <cstddef>
#include <cstdint>

namespace halo2::native_virtual_free_checked {

inline constexpr std::uint32_t free_type_release = 0x8000u;
inline constexpr std::uint32_t free_size_zero = 0x0u;
inline constexpr std::uint32_t fail_handler_target = 0x2dbc2eu;
inline constexpr std::uint32_t ret_pop_bytes = 4u;

namespace virtual_free_checked {

enum class Access : unsigned {
    arg_base_read,
};

enum class Outcome : unsigned {
    succeeded,
    failed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t base = memory.load32(arg_base_read, frame.esp_off(0x4u));
    const std::uint32_t ok = frame.push_and_call_free(base, free_type_release, free_size_zero);
    const bool failed = frame.is_zero_result(ok);
    if (failed) {
        frame.call_fail_handler(fail_handler_target);
    }
    frame.finish();
    return failed ? Outcome::failed : Outcome::succeeded;
}

} // namespace virtual_free_checked
} // namespace halo2::native_virtual_free_checked
