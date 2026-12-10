#pragma once
// Native TU1.5 sound AC97 channel reset helper (38F05C).
// Raises IRQL (0x383D70), stops DMA (run_38edc5), resets controller hardware
// (0x38EFEA) and ring indices (0x38EDF4 with 0,0,1,1), clears active flag
// bit 1 in [channel+0x0C], optionally zeroes [channel+0x04] and [channel+0x2C]
// when reset_counters_arg ([EBP+8]) != 0, and lowers IRQL (0x383D92) (RET 4).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_channel_reset {

inline constexpr std::uint32_t raise_irql_target = 0x383d70u;
inline constexpr std::uint32_t dma_stop_target = 0x38edc5u;
inline constexpr std::uint32_t hw_reset_target = 0x38efeau;
inline constexpr std::uint32_t ring_reset_target = 0x38edf4u;
inline constexpr std::uint32_t lower_irql_target = 0x383d92u;

inline constexpr std::uint32_t active_flag_clear_mask = 0xfffffffdu;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct Ac97ChannelLayout {
    std::byte pad_00[0x04u];
    std::uint32_t write_cursor; // +0x04
    std::byte pad_08[0x04u];
    std::uint32_t state_flags;  // +0x0C
    std::byte pad_10[0x1cu];
    std::uint32_t read_cursor;  // +0x2C
};
static_assert(offsetof(Ac97ChannelLayout, write_cursor) == 0x04u);
static_assert(offsetof(Ac97ChannelLayout, state_flags) == 0x0cu);
static_assert(offsetof(Ac97ChannelLayout, read_cursor) == 0x2cu);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_ac97_channel_reset {
    enum class Access : unsigned {
        irql_guard_zero_write,
        state_flags_read,
        state_flags_write,
        reset_flag_arg_read,
        write_cursor_zero_write,
        read_cursor_zero_write,
    };

    enum class Outcome : unsigned {
        reset_keep_cursors,
        reset_clear_cursors,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t channel) {
        using enum Access;

        frame.prologue_save(channel);
        memory.store32(irql_guard_zero_write, frame.ebp_off(-4), 0u);
        frame.raise_stop_and_reset_hw(channel, raise_irql_target, dma_stop_target, hw_reset_target, ring_reset_target);

        const std::uint32_t flags = memory.load32(
            state_flags_read, at(channel, offsetof(Ac97ChannelLayout, state_flags)));
        const std::uint32_t cleared_flags = frame.clear_active_bit(flags, active_flag_clear_mask);
        memory.store32(state_flags_write, at(channel, offsetof(Ac97ChannelLayout, state_flags)), cleared_flags);

        const std::uint32_t reset_arg = memory.load32(reset_flag_arg_read, frame.ebp_off(8));
        Outcome outcome = Outcome::reset_keep_cursors;
        if (frame.arg_is_nonzero(reset_arg)) {
            memory.store32(write_cursor_zero_write, at(channel, offsetof(Ac97ChannelLayout, write_cursor)), 0u);
            memory.store32(read_cursor_zero_write, at(channel, offsetof(Ac97ChannelLayout, read_cursor)), 0u);
            outcome = Outcome::reset_clear_cursors;
        }

        frame.lower_and_finish(lower_irql_target, stack_cleanup_bytes);
        return outcome;
    }
};

} // namespace halo2::native_sound_ac97_channel_reset
