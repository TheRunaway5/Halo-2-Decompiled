#pragma once
// Native TU1.5 sound codec shutdown notification thunk (38F443).
// Adjusts the embedded HAL_SHUTDOWN_REGISTRATION pointer ([ESP+4]) back by
// -0x0C to recover the enclosing codec object pointer, invokes 0x38F3D4, and
// returns with stdcall RET 4.
#include <cstdint>

namespace halo2::native_sound_codec_shutdown_thunk {

inline constexpr std::uint32_t codec_shutdown_target = 0x38f3d4u;
inline constexpr std::uint32_t reg_arg_offset = 0x04u;
inline constexpr std::uint32_t container_adjust = 0xfffffff4u; // -0x0C
inline constexpr std::uint32_t stack_cleanup_bytes = 4u;

struct sound_codec_shutdown_thunk {
    enum class Access : unsigned {
        registration_arg_read,
    };

    enum class Outcome : unsigned {
        forwarded_shutdown,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        const std::uint32_t reg_ptr = memory.load32(registration_arg_read, frame.reg_arg_addr());
        frame.adjust_this_and_call(reg_ptr);
        frame.finish();
        return Outcome::forwarded_shutdown;
    }
};

} // namespace halo2::native_sound_codec_shutdown_thunk
