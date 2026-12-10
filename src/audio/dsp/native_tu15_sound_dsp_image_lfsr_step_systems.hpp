#pragma once
// Pure TU1.5 DSP decryption 64-bit LFSR generator step (38DF59).
#include <cstdint>

namespace halo2::native_sound_dsp_image_lfsr_step {

inline constexpr std::uint32_t state_lo_addr = 0x391358u;
inline constexpr std::uint32_t state_hi_addr = 0x39135cu;

enum class Access : unsigned {
    seed_lo_read,
    seed_hi_read,
    global_hi_read,
    global_lo_read,
    out_ptr_read,
    state_lo_write,
    state_hi_write,
    out_len_read,
};

struct Runtime {
    template<class Mem>
    static void run(Mem &mem) {
        auto lo = mem.template read<4>(Access::seed_lo_read, mem.esp_off(4u));
        auto hi = mem.template read<4>(Access::seed_hi_read, mem.esp_off(8u));
        if (mem.seed_is_zero(lo, hi)) {
            mem.mark_used_global_state();
            hi = mem.template read<4>(Access::global_hi_read, state_hi_addr);
            lo = mem.template read<4>(Access::global_lo_read, state_lo_addr);
        } else {
            mem.mark_used_explicit_seed();
        }
        mem.step_lfsr(lo, hi);
        const auto out_ptr = mem.template read<4>(Access::out_ptr_read, mem.esp_off(0x14u));
        const auto next_lo = mem.finish_lfsr_and_test_out(out_ptr);
        const auto next_hi = mem.current_edx();
        mem.template write<4>(Access::state_lo_write, state_lo_addr, next_lo);
        mem.template write<4>(Access::state_hi_write, state_hi_addr, next_hi);
        if (out_ptr != 0u) {
            mem.mark_output_copied();
            const auto out_len = mem.template read<4>(Access::out_len_read, mem.esp_off(0x18u));
            mem.copy_output_bytes(out_len);
        } else {
            mem.mark_output_skipped();
        }
        mem.epilogue_and_return();
    }
};

} // namespace halo2::native_sound_dsp_image_lfsr_step
