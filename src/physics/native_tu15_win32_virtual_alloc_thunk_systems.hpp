#pragma once
// Native TU1.5 Win32 VirtualAlloc thunk (33785C).
// Pure logic: forwards (base, size, alloc_type, protect) to the IAT NtAllocateVirtualMemory
// target at 0x417C34; on non-negative NTSTATUS returns the updated base pointer, otherwise
// calls BaseSetLastNTError (0x2D81D4) and returns null.
#include <cstddef>
#include <cstdint>

namespace halo2::native_win32_virtual_alloc_thunk {

inline constexpr std::uint32_t nt_alloc_iat_global = 0x41b6d4u;
inline constexpr std::uint32_t set_last_nt_error_target = 0x2dbc84u;
inline constexpr std::uint32_t zero_bits_arg = 0x0u;
inline constexpr std::uint32_t ret_pop_bytes = 16u;

namespace win32_virtual_alloc_thunk {

enum class Access : unsigned {
    arg_protect_read,
    arg_alloc_type_read,
    nt_alloc_iat_read,
    out_base_addr_read,
};

enum class Outcome : unsigned {
    succeeded,
    failed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t bp = frame.prologue();
    const std::uint32_t protect = memory.load32(arg_protect_read, bp + 0x14u);
    frame.push_protect_and_lea_size(protect);
    const std::uint32_t alloc_type = memory.load32(arg_alloc_type_read, bp + 0x10u);
    frame.push_alloc_args(alloc_type, zero_bits_arg);
    const std::uint32_t nt_target = memory.load32(nt_alloc_iat_read, nt_alloc_iat_global);
    const std::uint32_t status = frame.call_nt_alloc(nt_target);
    if (frame.is_nt_error(status)) {
        frame.call_set_last_error_and_zero(status, set_last_nt_error_target);
        frame.finish();
        return Outcome::failed;
    }
    (void)memory.load32(out_base_addr_read, bp + 0x8u);
    frame.finish();
    return Outcome::succeeded;
}

} // namespace win32_virtual_alloc_thunk
} // namespace halo2::native_win32_virtual_alloc_thunk
