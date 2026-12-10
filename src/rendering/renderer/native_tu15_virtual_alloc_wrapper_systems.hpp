#pragma once
// Native TU1.5 Xbox VirtualAlloc wrapper (33B3AC).
// Forwards (base_io, 0, size_io, alloc_type, protect) to NtAllocateVirtualMemory
// via kernel import 0x41B6D4. On non-negative NTSTATUS returns the committed
// base address from base_io; on negative NTSTATUS reports the status to
// 0x2DBC84 and returns 0.
#include <cstdint>

namespace halo2::native_virtual_alloc_wrapper {

inline constexpr std::uint32_t nt_alloc_vm_import_global = 0x41b6d4u;
inline constexpr std::uint32_t set_last_ntstatus_target = 0x2dbc84u;
inline constexpr std::uint32_t zero_bits_arg = 0u;
inline constexpr std::uint32_t stack_cleanup_bytes = 16u;

struct virtual_alloc_wrapper {
    enum class Access : unsigned {
        protect_arg_read,
        alloc_type_arg_read,
        nt_alloc_import_read,
        base_out_read,
    };

    enum class Outcome : unsigned {
        allocated,
        failed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.enter_frame();
        const std::uint32_t protect = memory.load32(protect_arg_read, frame.ebp_offset(0x14u));
        frame.push_protect_and_size_ptr(protect);
        const std::uint32_t alloc_type = memory.load32(alloc_type_arg_read, frame.ebp_offset(0x10u));
        frame.push_type_and_base_ptr(alloc_type);

        const std::uint32_t target = memory.load32(nt_alloc_import_read, nt_alloc_vm_import_global);
        const std::uint32_t status = frame.call_nt_alloc(target);
        if (!frame.status_failed(status)) {
            (void)memory.load32(base_out_read, frame.ebp_offset(0x8u));
            frame.leave_frame();
            return Outcome::allocated;
        }
        frame.call_set_last_error(status);
        frame.leave_frame();
        return Outcome::failed;
    }
};

} // namespace halo2::native_virtual_alloc_wrapper
