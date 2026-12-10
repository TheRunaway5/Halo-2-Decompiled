#pragma once
// Native TU1.5 renderer dither pattern table initializer (1C190).
// Clears 0x220 dwords at 0x493AA8 (17 levels of 32x32-bit dither masks, 0x80
// bytes per level) and populates levels 1..16 by tiling the 4x4 Bayer sample
// coordinates from 0x449248 (x) / 0x44924A (y) across all 8x8 4-pixel tiles.
#include <cstddef>
#include <cstdint>

namespace halo2::native_renderer_dither_init {

inline constexpr std::uint32_t stack_frame_bytes = 0x8u;
inline constexpr std::uint32_t dither_table_base = 0x493aa8u;
inline constexpr std::uint32_t dither_table_last_level = 0x4942a8u;
inline constexpr std::uint32_t dither_table_dwords = 0x220u;
inline constexpr std::uint32_t dither_level_stride = 0x80u;
inline constexpr std::uint32_t tile_row_count = 0x8u;
inline constexpr std::uint32_t tile_row_bit_stride = 0x80u;
inline constexpr std::uint32_t tile_col_stride = 0x4u;
inline constexpr std::uint32_t tile_col_limit = 0x20u;
inline constexpr std::uint32_t sample_table_base = 0x449248u;
inline constexpr std::uint32_t sample_entry_stride = 0x4u;
inline constexpr std::uint32_t row_shift = 0x5u;

struct DitherSampleCoordLayout {
    std::int16_t x; // +0x00 (0x449248)
    std::int16_t y; // +0x02 (0x44924a)
};
static_assert(offsetof(DitherSampleCoordLayout, x) == 0x0u);
static_assert(offsetof(DitherSampleCoordLayout, y) == 0x2u);
static_assert(sizeof(DitherSampleCoordLayout) == sample_entry_stride);

inline std::uint32_t widen16(std::uint32_t raw) {
    return static_cast<std::uint32_t>(static_cast<std::int32_t>(static_cast<std::int16_t>(raw & 0xffffu)));
}

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct renderer_dither_init {
    enum class Access : unsigned {
        zero_fill,
        tile_col_init,
        tile_row_rem_init,
        sample_y_read,
        sample_x_read,
        mask_word_read,
        mask_word_write,
        tile_row_rem_read,
        tile_row_rem_write,
        tile_col_read,
        tile_col_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Frame>
    static Outcome build(Memory &memory, Frame &frame) {
        using enum Access;

        frame.open_frame();
        std::uint32_t zero_cursor = frame.begin_zero_fill();
        const std::uint32_t step = frame.zero_fill_step();
        for (std::uint32_t i = 0u; i < dither_table_dwords; ++i) {
            memory.store32(zero_fill, zero_cursor, 0u);
            zero_cursor += step;
        }

        std::uint32_t level_ptr = frame.init_level_loop();
        for (;;) {
            const std::uint32_t col_zero = frame.zero_tile_col();
            memory.store32(tile_col_init, frame.tile_col_slot(), col_zero);

            for (;;) {
                memory.store32(tile_row_rem_init, frame.tile_row_rem_slot(), tile_row_count);

                for (;;) {
                    frame.zero_sample_index();
                    if (frame.is_level_zero_skip(level_ptr)) {
                        frame.mark_level_zero_skip();
                    } else {
                        frame.mark_level_populate();
                        for (;;) {
                            const std::uint32_t sample_off = frame.sample_index() * sample_entry_stride;
                            const std::uint32_t y_val = widen16(memory.load16(sample_y_read,
                                at(sample_table_base + sample_off, offsetof(DitherSampleCoordLayout, y))));
                            const std::uint32_t x_val = widen16(memory.load16(sample_x_read,
                                at(sample_table_base + sample_off, offsetof(DitherSampleCoordLayout, x))));

                            const auto bit_loc = frame.compute_bit_location(x_val, y_val);
                            const std::uint32_t mask_addr = level_ptr + bit_loc.word_index * 4u;
                            const std::uint32_t old_mask = memory.load32(mask_word_read, mask_addr);
                            const auto step_res = frame.or_mask_and_advance_sample(old_mask, bit_loc.bit_mask);
                            memory.store32(mask_word_write, mask_addr, step_res.new_mask);
                            if (!step_res.more_samples) break;
                        }
                    }

                    const std::uint32_t rem = memory.load32(tile_row_rem_read, frame.tile_row_rem_slot());
                    const auto row_res = frame.advance_tile_row(rem);
                    memory.store32(tile_row_rem_write, frame.tile_row_rem_slot(), row_res.next_rem);
                    if (!row_res.more_rows) break;
                }

                const std::uint32_t col = memory.load32(tile_col_read, frame.tile_col_slot());
                const auto col_res = frame.advance_tile_col(col);
                memory.store32(tile_col_write, frame.tile_col_slot(), col_res.next_col);
                if (!col_res.more_cols) break;
            }

            const auto level_res = frame.advance_level();
            level_ptr = level_res.next_level_ptr;
            if (!level_res.more_levels) break;
        }

        frame.close_frame();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_renderer_dither_init
