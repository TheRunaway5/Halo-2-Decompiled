#pragma once
// Native TU1.5 AC97 codec register write (38ED90).
// Acquires codec ready semaphore via 0x38ECFF; if non-zero (ready), writes
// 16-bit value ([ESP+8]) to AC97 MMIO register (0xFEC00000 + [ESP+4]*2) via
// the unit's codec write sink, and returns EAX (stdcall RET 8).
#include <cstdint>

namespace halo2::native_sound_ac97_codec_write {

inline constexpr std::uint32_t ac97_codec_mmio_base = 0xfec00000u;
inline constexpr std::uint32_t codec_wait_ready_target = 0x38ecffu;
inline constexpr std::uint32_t reg_index_arg_offset = 4u;
inline constexpr std::uint32_t value_arg_offset = 8u;
inline constexpr std::uint32_t stack_cleanup_bytes = 8u;

struct sound_ac97_codec_write {
    enum class Access : unsigned {
        value_arg_read,
        reg_index_arg_read,
    };

    enum class Outcome : unsigned {
        codec_ready_written,
        codec_busy_skipped,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        if (!frame.call_wait_ready()) {
            frame.finish();
            return Outcome::codec_busy_skipped;
        }
        const std::uint32_t val16 = memory.load16(value_arg_read, frame.esp_off(value_arg_offset));
        const std::uint32_t reg_idx = memory.load32(reg_index_arg_read, frame.esp_off(reg_index_arg_offset));
        frame.write_codec_reg(ac97_codec_mmio_base + reg_idx * 2u, val16);
        frame.finish();
        return Outcome::codec_ready_written;
    }
};

} // namespace halo2::native_sound_ac97_codec_write
