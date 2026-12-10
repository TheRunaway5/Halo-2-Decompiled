#pragma once
// Native TU1.5 startup sound ambient state arena allocator (1563A0).
// Bumps the global sound arena cursor (0x4F2950/0x4F2954) by 0x2B0 bytes,
// records allocation accounting via 0x166A80, and stores the pointer at 0x51DF5C.
#include <cstdint>

namespace halo2::native_startup_sound_alloc_ambient_state {

struct startup_sound_alloc_ambient_state {
    static constexpr std::uint32_t arena_base_global = 0x4f2950u;
    static constexpr std::uint32_t arena_offset_global = 0x4f2954u;
    static constexpr std::uint32_t arena_tag_global = 0x4f295cu;
    static constexpr std::uint32_t output_ptr_global = 0x51df5cu;
    static constexpr std::uint32_t alloc_size = 0x2b0u;
    static constexpr std::uint32_t account_target = 0x166a80u;

    enum class Access : unsigned {
        arena_offset_read,
        arena_base_read,
        arena_offset_write,
        local_size_write,
        output_ptr_write,
    };

    enum class Outcome : unsigned {
        allocated,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.push_ecx();
        const std::uint32_t off = memory.load32(arena_offset_read, arena_offset_global);
        const std::uint32_t base = memory.load32(arena_base_read, arena_base_global);
        port.push_esi();
        const std::uint32_t ptr = port.compute_ptr_and_advance(off, base, alloc_size);
        port.push_edi();
        memory.store32(arena_offset_write, arena_offset_global, off + alloc_size);
        const std::uint32_t local_size_addr = port.prepare_account_call(arena_tag_global);
        memory.store32(local_size_write, local_size_addr, alloc_size);
        port.call_account(account_target);
        port.pop_edi();
        memory.store32(output_ptr_write, output_ptr_global, ptr);
        port.finish();
        return Outcome::allocated;
    }
};
} // namespace halo2::native_startup_sound_alloc_ambient_state
