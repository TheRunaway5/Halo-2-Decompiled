#pragma once
// Native TU1.5 AC97 channel DMA start (38F0AA).
// Under lock (383D70/383D92), if SR (0xFEC00106+off) bit 0 (DCH halted) is set,
// resets DMA via 38EFEA; if initial_byte_offset != -1, programs PICB via
// 38EEB5; then writes 0x1D (RPBM|IOCE|LVBIE|FEIE) via cold-start write-only
// store to CR (0xFEC0010B+off).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_start_channel_dma {

struct Ac97StartChannelLayout {
    std::uint32_t channel_type;
};
static_assert(offsetof(Ac97StartChannelLayout, channel_type) == 0x0u);

inline constexpr std::uint32_t kLockAcquireTarget = 0x383d70u;
inline constexpr std::uint32_t kLockReleaseTarget = 0x383d92u;
inline constexpr std::uint32_t kResetDmaTarget = 0x38efeau;
inline constexpr std::uint32_t kAdjustLenTarget = 0x38eeb5u;
inline constexpr std::uint32_t kChannelMmioTable = 0x390b94u;
inline constexpr std::uint32_t kMmioSrBase = 0xfec00106u;
inline constexpr std::uint32_t kMmioCrBase = 0xfec0010bu;
inline constexpr std::uint8_t kCrStartValue = 0x1du;

struct sound_ac97_start_channel_dma {
    enum class Access : unsigned {
        lock_clr_r, lock_clr_w,
        type1_r, off1_r, mmio_sr_r,
        offset_cmp_r, offset_push_r,
        type2_r, off2_r,
    };
    enum class Outcome : unsigned {
        running_no_offset, halted_no_offset, running_with_offset, halted_with_offset,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t bp = port.prolog_frame();
        const std::uint32_t prev = memory.load32(lock_clr_r, bp - 4u);
        memory.store32(lock_clr_w, bp - 4u, port.zero_with_and(prev));
        const std::uint32_t ch = port.prolog_lock();

        const std::uint32_t t1 = memory.load32(type1_r, ch);
        const std::uint32_t off1 = memory.load32(off1_r, kChannelMmioTable + t1 * 4u);
        const std::uint8_t sr = std::uint8_t(memory.load8(mmio_sr_r, kMmioSrBase + off1));
        const bool was_halted = port.test_halted(sr);
        if (was_halted) port.call_reset_dma(ch);

        const std::uint32_t off_arg = memory.load32(offset_cmp_r, bp + 8u);
        const bool has_offset = port.check_has_offset(off_arg);
        if (has_offset) {
            const std::uint32_t arg_val = memory.load32(offset_push_r, bp + 8u);
            port.call_adjust_len(ch, arg_val);
        }

        const std::uint32_t t2 = memory.load32(type2_r, ch);
        const std::uint32_t off2 = memory.load32(off2_r, kChannelMmioTable + t2 * 4u);
        port.prep_unlock();
        port.cold_start_cr(kMmioCrBase + off2, kCrStartValue);
        port.unlock_and_return();

        if (was_halted && has_offset) return Outcome::halted_with_offset;
        if (was_halted) return Outcome::halted_no_offset;
        if (has_offset) return Outcome::running_with_offset;
        return Outcome::running_no_offset;
    }
};

} // namespace halo2::native_sound_ac97_start_channel_dma
