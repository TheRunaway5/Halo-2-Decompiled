#pragma once
// Pure native logic for DirectSound sample-rate Hz to hardware pitch conversion (0x0038405A).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_frontend_dpc_hz_to_pitch {

inline constexpr std::uint32_t kNominalSampleRateHz = 0xbb80u;
inline constexpr std::uint32_t kUnsignedBiasFloatAddr = 0x46a0c8u;
inline constexpr std::uint32_t kReciprocalNominalFloatAddr = 0x46a2f0u;
inline constexpr std::uint32_t kEnterLockTarget = 0x383da9u;
inline constexpr std::uint32_t kLeaveLockTarget = 0x383dceu;
inline constexpr std::uint32_t kRatioToPitchTarget = 0x38a2bfu;

struct PitchCallFrame {
    std::uint32_t saved_ebp;
    std::uint32_t return_addr;
    std::uint32_t sample_rate_hz;
};
static_assert(offsetof(PitchCallFrame, sample_rate_hz) == 0x8u);

namespace sound_frontend_dpc_hz_to_pitch {

enum class Access : unsigned {
    hz_arg_r,
    hz_spill_w,
    hz_reload_r,
    unsigned_bias_r,
    reciprocal_scale_r,
    ratio_arg_w,
};

enum class Outcome : unsigned {
    nominal_rate,
    converted_positive,
    converted_high_bit,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t ebp = control.prolog_and_enter_lock();
    const std::uint32_t hz_slot = ebp + std::uint32_t(offsetof(PitchCallFrame, sample_rate_hz));
    const std::uint32_t hz = memory.load32(Access::hz_arg_r, hz_slot);
    if (control.is_nominal_rate(hz)) {
        control.clear_pitch();
        control.unlock_and_finish(hz_slot);
        return Outcome::nominal_rate;
    }
    const bool high_bit = control.test_sign_bit(hz);
    memory.store32(Access::hz_spill_w, hz_slot, hz);
    const std::uint32_t reloaded = memory.load32(Access::hz_reload_r, hz_slot);
    control.fp_load_signed_int(reloaded);
    if (high_bit) {
        const std::uint32_t bias_bits = memory.load32(Access::unsigned_bias_r, kUnsignedBiasFloatAddr);
        control.fp_add_float(bias_bits);
    }
    const std::uint32_t scale_bits = memory.load32(Access::reciprocal_scale_r, kReciprocalNominalFloatAddr);
    control.fp_mul_float(scale_bits);
    const std::uint32_t arg_addr = control.push_scratch_slot();
    const std::uint32_t ratio_bits = control.fp_spill_single();
    memory.store32(Access::ratio_arg_w, arg_addr, ratio_bits);
    control.fp_pop_after_store();
    control.call_ratio_to_pitch();
    control.unlock_and_finish(hz_slot);
    return high_bit ? Outcome::converted_high_bit : Outcome::converted_positive;
}

} // namespace sound_frontend_dpc_hz_to_pitch
} // namespace halo2::native_sound_frontend_dpc_hz_to_pitch
