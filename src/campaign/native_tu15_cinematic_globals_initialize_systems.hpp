#pragma once
// Native TU1.5 cinematic globals allocator & initializer (13E9E0).
// Allocates 0x24 bytes from the game-state heap ([0x4F2950]+[0x4F2954]),
// updates CRC at 0x4F295C via run_166a80, zeroes all 9 dwords, and publishes
// the pointer into cinematic_globals (0x51DF50).
#include <cstdint>

namespace halo2::native_cinematic_globals_initialize {

inline constexpr std::uint32_t game_state_base_global = 0x4f2950u;
inline constexpr std::uint32_t game_state_cursor_global = 0x4f2954u;
inline constexpr std::uint32_t game_state_crc_global = 0x4f295cu;
inline constexpr std::uint32_t cinematic_globals_ptr_global = 0x51df50u;
inline constexpr std::uint32_t crc_update_target = 0x166a80u;

inline constexpr std::uint32_t cinematic_globals_bytes = 0x24u;
inline constexpr std::uint32_t crc_byte_count = 4u;

struct cinematic_globals_initialize {
    enum class Access : unsigned {
        cursor_read,
        base_read,
        cursor_write,
        size_spill_write,
        zero_00_write,
        zero_04_write,
        zero_08_write,
        zero_0c_write,
        zero_10_write,
        zero_14_write,
        zero_18_write,
        zero_1c_write,
        global_ptr_write,
        zero_20_write,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.push_ecx();
        const std::uint32_t cursor = memory.load32(cursor_read, game_state_cursor_global);
        const std::uint32_t base = memory.load32(base_read, game_state_base_global);
        const std::uint32_t block = frame.advance_cursor(cursor, base, cinematic_globals_bytes);
        memory.store32(cursor_write, game_state_cursor_global, frame.new_cursor());
        frame.push_crc_arg(game_state_crc_global, crc_byte_count);
        memory.store32(size_spill_write, frame.esp_off(0x0cu), cinematic_globals_bytes);
        frame.call_crc_update();

        const std::uint32_t zero = frame.zero_edx();
        memory.store32(zero_00_write, block + 0x00u, zero);
        memory.store32(zero_04_write, block + 0x04u, zero);
        memory.store32(zero_08_write, block + 0x08u, zero);
        memory.store32(zero_0c_write, block + 0x0cu, zero);
        memory.store32(zero_10_write, block + 0x10u, zero);
        memory.store32(zero_14_write, block + 0x14u, zero);
        memory.store32(zero_18_write, block + 0x18u, zero);
        memory.store32(zero_1c_write, block + 0x1cu, zero);
        frame.pop_edi();
        memory.store32(global_ptr_write, cinematic_globals_ptr_global, block);
        memory.store32(zero_20_write, block + 0x20u, zero);
        frame.finish();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_cinematic_globals_initialize
