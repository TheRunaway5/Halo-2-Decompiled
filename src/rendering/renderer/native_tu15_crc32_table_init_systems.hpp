#pragma once
// Native TU1.5 CRC32 IEEE 802.3 lookup table generator (166AE0).
// Fills a 256-entry uint32_t table at destination (EDX) using reflected
// polynomial 0xEDB88320 (8 bit shifts per byte index).
#include <cstdint>

namespace halo2::native_crc32_table_init {

inline constexpr std::uint32_t table_entries = 0x100u;
inline constexpr std::uint32_t bits_per_byte = 8u;
inline constexpr std::uint32_t crc32_polynomial = 0xedb88320u;

struct crc32_table_init {
    enum class Access : unsigned {
        table_entry_write,
    };

    enum class Outcome : unsigned {
        table_initialized,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t table_addr) {
        using enum Access;

        frame.enter_frame();
        std::uint32_t dst = table_addr;
        std::uint32_t idx = 0u;
        std::uint32_t remaining = table_entries;
        for (;;) {
            std::uint32_t entry = frame.begin_entry(idx);
            for (std::uint32_t bit = bits_per_byte; bit > 0u; --bit) {
                entry = frame.step_crc_bit(entry, crc32_polynomial);
            }
            memory.store32(table_entry_write, dst, entry);
            if (!frame.advance_outer(idx, dst, remaining)) {
                break;
            }
        }
        frame.finish();
        return Outcome::table_initialized;
    }
};

} // namespace halo2::native_crc32_table_init
