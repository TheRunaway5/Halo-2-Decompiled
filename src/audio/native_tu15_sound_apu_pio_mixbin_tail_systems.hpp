#pragma once
// Native TU1.5 sound APU PIO mixbin-tail initializer (38E159).
// Tail entry point of 38E0CE: writes the APU FIFO limit (0x7FF -> 0xFE820804),
// programs FIFO base ([0x391414] -> 0xFE820808), packs the four 5-bit mixbin
// indices from [0x38F988] (+0x18/+0x10/+0x08/+0x00) into 0xFE8202C0, pops
// saved ESI, and returns S_OK (0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_apu_pio_mixbin_tail {

inline constexpr std::uint32_t dma_fifo_global = 0x391414u;
inline constexpr std::uint32_t mixbin_table_ptr_global = 0x38f988u;

inline constexpr std::uint32_t pio_fifo_limit_mmio = 0xfe820804u;
inline constexpr std::uint32_t pio_fifo_base_mmio = 0xfe820808u;
inline constexpr std::uint32_t pio_mixbin_pack_mmio = 0xfe8202c0u;

inline constexpr std::uint32_t pio_fifo_limit_val = 0x7ffu;
inline constexpr std::uint32_t mixbin_index_mask = 0x1fu;

struct MixbinRouteTableLayout {
    std::uint32_t slot0; // +0x00
    std::byte pad_04[0x04u];
    std::uint32_t slot1; // +0x08
    std::byte pad_0c[0x04u];
    std::uint32_t slot2; // +0x10
    std::byte pad_14[0x04u];
    std::uint32_t slot3; // +0x18
};
static_assert(offsetof(MixbinRouteTableLayout, slot0) == 0x00u);
static_assert(offsetof(MixbinRouteTableLayout, slot1) == 0x08u);
static_assert(offsetof(MixbinRouteTableLayout, slot2) == 0x10u);
static_assert(offsetof(MixbinRouteTableLayout, slot3) == 0x18u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_apu_pio_mixbin_tail {
    enum class Access : unsigned {
        dma_fifo_read,
        mixbin_ptr_read,
        mixbin_slot3_read,
        mixbin_slot2_read,
        mixbin_slot1_read,
        mixbin_slot0_read,
    };

    enum class Outcome : unsigned {
        configured,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.pio_write(0x38e159u, pio_fifo_limit_mmio, pio_fifo_limit_val);
        const std::uint32_t fifo_base = memory.load32(dma_fifo_read, dma_fifo_global);
        frame.pio_write(0x38e168u, pio_fifo_base_mmio, fifo_base);

        const std::uint32_t mix_tbl = memory.load32(mixbin_ptr_read, mixbin_table_ptr_global);
        const std::uint32_t s3 = memory.load32(mixbin_slot3_read, at(mix_tbl, offsetof(MixbinRouteTableLayout, slot3)));
        const std::uint32_t s2 = memory.load32(mixbin_slot2_read, at(mix_tbl, offsetof(MixbinRouteTableLayout, slot2)));
        frame.pack_hi_pair(s3, s2, mixbin_index_mask);
        const std::uint32_t s1 = memory.load32(mixbin_slot1_read, at(mix_tbl, offsetof(MixbinRouteTableLayout, slot1)));
        const std::uint32_t s0 = memory.load32(mixbin_slot0_read, at(mix_tbl, offsetof(MixbinRouteTableLayout, slot0)));
        const std::uint32_t packed = frame.pack_lo_pair(s1, s0);
        frame.pio_write(0x38e197u, pio_mixbin_pack_mmio, packed);

        frame.finish();
        return Outcome::configured;
    }
};

} // namespace halo2::native_sound_apu_pio_mixbin_tail
