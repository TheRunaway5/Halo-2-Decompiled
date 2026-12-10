#pragma once
// Native TU1.5 renderer debug font/texture storage initializer (1EFD0).
// Allocates a 256x256 debug bitmap via 1383C0, zeroes the 0x404-dword debug
// storage block at 0x4C2AC0, creates its D3D surface via 1CFE0, publishes the
// bitmap pointer and header fields on success, and initializes all 512 debug
// glyph/entry slots at 0x4C2AD0 to (-1, 0).
#include <cstdint>

namespace halo2::native_renderer_debug_storage_init {

inline constexpr std::uint32_t debug_bitmap_dim = 0x100u;
inline constexpr std::uint32_t debug_bitmap_format = 9u;
inline constexpr std::uint32_t debug_bitmap_flags = 0x810u;
inline constexpr std::uint32_t debug_storage_base = 0x4c2ac0u;
inline constexpr std::uint32_t debug_storage_dwords = 0x404u;
inline constexpr std::uint32_t debug_bitmap_ptr_global = 0x4c2accu;
inline constexpr std::uint32_t debug_flag_0_global = 0x4c2ac0u;
inline constexpr std::uint32_t debug_word_6_global = 0x4c2ac6u;
inline constexpr std::uint32_t debug_word_8_global = 0x4c2ac8u;
inline constexpr std::uint32_t debug_entries_base = 0x4c2ad0u;
inline constexpr std::uint32_t debug_entry_count = 0x200u;
inline constexpr std::uint32_t debug_entry_stride = 8u;
inline constexpr std::uint32_t invalid_entry_id = 0xffffffffu;

struct renderer_debug_storage_init {
    enum class Access : unsigned {
        storage_zero_write,
        bitmap_ptr_write,
        flag_0_write,
        word_6_write,
        word_8_write,
        entry_w0_zero,
        entry_w4_zero,
        entry_w0_invalid,
    };

    enum class Outcome : unsigned {
        alloc_failed,
        surface_create_failed,
        initialized_ok,
        backward_zero_fill,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t bmp = frame.prologue_and_alloc_bitmap();
        bool backward = false;
        Outcome outcome = Outcome::alloc_failed;

        if (!frame.test_nonnull_esi(bmp)) {
            frame.clear_success_bl();
        } else {
            backward = frame.direction_backward();
            const std::uint32_t step = backward ? 0xfffffffcu : 4u;
            std::uint32_t dst = frame.begin_storage_zero();
            for (std::uint32_t left = debug_storage_dwords; left > 0u; --left) {
                memory.store32(storage_zero_write, dst, 0u);
                dst += step;
                frame.step_stosd(dst, left - 1u);
            }

            const bool created = frame.call_surface_create_and_pop_edi();
            if (!created) {
                frame.clear_success_bl();
                outcome = Outcome::surface_create_failed;
            } else {
                memory.store32(bitmap_ptr_write, debug_bitmap_ptr_global, bmp);
                memory.store8(flag_0_write, debug_flag_0_global, 1u);
                memory.store16(word_6_write, debug_word_6_global, 1u);
                memory.store16(word_8_write, debug_word_8_global, 1u);
                outcome = backward ? Outcome::backward_zero_fill : Outcome::initialized_ok;
            }
        }

        std::uint32_t cur = frame.init_entries_loop();
        for (std::uint32_t left = debug_entry_count; left > 0u; --left) {
            frame.begin_entry_step(cur);
            memory.store32(entry_w0_zero, cur, 0u);
            memory.store32(entry_w4_zero, cur + 4u, 0u);
            memory.store32(entry_w0_invalid, cur, invalid_entry_id);
            cur = frame.advance_entry_step(cur);
        }

        frame.finish();
        return outcome;
    }
};

} // namespace halo2::native_renderer_debug_storage_init
