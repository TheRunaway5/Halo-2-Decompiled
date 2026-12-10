#pragma once
// Native TU1.5 startup sound dialog storage allocator (18B5C0).
// Allocates a 0x60CC-byte dialog datum table through the global allocator vtable
// at 0x51DF2C, initializes it via 0x16E450 and sets bit 2 at +0x2A if non-null,
// stores it at 0x4F9B5C, then bumps the sound arena by 0x244 bytes into 0x4F9B58.
#include <cstddef>
#include <cstdint>

namespace halo2::native_startup_sound_alloc_dialog_storage {

struct AllocatorObject {
    std::uint32_t vtable;
};
static_assert(offsetof(AllocatorObject, vtable) == 0x0u);

struct SoundDatumTableHeader {
    std::byte pad0[0x2a];
    std::uint8_t flags;
};
static_assert(offsetof(SoundDatumTableHeader, flags) == 0x2au);

struct startup_sound_alloc_dialog_storage {
    static constexpr std::uint32_t allocator_global = 0x51df2cu;
    static constexpr std::uint32_t dialog_table_global = 0x4f9b5cu;
    static constexpr std::uint32_t dialog_state_global = 0x4f9b58u;
    static constexpr std::uint32_t arena_base_global = 0x4f2950u;
    static constexpr std::uint32_t arena_offset_global = 0x4f2954u;
    static constexpr std::uint32_t arena_tag_global = 0x4f295cu;
    static constexpr std::uint32_t dialog_table_bytes = 0x60ccu;
    static constexpr std::uint32_t dialog_table_name = 0x45f928u;
    static constexpr std::uint32_t dialog_entry_stride = 0x18u;
    static constexpr std::uint32_t dialog_entry_count = 0x400u;
    static constexpr std::uint32_t dialog_state_bytes = 0x244u;
    static constexpr std::uint32_t init_table_target = 0x16e450u;
    static constexpr std::uint32_t account_target = 0x166a80u;

    enum class Access : unsigned {
        allocator_ptr_read,
        allocator_vtable_read,
        vtable_alloc_fn_read,
        table_flags_read,
        table_flags_write,
        arena_offset_read,
        arena_base_read,
        dialog_table_write,
        arena_offset_write,
        local_size_write,
        dialog_state_write,
    };

    enum class Outcome : unsigned {
        dialog_table_null,
        dialog_table_initialized,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        port.push_ecx();
        const std::uint32_t allocator = memory.load32(allocator_ptr_read, allocator_global);
        const std::uint32_t vtable = memory.load32(
            allocator_vtable_read, allocator + std::uint32_t(offsetof(AllocatorObject, vtable)));
        port.push_esi_edi_and_alloc_arg(dialog_table_bytes, allocator);
        const std::uint32_t alloc_fn = memory.load32(vtable_alloc_fn_read, vtable);
        const std::uint32_t table = port.call_vtable_alloc(alloc_fn);

        Outcome outcome = Outcome::dialog_table_null;
        if (port.is_nonzero_esi(table)) {
            outcome = Outcome::dialog_table_initialized;
            port.call_init_table(
                allocator, dialog_table_name, table, dialog_entry_stride, dialog_entry_count, init_table_target);
            const std::uint32_t flag_addr = table + std::uint32_t(offsetof(SoundDatumTableHeader, flags));
            const std::uint8_t cur = memory.load8(table_flags_read, flag_addr);
            const std::uint8_t updated = port.or_byte_flag(cur, 4u);
            memory.store8(table_flags_write, flag_addr, updated);
            port.pop_ebx();
        }

        const std::uint32_t off = memory.load32(arena_offset_read, arena_offset_global);
        const std::uint32_t base = memory.load32(arena_base_read, arena_base_global);
        memory.store32(dialog_table_write, dialog_table_global, table);
        const std::uint32_t state_ptr = port.compute_state_ptr_and_advance(off, base, dialog_state_bytes);
        memory.store32(arena_offset_write, arena_offset_global, off + dialog_state_bytes);
        const std::uint32_t local_size_addr = port.prepare_account_call(arena_tag_global);
        memory.store32(local_size_write, local_size_addr, dialog_state_bytes);
        port.call_account(account_target);
        port.pop_edi();
        memory.store32(dialog_state_write, dialog_state_global, state_ptr);
        port.finish();
        return outcome;
    }
};
} // namespace halo2::native_startup_sound_alloc_dialog_storage
