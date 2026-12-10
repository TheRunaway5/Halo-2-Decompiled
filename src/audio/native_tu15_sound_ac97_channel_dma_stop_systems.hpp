#pragma once
// Native TU1.5 sound AC97 channel DMA stop helper (38EDC5).
// Raises IRQL (0x383D70), reads the channel's DMA register offset from
// [0x390B94 + channel_index*4], writes 0 to (0xFEC0010B + offset) via
// cold_start_stop_action, and lowers IRQL (0x383D92).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_channel_dma_stop {

inline constexpr std::uint32_t dma_channel_offsets_global = 0x390b94u;
inline constexpr std::uint32_t ac97_dma_ctrl_mmio_base = 0xfec0010bu;
inline constexpr std::uint32_t raise_irql_target = 0x383d70u;
inline constexpr std::uint32_t lower_irql_target = 0x383d92u;

struct Ac97ChannelLayout {
    std::uint32_t channel_index; // +0x00
};
static_assert(offsetof(Ac97ChannelLayout, channel_index) == 0x00u);

struct sound_ac97_channel_dma_stop {
    enum class Access : unsigned {
        irql_guard_clear_read,
        irql_guard_clear_write,
        channel_index_read,
        dma_offset_read,
    };

    enum class Outcome : unsigned {
        stopped,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t channel) {
        using enum Access;

        frame.prologue_frame();
        const std::uint32_t old_guard = memory.load32(irql_guard_clear_read, frame.ebp_off(-4));
        const std::uint32_t cleared = frame.clear_guard(old_guard);
        memory.store32(irql_guard_clear_write, frame.ebp_off(-4), cleared);
        frame.save_self_and_raise(channel, raise_irql_target);

        const std::uint32_t ch_idx = memory.load32(channel_index_read, channel);
        const std::uint32_t dma_off = memory.load32(
            dma_offset_read, dma_channel_offsets_global + ch_idx * 4u);
        frame.stop_dma_and_lower(ac97_dma_ctrl_mmio_base + dma_off, lower_irql_target);
        frame.finish();
        return Outcome::stopped;
    }
};

} // namespace halo2::native_sound_ac97_channel_dma_stop
