#pragma once
// Native TU1.5 AC97 channel descriptor index programmer (38EDF4).
// Under lock (383D70/383D92), normalizes CIV (start) and LVI (start+count-1)
// by bitmask & 0x1F when channel flag bit 0 is set, or modulo count otherwise
// (or both 0 when count == 0). Conditionally writes MMIO CIV (0xFEC00104+off)
// and LVI (0xFEC00105+off) and caches civ (+0x25) and count (+0x24).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_set_channel_indices {

struct Ac97ChannelLayout {
    std::uint32_t channel_type;
    std::uint32_t pad04[2];
    std::uint32_t flags;
    std::uint32_t pad10[5];
    std::uint8_t packet_count;
    std::uint8_t current_index;
};
static_assert(offsetof(Ac97ChannelLayout, channel_type) == 0x0u);
static_assert(offsetof(Ac97ChannelLayout, flags) == 0xcu);
static_assert(offsetof(Ac97ChannelLayout, packet_count) == 0x24u);
static_assert(offsetof(Ac97ChannelLayout, current_index) == 0x25u);

inline constexpr std::uint32_t kLockAcquireTarget = 0x383d70u;
inline constexpr std::uint32_t kLockReleaseTarget = 0x383d92u;
inline constexpr std::uint32_t kChannelMmioTable = 0x390b94u;
inline constexpr std::uint32_t kMmioCivBase = 0xfec00104u;
inline constexpr std::uint32_t kMmioLviBase = 0xfec00105u;

struct sound_ac97_set_channel_indices {
    enum class Access : unsigned {
        lock_clr_r, lock_clr_w,
        count_chk_r, start_r, count_add_r, flags_r, count_div_r,
        write_civ_r, civ_type_r, civ_off_r, mmio_civ_w,
        write_lvi_r, lvi_type_r, lvi_off_r, mmio_lvi_w,
        count_final_r, cache_civ_w, cache_count_w,
    };
    enum class Outcome : unsigned {
        zero_count_no_mmio,
        masked_ring_both_mmio,
        modulo_ring_civ_only,
        modulo_ring_lvi_only,
    };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t bp = port.prolog_frame();
        const std::uint32_t prev = memory.load32(lock_clr_r, bp - 4u);
        memory.store32(lock_clr_w, bp - 4u, port.zero_with_and(prev));
        const std::uint32_t ch = port.prolog_lock();

        const std::uint8_t count_chk = std::uint8_t(memory.load8(count_chk_r, bp + 0xcu));
        std::uint8_t civ = 0u, lvi = 0u;
        bool was_zero = false, was_masked = false;
        if (port.check_count_zero(count_chk)) {
            was_zero = true;
            port.zero_civ_lvi();
        } else {
            civ = std::uint8_t(memory.load8(start_r, bp + 8u));
            const std::uint8_t cnt = std::uint8_t(memory.load8(count_add_r, bp + 0xcu));
            lvi = port.compute_raw_lvi(civ, cnt);
            const std::uint8_t fl = std::uint8_t(memory.load8(flags_r, ch + 0xcu));
            if (port.check_power_of_two_ring(fl)) {
                was_masked = true;
                port.mask_civ_lvi(civ, lvi);
            } else {
                port.prep_modulo(civ);
                const std::uint8_t divisor = std::uint8_t(memory.load8(count_div_r, bp + 0xcu));
                port.modulo_civ_lvi(civ, lvi, divisor);
            }
        }

        const std::uint32_t do_civ = memory.load32(write_civ_r, bp + 0x10u);
        const bool wrote_civ = port.check_nonzero32(do_civ);
        if (wrote_civ) {
            const std::uint32_t ctype = memory.load32(civ_type_r, ch);
            const std::uint32_t off = memory.load32(civ_off_r, kChannelMmioTable + ctype * 4u);
            memory.store8(mmio_civ_w, kMmioCivBase + off, civ);
        }

        const std::uint32_t do_lvi = memory.load32(write_lvi_r, bp + 0x14u);
        const bool wrote_lvi = port.check_nonzero32(do_lvi);
        if (wrote_lvi) {
            const std::uint32_t ctype = memory.load32(lvi_type_r, ch);
            const std::uint32_t off = memory.load32(lvi_off_r, kChannelMmioTable + ctype * 4u);
            memory.store8(mmio_lvi_w, kMmioLviBase + off, lvi);
        }

        const std::uint8_t final_cnt = std::uint8_t(memory.load8(count_final_r, bp + 0xcu));
        port.prep_unlock();
        memory.store8(cache_civ_w, ch + 0x25u, civ);
        memory.store8(cache_count_w, ch + 0x24u, final_cnt);
        port.unlock_and_return();

        if (was_zero) return Outcome::zero_count_no_mmio;
        if (was_masked) return Outcome::masked_ring_both_mmio;
        if (wrote_civ && !wrote_lvi) return Outcome::modulo_ring_civ_only;
        return Outcome::modulo_ring_lvi_only;
    }
};

} // namespace halo2::native_sound_ac97_set_channel_indices
