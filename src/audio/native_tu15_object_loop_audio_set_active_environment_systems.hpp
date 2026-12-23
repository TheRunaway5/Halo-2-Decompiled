#pragma once
// Pure native domain logic for object loop audio set-active-environment (129DD0).
#include <cstdint>

namespace halo2::native_object_loop_audio_set_active_environment {

namespace globals {
inline constexpr std::uint32_t kSoundStatePtr = 0x4f2c50u;
} // namespace globals

inline constexpr std::uint32_t kCurrentEnvOff = 0x1f8u;
inline constexpr std::uint32_t kCurrentBlendOff = 0x1fcu;
inline constexpr std::uint32_t kPreviousEnvOff = 0x200u;
inline constexpr std::uint32_t kPreviousBlendOff = 0x204u;

struct object_loop_audio_set_active_environment {
    enum class Outcome : unsigned {
        unchanged,
        restored_previous,
        switched_to_new,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.update_environment();
    }
};

} // namespace halo2::native_object_loop_audio_set_active_environment
