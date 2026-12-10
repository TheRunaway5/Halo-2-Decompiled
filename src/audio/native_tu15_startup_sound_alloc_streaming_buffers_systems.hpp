#pragma once
// Native TU1.5 startup sound streaming buffers allocator (2131B0).
// Bumps the global sound arena cursor (0x4F2950/0x4F2954) by 0x1880 bytes for
// the primary buffer (0x52BE94), then allocates a matching 0x1880-byte virtual
// buffer via 33B3AC (reporting failure via 2DBC2E) and stores it at 0x52BE98/0x52BE90.
#include <cstdint>

namespace halo2::native_startup_sound_alloc_streaming_buffers {

struct startup_sound_alloc_streaming_buffers {
    static constexpr std::uint32_t arena_base_global = 0x4f2950u;
    static constexpr std::uint32_t arena_offset_global = 0x4f2954u;
    static constexpr std::uint32_t arena_tag_global = 0x4f295cu;
    static constexpr std::uint32_t primary_ptr_global = 0x52be94u;
    static constexpr std::uint32_t secondary_a_global = 0x52be98u;
    static constexpr std::uint32_t secondary_b_global = 0x52be90u;
    static constexpr std::uint32_t alloc_size = 0x1880u;
    static constexpr std::uint32_t alloc_flags = 0x101000u;
    static constexpr std::uint32_t account_target = 0x166a80u;
    static constexpr std::uint32_t virtual_alloc_target = 0x33b3acu;
    static constexpr std::uint32_t error_report_target = 0x2dbc2eu;

    enum class Access : unsigned {
        arena_offset_read,
        arena_base_read,
        arena_offset_write,
        local_size_write,
        primary_ptr_write,
        secondary_a_write,
        secondary_b_write,
    };

    enum class Outcome : unsigned {
        allocated_ok,
        alloc_failed_reported,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.push_ecx();
        const std::uint32_t off = memory.load32(arena_offset_read, arena_offset_global);
        const std::uint32_t base = memory.load32(arena_base_read, arena_base_global);
        port.push_esi();
        const std::uint32_t primary = port.compute_ptr_and_advance(off, base, alloc_size);
        port.push_edi();
        memory.store32(arena_offset_write, arena_offset_global, off + alloc_size);
        const std::uint32_t local_size_addr = port.prepare_account_call(arena_tag_global);
        memory.store32(local_size_write, local_size_addr, alloc_size);
        port.call_account(account_target);

        port.push_virtual_alloc_args(alloc_flags, alloc_size);
        memory.store32(primary_ptr_write, primary_ptr_global, primary);
        const std::uint32_t secondary = port.call_virtual_alloc(virtual_alloc_target);

        Outcome outcome = Outcome::allocated_ok;
        if (port.is_zero_esi(secondary)) {
            outcome = Outcome::alloc_failed_reported;
            port.call_error_report(error_report_target);
        }

        port.pop_edi();
        memory.store32(secondary_a_write, secondary_a_global, secondary);
        memory.store32(secondary_b_write, secondary_b_global, secondary);
        port.finish();
        return outcome;
    }
};
} // namespace halo2::native_startup_sound_alloc_streaming_buffers
