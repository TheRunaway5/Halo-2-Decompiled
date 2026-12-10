#pragma once
// Native TU1.5 startup sound datum table allocator (11F5E0).
// Computes 4-byte-aligned datum table storage size (0x4C header + count * stride
// + bitmap dwords), bumps the startup sound arena (0x51DB00/0x51DB04), accounts
// via 0x166A80, initializes the datum table via 0x16E450, and returns the pointer.
#include <cstdint>

namespace halo2::native_startup_sound_alloc_datum_table {

struct startup_sound_alloc_datum_table {
    static constexpr std::uint32_t arena_base_global = 0x51db00u;
    static constexpr std::uint32_t arena_offset_global = 0x51db04u;
    static constexpr std::uint32_t arena_tag_global = 0x51db08u;
    static constexpr std::uint32_t allocator_global = 0x474cbcu;
    static constexpr std::uint32_t datum_header_bytes = 0x4cu;
    static constexpr std::uint32_t account_target = 0x166a80u;
    static constexpr std::uint32_t init_table_target = 0x16e450u;
    static constexpr std::uint32_t pop_bytes = 8u;

    enum class Access : unsigned {
        arena_offset_read,
        arena_base_read,
        arg_stride_read,
        alloc_size_slot_write,
        arena_offset_write,
        allocator_read,
        arg_name_read,
    };

    enum class Outcome : unsigned {
        allocated,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t count = port.eax_val();
        const std::uint32_t off = memory.load32(arena_offset_read, arena_offset_global);
        port.push_ebx_and_save_count(count);
        const std::uint32_t base = memory.load32(arena_base_read, arena_base_global);
        port.push_ebp();
        const std::uint32_t stride = memory.load32(arg_stride_read, port.esp_val() + 0x10u);
        port.push_esi_edi();

        std::uint32_t alloc_bytes = 0u;
        std::uint32_t new_off = 0u;
        const std::uint32_t aligned_ptr = port.compute_aligned_alloc(
            count, stride, base, off, datum_header_bytes, alloc_bytes, new_off);

        memory.store32(alloc_size_slot_write, port.esp_val() + 0x18u, alloc_bytes);
        port.prepare_account_call(arena_tag_global);
        memory.store32(arena_offset_write, arena_offset_global, new_off);
        port.call_account(account_target);

        const std::uint32_t allocator = memory.load32(allocator_read, allocator_global);
        const std::uint32_t name = memory.load32(arg_name_read, port.esp_val() + 0x14u);
        port.call_init_table(allocator, name, aligned_ptr, stride, init_table_target);

        port.finish(aligned_ptr, pop_bytes);
        return Outcome::allocated;
    }
};
} // namespace halo2::native_startup_sound_alloc_datum_table
