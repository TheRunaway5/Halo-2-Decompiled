#pragma once
// Native TU1.5 sound codec interrupt service routine wrapper (38F378).
// Loads ServiceContext ([ESP+8]) into ECX, calls codec ISR body 0x38F24B,
// converts non-zero EAX to boolean AL, and returns with stdcall RET 8.
#include <cstdint>

namespace halo2::native_sound_codec_isr_wrapper {

inline constexpr std::uint32_t codec_isr_target = 0x38f24bu;
inline constexpr std::uint32_t context_arg_offset = 0x08u;
inline constexpr std::uint32_t stack_cleanup_bytes = 8u;

struct sound_codec_isr_wrapper {
    enum class Access : unsigned {
        context_arg_read,
    };

    enum class Outcome : unsigned {
        handled_interrupt,
        unhandled_interrupt,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        (void)memory.load32(context_arg_read, frame.context_arg_addr());
        const std::uint32_t result = frame.call_codec_isr();
        const bool handled = frame.normalize_bool_result(result);
        frame.finish();
        return handled ? Outcome::handled_interrupt : Outcome::unhandled_interrupt;
    }
};

} // namespace halo2::native_sound_codec_isr_wrapper
