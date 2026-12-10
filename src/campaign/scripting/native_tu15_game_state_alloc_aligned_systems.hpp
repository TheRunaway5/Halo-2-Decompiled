#pragma once
// Native TU1.5 game-state aligned allocator (127210).
// Rounds the requested byte size up to a 4-byte multiple, advances the
// game-state allocation cursor at 0x4F2954 relative to base 0x4F2950, updates
// the allocation CRC/checksum at 0x4F295C via run_166a80, and returns the
// allocated address.
#include <cstdint>

namespace halo2::native_game_state_alloc_aligned {

inline constexpr std::uint32_t game_state_base_global = 0x4f2950u;
inline constexpr std::uint32_t game_state_cursor_global = 0x4f2954u;
inline constexpr std::uint32_t game_state_crc_global = 0x4f295cu;
inline constexpr std::uint32_t crc_update_target = 0x166a80u;

inline constexpr std::uint32_t alignment_round_add = 3u;
inline constexpr std::uint32_t alignment_mask = 0xfffffffcu;
inline constexpr std::uint32_t crc_byte_count = 4u;
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct game_state_alloc_aligned {
    enum class Access : unsigned {
        arg_size_read,
        cursor_read,
        base_read,
        aligned_size_store,
        cursor_write,
    };

    enum class Outcome : unsigned {
        allocated,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t raw_size = memory.load32(arg_size_read, frame.esp_off(4u));
        const std::uint32_t cursor = memory.load32(cursor_read, game_state_cursor_global);
        const std::uint32_t base = memory.load32(base_read, game_state_base_global);
        const std::uint32_t aligned = frame.align_and_advance(raw_size, cursor, base);
        memory.store32(aligned_size_store, frame.esp_off(0x0cu), aligned);
        frame.push_crc_arg(game_state_crc_global, crc_byte_count);
        memory.store32(cursor_write, game_state_cursor_global, frame.new_cursor());
        frame.call_crc_update();
        frame.finish(stack_cleanup_bytes);
        return Outcome::allocated;
    }
};

} // namespace halo2::native_game_state_alloc_aligned
