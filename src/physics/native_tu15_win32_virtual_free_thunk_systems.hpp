#pragma once
// Native TU1.5 Win32 VirtualFree thunk (33788A).
// Pure logic: rejects MEM_RELEASE (0x8000) with nonzero size using STATUS_INVALID_PARAMETER,
// otherwise forwards to IAT NtFreeVirtualMemory at 0x417C30; returns 1 on success or calls
// BaseSetLastNTError (0x2D81D4) and returns 0 on error.
#include <cstddef>
#include <cstdint>

namespace halo2::native_win32_virtual_free_thunk {

inline constexpr std::uint32_t nt_free_iat_global = 0x41b6d0u;
inline constexpr std::uint32_t set_last_nt_error_target = 0x2dbc84u;
inline constexpr std::uint8_t mem_release_hi_byte_mask = 0x80u;
inline constexpr std::uint32_t status_invalid_parameter = 0xc000000du;
inline constexpr std::uint32_t ret_pop_bytes = 12u;

namespace win32_virtual_free_thunk {

enum class Access : unsigned {
    arg_free_type_hi_read,
    arg_size_check_read,
    arg_free_type_read,
    nt_free_iat_read,
};

enum class Outcome : unsigned {
    invalid_release_size,
    succeeded,
    nt_failed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t bp = frame.prologue();
    const std::uint8_t type_hi = memory.load8(arg_free_type_hi_read, bp + 0x11u);
    if (frame.has_mem_release_bit(type_hi)) {
        const std::uint32_t sz = memory.load32(arg_size_check_read, bp + 0xcu);
        if (frame.is_nonzero_size(sz)) {
            frame.push_invalid_param_and_set_last_error(status_invalid_parameter, set_last_nt_error_target);
            frame.finish();
            return Outcome::invalid_release_size;
        }
    }

    const std::uint32_t free_type = memory.load32(arg_free_type_read, bp + 0x10u);
    frame.push_nt_free_args(free_type);
    const std::uint32_t nt_target = memory.load32(nt_free_iat_read, nt_free_iat_global);
    const std::uint32_t status = frame.call_nt_free(nt_target);
    if (frame.is_nt_error(status)) {
        frame.push_nt_status_and_set_last_error(status, set_last_nt_error_target);
        frame.finish();
        return Outcome::nt_failed;
    }

    frame.set_result_one();
    frame.finish();
    return Outcome::succeeded;
}

} // namespace win32_virtual_free_thunk
} // namespace halo2::native_win32_virtual_free_thunk
