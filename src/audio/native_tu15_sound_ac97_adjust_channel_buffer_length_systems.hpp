#pragma once
// Native TU1.5 AC97 channel PICB remaining-samples programmer (38EEB5).
// Reads current PRD entry sample length, subtracts (byte_offset >> 1), writes
// 16-bit result to MMIO PICB register (0xFEC00108 + off), and clears pending
// offset at channel+0x2C.
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_adjust_channel_buffer_length {

struct Ac97ChannelPicbLayout {
    std::uint32_t channel_type;
    std::uint32_t pad04[5];
    std::uint32_t prd_table;
    std::uint32_t pad1c[2];
    std::uint8_t packet_count;
    std::uint8_t current_index;
    std::uint16_t pad26;
    std::uint32_t spdif_mode;
    std::uint32_t pending_offset;
};
static_assert(offsetof(Ac97ChannelPicbLayout, channel_type) == 0x0u);
static_assert(offsetof(Ac97ChannelPicbLayout, prd_table) == 0x18u);
static_assert(offsetof(Ac97ChannelPicbLayout, current_index) == 0x25u);
static_assert(offsetof(Ac97ChannelPicbLayout, pending_offset) == 0x2cu);

inline constexpr std::uint32_t kChannelMmioTable = 0x390b94u;
inline constexpr std::uint32_t kMmioPicbBase = 0xfec00108u;

struct sound_ac97_adjust_channel_buffer_length {
    enum class Access : unsigned {
        civ_r, prd_base_r, prd_len_r, type_r, mmio_off_r,
        byte_offset_r, mmio_picb_w, pending_clr_r, pending_clr_w,
    };
    enum class Outcome : unsigned { adjusted };

    template<class Memory, class Port>
    static Outcome run(Memory &memory, Port &port) {
        using enum Access;
        const std::uint32_t ch = port.entry_channel();
        const std::uint32_t civ = memory.load8(civ_r, ch + 0x25u);
        const std::uint32_t prd = memory.load32(prd_base_r, ch + 0x18u);
        const std::uint16_t prd_len = std::uint16_t(memory.load16(prd_len_r, prd + civ * 8u + 4u));
        const std::uint32_t ctype = memory.load32(type_r, ch);
        const std::uint32_t off = memory.load32(mmio_off_r, kChannelMmioTable + ctype * 4u);
        port.save_esi();
        const std::uint32_t byte_off = memory.load32(byte_offset_r, port.esp() + 8u);
        const std::uint16_t rem = port.compute_remaining(prd_len, byte_off);
        memory.store16(mmio_picb_w, kMmioPicbBase + off, rem);
        const std::uint32_t old_pending = memory.load32(pending_clr_r, ch + 0x2cu);
        memory.store32(pending_clr_w, ch + 0x2cu, port.zero_with_and(old_pending));
        port.finish();
        return Outcome::adjusted;
    }
};

} // namespace halo2::native_sound_ac97_adjust_channel_buffer_length
