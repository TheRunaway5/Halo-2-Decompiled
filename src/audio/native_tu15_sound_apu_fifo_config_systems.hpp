#pragma once
// Native TU1.5 sound APU FIFO/voice register configuration (38E75B).
// Initializes the static voice limit at 0x38F848 (guarded by bit 0 of 0x391460)
// to 0x800 on first call, then programs the MCPX APU MMIO registers at
// 0xFE802008..0xFE802028, 0xFE80402C, and 0xFE80403C.
#include <cstdint>

namespace halo2::native_sound_apu_fifo_config {

inline constexpr std::uint32_t init_guard_global = 0x391460u;
inline constexpr std::uint32_t voice_limit_global = 0x38f848u;
inline constexpr std::uint32_t default_voice_limit = 0x800u;
inline constexpr std::uint32_t apu_reg_2008 = 0xfe802008u;
inline constexpr std::uint32_t apu_reg_200c = 0xfe80200cu;
inline constexpr std::uint32_t apu_reg_2010 = 0xfe802010u;
inline constexpr std::uint32_t apu_reg_2014 = 0xfe802014u;
inline constexpr std::uint32_t apu_reg_2018 = 0xfe802018u;
inline constexpr std::uint32_t apu_reg_201c = 0xfe80201cu;
inline constexpr std::uint32_t apu_reg_2020 = 0xfe802020u;
inline constexpr std::uint32_t apu_reg_2024 = 0xfe802024u;
inline constexpr std::uint32_t apu_reg_2028 = 0xfe802028u;
inline constexpr std::uint32_t apu_reg_402c = 0xfe80402cu;
inline constexpr std::uint32_t apu_reg_403c = 0xfe80403cu;
inline constexpr std::uint32_t apu_fifo_600 = 0x600u;
inline constexpr std::uint32_t apu_fifo_100 = 0x100u;
inline constexpr std::uint32_t apu_fifo_3800 = 0x3800u;

struct sound_apu_fifo_config {
    enum class Access : unsigned {
        guard_test_read,
        guard_rmw_read,
        guard_rmw_write,
        voice_limit_init_write,
        voice_limit_read,
        reg_2008_write,
        reg_200c_write,
        reg_2010_write,
        reg_2014_write,
        reg_2018_write,
        reg_201c_write,
        reg_2020_write,
        reg_2024_write,
        reg_2028_write,
        reg_402c_write,
        reg_403c_write,
    };

    enum class Outcome : unsigned {
        first_init,
        cached_value,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t guard_byte = memory.load8(guard_test_read, init_guard_global);
        std::uint32_t limit = 0u;
        bool did_init = false;
        if (!frame.test_guard_bit0(guard_byte)) {
            did_init = true;
            const std::uint32_t guard_word = memory.load32(guard_rmw_read, init_guard_global);
            memory.store32(guard_rmw_write, init_guard_global, frame.or_guard_bit0(guard_word));
            limit = frame.set_default_limit();
            memory.store32(voice_limit_init_write, voice_limit_global, limit);
        } else {
            limit = memory.load32(voice_limit_read, voice_limit_global);
        }

        memory.store32(reg_2008_write, apu_reg_2008, limit);
        memory.store32(reg_200c_write, apu_reg_200c, 0u);
        memory.store32(reg_2010_write, apu_reg_2010, limit);
        const std::uint32_t half_limit = frame.shr1_ecx(limit);
        memory.store32(reg_2014_write, apu_reg_2014, half_limit);
        const std::uint32_t limit_m1 = frame.dec_eax(limit);
        memory.store32(reg_2018_write, apu_reg_2018, limit_m1);
        memory.store32(reg_201c_write, apu_reg_201c, 0u);

        const std::uint32_t c600 = frame.load_ecx_600();
        memory.store32(reg_2020_write, apu_reg_2020, c600);
        const std::uint32_t c100 = frame.load_eax_100();
        memory.store32(reg_2024_write, apu_reg_2024, c100);
        memory.store32(reg_2028_write, apu_reg_2028, c100);
        memory.store32(reg_402c_write, apu_reg_402c, c600);
        memory.store32(reg_403c_write, apu_reg_403c, apu_fifo_3800);

        frame.finish();
        return did_init ? Outcome::first_init : Outcome::cached_value;
    }
};

} // namespace halo2::native_sound_apu_fifo_config
