#pragma once
// Native TU1.5 startup sound platform voice table allocator (2247B0).
// Reads signed 16-bit entry count from [config + 0xC], allocates a datum table
// (stride 0x6C) via 11F5E0, stores the pointer at 0x50EBEC, enables its active
// flag (+0x29) and resets it via 16E600 if non-null, returning 1 or 0 in AL.
#include <cstddef>
#include <cstdint>

namespace halo2::native_startup_sound_alloc_platform_table {

struct SoundPlatformConfig {
    std::byte pad0[0xc];
    std::int16_t voice_count;
};
static_assert(offsetof(SoundPlatformConfig, voice_count) == 0xcu);

struct SoundDatumTableHeader {
    std::byte pad0[0x29];
    std::uint8_t active;
};
static_assert(offsetof(SoundDatumTableHeader, active) == 0x29u);

struct startup_sound_alloc_platform_table {
    static constexpr std::uint32_t table_global = 0x50ebecu;
    static constexpr std::uint32_t table_name = 0x4633a4u;
    static constexpr std::uint32_t entry_stride = 0x6cu;
    static constexpr std::uint32_t alloc_table_target = 0x11f5e0u;
    static constexpr std::uint32_t reset_table_target = 0x16e600u;

    enum class Access : unsigned {
        config_count_read,
        table_ptr_write,
        table_active_write,
    };

    enum class Outcome : unsigned {
        alloc_failed,
        allocated_and_reset,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t config = port.eax_val();
        const std::uint16_t raw_count = memory.load16(
            config_count_read, config + std::uint32_t(offsetof(SoundPlatformConfig, voice_count)));
        const std::uint32_t table = port.call_alloc_table(raw_count, table_name, entry_stride, alloc_table_target);
        const bool ok = port.is_nonzero32(table);
        memory.store32(table_ptr_write, table_global, table);

        if (!ok) {
            port.finish_failed();
            return Outcome::alloc_failed;
        }

        port.push_esi_and_set(table);
        memory.store8(table_active_write, table + std::uint32_t(offsetof(SoundDatumTableHeader, active)), 1u);
        port.call_reset_table(reset_table_target);
        port.finish_ok();
        return Outcome::allocated_and_reset;
    }
};
} // namespace halo2::native_startup_sound_alloc_platform_table
