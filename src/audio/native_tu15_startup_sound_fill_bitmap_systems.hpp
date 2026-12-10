#pragma once
// Native TU1.5 startup sound bitmap fill helper (12DAD0).
// Replicates fill byte AL across 32 bits and fills ((bit_count + 31) >> 5) dwords
// starting at EDX (direction-flag aware), matching rep stosd / rep stosb.
#include <cstdint>

namespace halo2::native_startup_sound_fill_bitmap {

struct startup_sound_fill_bitmap {
    enum class Access : unsigned {
        dword_fill_write,
        byte_fill_write,
    };

    enum class Outcome : unsigned {
        empty_bitmap,
        filled_bitmap,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        std::uint32_t dest = 0u;
        std::uint32_t fill_dword = 0u;
        std::uint32_t dwords = 0u;
        std::uint32_t total_bytes = 0u;
        port.prepare_fill(dest, fill_dword, dwords, total_bytes);

        Outcome outcome = (dwords == 0u) ? Outcome::empty_bitmap : Outcome::filled_bitmap;
        const std::uint32_t step4 = port.df_set() ? 0xfffffffcu : 4u;
        for (std::uint32_t i = 0u; i < dwords; ++i) {
            memory.store32(dword_fill_write, dest, fill_dword);
            dest = port.step_stosd(dest, step4);
        }

        const std::uint32_t tail_bytes = port.compute_tail_bytes(total_bytes);
        const std::uint32_t step1 = port.df_set() ? 0xffffffffu : 1u;
        for (std::uint32_t i = 0u; i < tail_bytes; ++i) {
            memory.store8(byte_fill_write, dest, std::uint8_t(fill_dword));
            dest = port.step_stosb(dest, step1);
        }

        port.finish();
        return outcome;
    }
};
} // namespace halo2::native_startup_sound_fill_bitmap
