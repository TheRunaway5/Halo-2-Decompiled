#pragma once
// Native TU1.5 startup sound tracker table allocator (223EA0).
// Allocates a 0x10-entry datum table (stride 0x14) via 11F5E0, stores the table
// pointer at 0x52D670, enables its active flag (+0x29) and resets it via 16E600,
// and returns whether the table pointer is non-null in AL.
#include <cstddef>
#include <cstdint>

namespace halo2::native_startup_sound_alloc_tracker_table {

struct SoundDatumTableHeader {
    std::byte pad0[0x29];
    std::uint8_t active;
};
static_assert(offsetof(SoundDatumTableHeader, active) == 0x29u);

struct startup_sound_alloc_tracker_table {
    static constexpr std::uint32_t table_global = 0x52d670u;
    static constexpr std::uint32_t table_name = 0x463394u;
    static constexpr std::uint32_t entry_count = 0x10u;
    static constexpr std::uint32_t entry_stride = 0x14u;
    static constexpr std::uint32_t alloc_table_target = 0x11f5e0u;
    static constexpr std::uint32_t reset_table_target = 0x16e600u;

    enum class Access : unsigned {
        table_ptr_write,
        table_active_write,
        table_ptr_reload,
    };

    enum class Outcome : unsigned {
        alloc_failed,
        allocated_and_reset,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        std::uint32_t table = port.call_alloc_table(entry_count, table_name, entry_stride, alloc_table_target);
        const bool ok = port.is_nonzero32(table);
        memory.store32(table_ptr_write, table_global, table);

        Outcome outcome = Outcome::alloc_failed;
        if (ok) {
            outcome = Outcome::allocated_and_reset;
            port.push_esi_and_set(table);
            memory.store8(table_active_write, table + std::uint32_t(offsetof(SoundDatumTableHeader, active)), 1u);
            port.call_reset_table(reset_table_target);
            table = memory.load32(table_ptr_reload, table_global);
            port.pop_esi();
        }

        port.finish(table);
        return outcome;
    }
};
} // namespace halo2::native_startup_sound_alloc_tracker_table
