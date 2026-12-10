#pragma once
// Native TU1.5 MCPX APU AC97 output pipeline initialization (38E484).
// Initializes the AC97 device (run_38f45f(1)) on (this+0x14), creates and
// configures analog (slot 0) and digital (slot 1) AC97 DMA channels (via
// 0x38EEF1, 0x38F104, 0x38EF59, 0x38EE84) using DMA buffer base [0x391374]
// and Dolby AC-3 flag [0x390BE6] & 1. Returns HRESULT in EAX (RET 0).
#include <cstdint>

namespace halo2::native_sound_ac97_pipeline_init {

inline constexpr std::uint32_t dma_buffer_base_global = 0x391374u;
inline constexpr std::uint32_t ac3_enable_flag_global = 0x390be6u;
inline constexpr std::uint32_t ac97_device_offset = 0x14u;
inline constexpr std::uint32_t digital_channel_offset = 0x18u;

inline constexpr std::uint32_t ac97_device_init_target = 0x38f45fu;
inline constexpr std::uint32_t channel_create_target = 0x38eef1u;
inline constexpr std::uint32_t channel_start_target = 0x38f104u;
inline constexpr std::uint32_t channel_attach_buf_target = 0x38ef59u;
inline constexpr std::uint32_t channel_set_mode_target = 0x38ee84u;

inline constexpr std::uint32_t pcm_buffer_bytes = 0x2000u;
inline constexpr std::uint32_t ac3_buffer_bytes = 0x4000u;
inline constexpr std::uint32_t digital_mode_ac3 = 0x2000002u;
inline constexpr std::uint32_t digital_mode_pcm = 0x2000000u;

struct sound_ac97_pipeline_init {
    enum class Access : unsigned {
        dma_base_read,
        analog_chan_read_1,
        analog_chan_read_2,
        digital_chan_read_1,
        ac3_flag_read,
        digital_chan_read_2,
        digital_chan_read_3,
    };

    enum class Outcome : unsigned {
        failed_device_init,
        failed_analog_create,
        failed_analog_start,
        failed_digital_create,
        failed_digital_start,
        initialized_pcm_digital,
        initialized_ac3_digital,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame, std::uint32_t apu_this) {
        using enum Access;

        frame.prologue_push_ebx_ebp();
        const std::uint32_t dma_base = memory.load32(dma_base_read, dma_buffer_base_global);
        const std::uint32_t ac97_dev = frame.save_regs_and_init_device(apu_this);
        if (!frame.hresult_ok_test()) {
            frame.finish();
            return Outcome::failed_device_init;
        }

        if (!frame.call_create_analog_channel(ac97_dev)) {
            frame.finish();
            return Outcome::failed_analog_create;
        }

        const std::uint32_t analog_ch1 = memory.load32(analog_chan_read_1, ac97_dev);
        if (!frame.call_start_analog_channel(analog_ch1)) {
            frame.finish();
            return Outcome::failed_analog_start;
        }

        const std::uint32_t analog_ch2 = memory.load32(analog_chan_read_2, ac97_dev);
        frame.call_attach_analog_buf(analog_ch2, dma_base);

        if (!frame.call_create_digital_channel(ac97_dev)) {
            frame.finish();
            return Outcome::failed_digital_create;
        }

        const std::uint32_t dig_ch1 = memory.load32(digital_chan_read_1, apu_this + digital_channel_offset);
        if (!frame.call_start_digital_channel(dig_ch1)) {
            frame.finish();
            return Outcome::failed_digital_start;
        }

        const std::uint32_t ac3_byte = memory.load8(ac3_flag_read, ac3_enable_flag_global);
        const bool is_ac3 = frame.test_ac3_enabled(ac3_byte);
        const std::uint32_t dig_ch2 = memory.load32(digital_chan_read_2, apu_this + digital_channel_offset);
        if (is_ac3) {
            frame.call_attach_digital_ac3(dig_ch2, dma_base);
        } else {
            frame.call_attach_digital_pcm(dig_ch2, dma_base);
        }

        const std::uint32_t dig_ch3 = memory.load32(digital_chan_read_3, apu_this + digital_channel_offset);
        frame.call_set_digital_mode(dig_ch3);
        frame.finish();
        return is_ac3 ? Outcome::initialized_ac3_digital : Outcome::initialized_pcm_digital;
    }
};

} // namespace halo2::native_sound_ac97_pipeline_init
