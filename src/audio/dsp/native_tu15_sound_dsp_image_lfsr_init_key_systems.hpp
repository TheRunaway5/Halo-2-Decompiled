#pragma once
// Pure TU1.5 DSP decryption key-schedule LFSR warmup (38DFD2).
#include <cstdint>

namespace halo2::native_sound_dsp_image_lfsr_init_key {

inline constexpr std::uint32_t seed_lo = 0x49de12bau;
inline constexpr std::uint32_t seed_hi = 0x7fa49bcau;
inline constexpr std::uint32_t warmup_steps = 0x50u;
inline constexpr std::uint32_t lfsr_step_target = 0x38df59u;

enum class Access : unsigned { key_out_arg_read };

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        mem.seed_lfsr_and_init_counter();
        do {
            mem.push_len_8();
            const auto out = mem.template read<4>(Access::key_out_arg_read, mem.esp_off(0xcu));
            mem.step_once(out);
        } while (mem.dec_counter());
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_lfsr_init_key
