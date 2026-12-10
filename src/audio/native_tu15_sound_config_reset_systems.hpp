#pragma once
// Native TU1.5 sound hardware configuration reset (388A1D).
// Increments the reset counter at 0x390BDC, suspends APU state via 0x38E606(0),
// stops optional GP/EP DSP units (+0x1C/+0x20) via 0x38EFEA, runs 38E75B and
// writes 1 to 0xFE85FFFC + calls 0x38E2E0, restarts optional DSP units via
// 0x38F0AA(-1), and resumes APU state via 0x38E606(1).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_config_reset {

inline constexpr std::uint32_t reset_counter_global = 0x390bdcu;
inline constexpr std::uint32_t apu_reset_strobe_reg = 0xfe85fffcu;
inline constexpr std::uint32_t apu_state_ctrl_target = 0x38e606u;
inline constexpr std::uint32_t dsp_stop_target = 0x38efeau;
inline constexpr std::uint32_t apu_fifo_config_target = 0x38e75bu;
inline constexpr std::uint32_t apu_reset_target = 0x38e2e0u;
inline constexpr std::uint32_t dsp_start_target = 0x38f0aau;
inline constexpr std::uint32_t dsp_start_arg = 0xffffffffu;

struct SoundDeviceLayout {
    std::byte pad_00[0x08u];
    std::uint32_t apu_subobject; // +0x08
    std::byte pad_0c[0x10u];
    std::uint32_t gp_dsp;        // +0x1c
    std::uint32_t ep_dsp;        // +0x20
};
static_assert(offsetof(SoundDeviceLayout, apu_subobject) == 0x08u);
static_assert(offsetof(SoundDeviceLayout, gp_dsp) == 0x1cu);
static_assert(offsetof(SoundDeviceLayout, ep_dsp) == 0x20u);

inline std::uint32_t at(std::uint32_t base, std::uint32_t offset) { return base + offset; }

struct sound_config_reset {
    enum class Access : unsigned {
        counter_rmw_read,
        counter_rmw_write,
        stop_gp_read,
        stop_ep_read,
        strobe_write,
        start_gp_read,
        start_ep_read,
    };

    enum class Outcome : unsigned {
        neither_dsp,
        gp_only,
        ep_only,
        both_dsps,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t self_in) {
        using enum Access;

        const std::uint32_t cnt = memory.load32(counter_rmw_read, reset_counter_global);
        memory.store32(counter_rmw_write, reset_counter_global, frame.inc_counter(cnt));

        const std::uint32_t apu = frame.enter_and_suspend(self_in);

        const std::uint32_t gp0 = memory.load32(stop_gp_read, at(self_in, offsetof(SoundDeviceLayout, gp_dsp)));
        const bool has_gp = frame.test_nonzero(gp0);
        if (has_gp) frame.call_stop_gp();

        const std::uint32_t ep0 = memory.load32(stop_ep_read, at(self_in, offsetof(SoundDeviceLayout, ep_dsp)));
        const bool has_ep = frame.test_nonzero(ep0);
        if (has_ep) frame.call_stop_ep();

        frame.call_fifo_config(apu);
        frame.set_ecx(apu);
        memory.store32(strobe_write, apu_reset_strobe_reg, 1u);
        frame.call_apu_reset();

        const std::uint32_t gp1 = memory.load32(start_gp_read, at(self_in, offsetof(SoundDeviceLayout, gp_dsp)));
        if (frame.test_nonzero(gp1)) frame.call_start_gp();

        const std::uint32_t ep1 = memory.load32(start_ep_read, at(self_in, offsetof(SoundDeviceLayout, ep_dsp)));
        if (frame.test_nonzero(ep1)) frame.call_start_ep();

        frame.resume_and_finish(apu);
        if (has_gp && has_ep) return Outcome::both_dsps;
        if (has_gp) return Outcome::gp_only;
        if (has_ep) return Outcome::ep_only;
        return Outcome::neither_dsp;
    }
};

} // namespace halo2::native_sound_config_reset
