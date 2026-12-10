#pragma once
// Native TU1.5 sound AC97 channel release/teardown helper (38F1A6).
// Raises IRQL (0x383D70), calls run_38f05c(reset_cursors=1), frees optional
// packet/descriptor buffers at [channel+0x18] and [channel+0x20] via 0x387A1A
// (zeroing each pointer after freeing), zeroes [channel+0x1C], and lowers IRQL
// (0x383D92).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_ac97_channel_release {

inline constexpr std::uint32_t raise_irql_target = 0x383d70u;
inline constexpr std::uint32_t channel_reset_target = 0x38f05cu;
inline constexpr std::uint32_t buffer_free_target = 0x387a1au;
inline constexpr std::uint32_t lower_irql_target = 0x383d92u;

struct Ac97ChannelLayout {
    std::byte pad_00[0x18u];
    std::uint32_t buffer_a;  // +0x18
    std::uint32_t count;     // +0x1C
    std::uint32_t buffer_b;  // +0x20
};
static_assert(offsetof(Ac97ChannelLayout, buffer_a) == 0x18u);
static_assert(offsetof(Ac97ChannelLayout, count) == 0x1cu);
static_assert(offsetof(Ac97ChannelLayout, buffer_b) == 0x20u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_ac97_channel_release {
    enum class Access : unsigned {
        irql_guard_clear_read,
        irql_guard_clear_write,
        buf_a_read,
        buf_a_zero_read,
        buf_a_zero_write,
        buf_b_read,
        buf_b_zero_read,
        buf_b_zero_write,
        count_zero_read,
        count_zero_write,
    };

    enum class Outcome : unsigned {
        freed_none,
        freed_a_only,
        freed_b_only,
        freed_both,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t channel) {
        using enum Access;

        frame.prologue_frame();
        const std::uint32_t old_guard = memory.load32(irql_guard_clear_read, frame.ebp_off(-4));
        memory.store32(irql_guard_clear_write, frame.ebp_off(-4), frame.and_zero(old_guard));
        frame.save_raise_and_reset(channel, raise_irql_target, channel_reset_target);

        bool freed_a = false;
        const std::uint32_t buf_a = memory.load32(buf_a_read, at(channel, offsetof(Ac97ChannelLayout, buffer_a)));
        if (frame.test_nonnull(buf_a)) {
            freed_a = true;
            frame.call_free_a(buf_a, buffer_free_target);
            const std::uint32_t cur_a = memory.load32(buf_a_zero_read, at(channel, offsetof(Ac97ChannelLayout, buffer_a)));
            memory.store32(buf_a_zero_write, at(channel, offsetof(Ac97ChannelLayout, buffer_a)), frame.and_zero(cur_a));
        }

        bool freed_b = false;
        const std::uint32_t buf_b = memory.load32(buf_b_read, at(channel, offsetof(Ac97ChannelLayout, buffer_b)));
        if (frame.test_nonnull(buf_b)) {
            freed_b = true;
            frame.call_free_b(buf_b, buffer_free_target);
            const std::uint32_t cur_b = memory.load32(buf_b_zero_read, at(channel, offsetof(Ac97ChannelLayout, buffer_b)));
            memory.store32(buf_b_zero_write, at(channel, offsetof(Ac97ChannelLayout, buffer_b)), frame.and_zero(cur_b));
        }

        const std::uint32_t cur_cnt = memory.load32(count_zero_read, at(channel, offsetof(Ac97ChannelLayout, count)));
        memory.store32(count_zero_write, at(channel, offsetof(Ac97ChannelLayout, count)), frame.and_zero(cur_cnt));

        frame.lower_and_finish(lower_irql_target);
        if (freed_a && freed_b) return Outcome::freed_both;
        if (freed_a) return Outcome::freed_a_only;
        if (freed_b) return Outcome::freed_b_only;
        return Outcome::freed_none;
    }
};

} // namespace halo2::native_sound_ac97_channel_release
