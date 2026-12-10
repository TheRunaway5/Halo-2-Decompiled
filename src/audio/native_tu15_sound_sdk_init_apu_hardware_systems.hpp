#pragma once
// Pure native logic for DirectSound MCPX APU hardware init sequence (0x0038EC8B).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_init_apu_hardware {

inline constexpr std::uint32_t kResetHwTarget = 0x38ec0eu;
inline constexpr std::uint32_t kInitSgeTablesTarget = 0x38e996u;
inline constexpr std::uint32_t kInitVoiceMemTarget = 0x38e8c9u;
inline constexpr std::uint32_t kInitGpDspTarget = 0x38e0ceu;
inline constexpr std::uint32_t kInitEpDspTarget = 0x38e484u;
inline constexpr std::uint32_t kInitAc97Target = 0x38e7d5u;
inline constexpr std::uint32_t kEnableApuEngineTarget = 0x38e606u;
inline constexpr std::uint32_t kStartAc97ChannelTarget = 0x38f0aau;

struct ApuHardwareBase {
    std::uint8_t pad0[0x14];
    std::uint32_t analog_channel_ptr;
    std::uint32_t digital_channel_ptr;
};
static_assert(offsetof(ApuHardwareBase, analog_channel_ptr) == 0x14u);
static_assert(offsetof(ApuHardwareBase, digital_channel_ptr) == 0x18u);

namespace sound_sdk_init_apu_hardware {

enum class Access : unsigned {
    digital_chan_r,
    analog_chan_r,
};

enum class Outcome : unsigned {
    failed_sge,
    failed_voice_mem,
    failed_gp_dsp,
    failed_ep_dsp,
    failed_ac97,
    initialized_all,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t hw = control.prolog_and_reset();
    if (control.run_stage_failed(0x38ec96u, 0x38ec9bu, kInitSgeTablesTarget, hw)) {
        control.finish();
        return Outcome::failed_sge;
    }
    if (control.run_stage_failed(0x38eca3u, 0x38eca8u, kInitVoiceMemTarget, hw)) {
        control.finish();
        return Outcome::failed_voice_mem;
    }
    if (control.run_stage_failed(0x38ecb0u, 0x38ecb5u, kInitGpDspTarget, hw)) {
        control.finish();
        return Outcome::failed_gp_dsp;
    }
    if (control.run_stage_failed(0x38ecbdu, 0x38ecc2u, kInitEpDspTarget, hw)) {
        control.finish();
        return Outcome::failed_ep_dsp;
    }
    if (control.run_stage_failed(0x38eccau, 0x38eccfu, kInitAc97Target, hw)) {
        control.finish();
        return Outcome::failed_ac97;
    }
    control.call_enable_engine(hw);
    (void)memory.load32(Access::digital_chan_r, hw + std::uint32_t(offsetof(ApuHardwareBase, digital_channel_ptr)));
    control.call_start_channel(0x38ece1u, 0x38ece3u, 0x38ece8u);
    (void)memory.load32(Access::analog_chan_r, hw + std::uint32_t(offsetof(ApuHardwareBase, analog_channel_ptr)));
    control.call_start_channel(0x38ecebu, 0x38ecedu, 0x38ecf2u);
    control.finish();
    return Outcome::initialized_all;
}

} // namespace sound_sdk_init_apu_hardware
} // namespace halo2::native_sound_sdk_init_apu_hardware
