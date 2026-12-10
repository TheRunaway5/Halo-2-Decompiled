#pragma once
// Native TU1.5 AC97 channel DMA bus-master reset (38EFEA).
// Under lock (383D70/383D92), writes reset bit 2 to CR (0xFEC0010B+off), reads
// CR until reset bit clears, reprograms BDBAR (0xFEC00100+off) with channel's
// physical PRD base (+0x1C), restores SPDIF mode register 0xFEC0017C when
// channel->type == 1, and invokes 38EDF4 to reprogram CIV/LVI.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_reset_channel_dma {

struct Ac97ResetChannelLayout {
    std::uint32_t channel_type;
    std::uint32_t pad04[6];
    std::uint32_t prd_phys_addr;
    std::uint32_t ring_buffer;
    std::uint8_t packet_count;
    std::uint8_t current_index;
    std::uint16_t pad26;
    std::uint32_t spdif_mode;
};
static_assert(offsetof(Ac97ResetChannelLayout, channel_type) == 0x0u);
static_assert(offsetof(Ac97ResetChannelLayout, prd_phys_addr) == 0x1cu);
static_assert(offsetof(Ac97ResetChannelLayout, packet_count) == 0x24u);
static_assert(offsetof(Ac97ResetChannelLayout, current_index) == 0x25u);
static_assert(offsetof(Ac97ResetChannelLayout, spdif_mode) == 0x28u);

inline constexpr std::uint32_t kLockAcquireTarget = 0x383d70u;
inline constexpr std::uint32_t kLockReleaseTarget = 0x383d92u;
inline constexpr std::uint32_t kSetIndicesTarget = 0x38edf4u;
inline constexpr std::uint32_t kChannelMmioTable = 0x390b94u;
inline constexpr std::uint32_t kMmioBdbarBase = 0xfec00100u;
inline constexpr std::uint32_t kMmioCrBase = 0xfec0010bu;
inline constexpr std::uint32_t kMmioSpdifModeReg = 0xfec0017cu;

struct sound_ac97_reset_channel_dma {
    enum class Access : unsigned {
        lock_clr_r, lock_clr_w,
        type1_r, off1_r, mmio_cr_w,
        type2_r, off2_r, mmio_cr_r,
        prd_phys_r, mmio_bdbar_w,
        type3_r, spdif_mode_r, mmio_spdif_w,
        count_r, civ_r,
    };
    enum class Outcome : unsigned { reset_analog_channel, reset_spdif_channel };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t bp = port.prolog_frame();
        const std::uint32_t prev = memory.load32(lock_clr_r, bp - 4u);
        memory.store32(lock_clr_w, bp - 4u, port.zero_with_and(prev));
        const std::uint32_t ch = port.prolog_lock();

        const std::uint32_t t1 = memory.load32(type1_r, ch);
        const std::uint32_t off1 = memory.load32(off1_r, kChannelMmioTable + t1 * 4u);
        memory.store8(mmio_cr_w, kMmioCrBase + off1, 2u);

        const std::uint32_t t2 = memory.load32(type2_r, ch);
        const std::uint32_t off2 = memory.load32(off2_r, kChannelMmioTable + t2 * 4u);
        const std::uint8_t cr = std::uint8_t(memory.load8(mmio_cr_r, kMmioCrBase + off2));
        port.wait_reset_clear(cr);

        const std::uint32_t prd_phys = memory.load32(prd_phys_r, ch + 0x1cu);
        memory.store32(mmio_bdbar_w, kMmioBdbarBase + off2, prd_phys);

        const std::uint32_t t3 = memory.load32(type3_r, ch);
        Outcome out = Outcome::reset_analog_channel;
        if (port.is_spdif(t3)) {
            const std::uint32_t mode = memory.load32(spdif_mode_r, ch + 0x28u);
            memory.store32(mmio_spdif_w, kMmioSpdifModeReg, mode);
            out = Outcome::reset_spdif_channel;
        }

        port.zero_eax();
        (void)memory.load8(count_r, ch + 0x24u);
        port.push_set_indices_args1(ch);
        (void)memory.load8(civ_r, ch + 0x25u);
        port.call_set_indices();
        port.unlock_and_return();
        return out;
    }
};

} // namespace halo2::native_sound_ac97_reset_channel_dma
