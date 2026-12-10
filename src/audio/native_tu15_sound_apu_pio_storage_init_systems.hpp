#pragma once
// Native TU1.5 sound APU PIO storage initializer (38E0CE).
// Polls APU FIFO readiness ([0xFE820010] & ~3 >= 0x20), initializes the 256
// voice-table index fields ([base + i*0x80 + 0x7C] = i for base=[0x391390]),
// programs APU DMA/scratch/mixbin PIO registers via pio_action, packs the
// four 5-bit mixbin indices from [0x38F988] (+0x18/+0x10/+0x08/+0x00) into
// 0xFE8202C0, and returns S_OK (0).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_apu_pio_storage_init {

inline constexpr std::uint32_t apu_fifo_status_mmio = 0xfe820010u;
inline constexpr std::uint32_t apu_fifo_mask = 0xfffffffcu;
inline constexpr std::uint32_t apu_fifo_ready_min = 0x20u;

inline constexpr std::uint32_t voice_table_ptr_global = 0x391390u;
inline constexpr std::uint32_t voice_record_stride = 0x80u;
inline constexpr std::uint32_t voice_table_bytes = 0x8000u;
inline constexpr std::uint32_t voice_index_offset = 0x7cu;

inline constexpr std::uint32_t dma_gp_base_global = 0x391394u;
inline constexpr std::uint32_t dma_ep_base_global = 0x3913d4u;
inline constexpr std::uint32_t dma_ep_end_global = 0x3913e4u;
inline constexpr std::uint32_t dma_gp_scratch_global = 0x3913b4u;
inline constexpr std::uint32_t dma_gp_end_global = 0x3913c4u;
inline constexpr std::uint32_t dma_vp_base_global = 0x3913a4u;
inline constexpr std::uint32_t dma_fifo_global = 0x391414u;
inline constexpr std::uint32_t mixbin_table_ptr_global = 0x38f988u;

inline constexpr std::uint32_t pio_gp_base_mmio = 0xfe80202cu;
inline constexpr std::uint32_t pio_ep_base_mmio = 0xfe802038u;
inline constexpr std::uint32_t pio_ep_end_mmio = 0xfe80203cu;
inline constexpr std::uint32_t pio_gp_scratch_mmio = 0xfe802030u;
inline constexpr std::uint32_t pio_gp_end_mmio = 0xfe802034u;
inline constexpr std::uint32_t pio_vp_base_mmio = 0xfe80115cu;

inline constexpr std::uint32_t pio_limit_a_mmio = 0xfe8202a4u;
inline constexpr std::uint32_t pio_limit_b_mmio = 0xfe8202b0u;
inline constexpr std::uint32_t pio_limit_c_mmio = 0xfe8202a0u;
inline constexpr std::uint32_t pio_limit_d_mmio = 0xfe8202a8u;
inline constexpr std::uint32_t pio_limit_e_mmio = 0xfe8202acu;
inline constexpr std::uint32_t pio_fifo_limit_mmio = 0xfe820804u;
inline constexpr std::uint32_t pio_fifo_base_mmio = 0xfe820808u;
inline constexpr std::uint32_t pio_mixbin_pack_mmio = 0xfe8202c0u;

inline constexpr std::uint32_t pio_limit_mask_val = 0xfffu;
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

struct sound_apu_pio_storage_init {
    enum class Access : unsigned {
        fifo_status_read,
        voice_table_ptr_read,
        voice_index_write,
        dma_gp_base_read,
        dma_ep_base_read,
        dma_ep_end_read,
        dma_gp_scratch_read,
        dma_gp_end_read,
        dma_vp_base_read,
        dma_fifo_read,
        mixbin_ptr_read,
        mixbin_slot3_read,
        mixbin_slot2_read,
        mixbin_slot1_read,
        mixbin_slot0_read,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        for (;;) {
            const std::uint32_t status = memory.load32(fifo_status_read, apu_fifo_status_mmio);
            if (frame.fifo_is_ready(status, apu_fifo_mask, apu_fifo_ready_min)) {
                break;
            }
        }

        frame.init_voice_loop();
        std::uint32_t byte_off = 0u;
        std::uint32_t idx = 0u;
        for (;;) {
            const std::uint32_t base = memory.load32(voice_table_ptr_read, voice_table_ptr_global);
            const std::uint32_t idx16 = frame.mask_voice_index(idx);
            memory.store32(voice_index_write, base + byte_off + voice_index_offset, idx16);
            if (!frame.advance_voice_loop(byte_off, idx, voice_record_stride, voice_table_bytes)) {
                break;
            }
        }

        const std::uint32_t gp_base = memory.load32(dma_gp_base_read, dma_gp_base_global);
        frame.pio_write(0x38e104u, pio_gp_base_mmio, gp_base);
        const std::uint32_t ep_base = memory.load32(dma_ep_base_read, dma_ep_base_global);
        frame.pio_write(0x38e10eu, pio_ep_base_mmio, ep_base);
        const std::uint32_t ep_end = memory.load32(dma_ep_end_read, dma_ep_end_global);
        frame.pio_write(0x38e118u, pio_ep_end_mmio, ep_end);
        const std::uint32_t gp_scr = memory.load32(dma_gp_scratch_read, dma_gp_scratch_global);
        frame.pio_write(0x38e122u, pio_gp_scratch_mmio, gp_scr);
        const std::uint32_t gp_end = memory.load32(dma_gp_end_read, dma_gp_end_global);
        frame.pio_write(0x38e12cu, pio_gp_end_mmio, gp_end);
        const std::uint32_t vp_base = memory.load32(dma_vp_base_read, dma_vp_base_global);
        frame.pio_write(0x38e136u, pio_vp_base_mmio, vp_base);

        frame.set_eax_const(pio_limit_mask_val);
        frame.pio_write(0x38e140u, pio_limit_a_mmio, pio_limit_mask_val);
        frame.pio_write(0x38e145u, pio_limit_b_mmio, pio_limit_mask_val);
        frame.pio_write(0x38e14au, pio_limit_c_mmio, pio_limit_mask_val);
        frame.pio_write(0x38e14fu, pio_limit_d_mmio, pio_limit_mask_val);
        frame.pio_write(0x38e154u, pio_limit_e_mmio, pio_limit_mask_val);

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
        return Outcome::initialized;
    }
};

} // namespace halo2::native_sound_apu_pio_storage_init
