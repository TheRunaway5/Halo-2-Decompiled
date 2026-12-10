#pragma once
// Native TU1.5 AC97 codec soft-reset command (38EDAD).
// Writes 0 to AC97 codec register 0x13 via run_38ed90; returns S_OK (0) if
// accepted or E_FAIL (0x80004005) if the codec write timed out (RET 0).
#include <cstdint>

namespace halo2::native_sound_ac97_codec_reset {

inline constexpr std::uint32_t codec_write_target = 0x38ed90u;
inline constexpr std::uint32_t reset_register_index = 0x13u;
inline constexpr std::uint32_t hresult_e_fail = 0x80004005u;

struct sound_ac97_codec_reset {
    enum class Access : unsigned {};

    enum class Outcome : unsigned {
        reset_succeeded,
        reset_failed,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &, Frame &frame) {
        const bool ok = frame.push_esi_and_write_reset_reg();
        if (!ok) {
            frame.set_hresult_fail();
        }
        frame.finish();
        return ok ? Outcome::reset_succeeded : Outcome::reset_failed;
    }
};

} // namespace halo2::native_sound_ac97_codec_reset
