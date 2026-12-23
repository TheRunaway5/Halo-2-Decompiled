#pragma once
// Pure native domain logic for object loop audio stop-looping-sound (220640).
#include <cstdint>

namespace halo2::native_object_loop_audio_stop_looping_sound {

namespace globals {
inline constexpr std::uint32_t kSoundStatePtr = 0x4f2c50u;
} // namespace globals

inline constexpr std::uint32_t kResolveChannelTarget = 0x220370u;
inline constexpr std::uint32_t kLookupVoiceTarget = 0x220320u;
inline constexpr std::uint32_t kReleaseVoiceTarget = 0x2208e0u;

inline constexpr std::uint32_t kEnabledFlag0Off = 0x78u;
inline constexpr std::uint32_t kEnabledFlag1Off = 0x79u;
inline constexpr std::uint32_t kEnabledFlag2Off = 0x7au;
inline constexpr std::uint32_t kModeFlagsOff = 0x7fu;

struct object_loop_audio_stop_looping_sound {
    enum class Outcome : unsigned {
        audio_disabled_or_null,
        channel_unresolved,
        voice_missing,
        voice_released,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        if (!b.check_audio_enabled_and_handle()) {
            b.finish_outer();
            return Outcome::audio_disabled_or_null;
        }
        if (!b.resolve_channel()) {
            b.finish_outer();
            return Outcome::channel_unresolved;
        }
        const bool released = b.lookup_and_release_voice();
        b.finish_outer();
        return released ? Outcome::voice_released : Outcome::voice_missing;
    }
};

} // namespace halo2::native_object_loop_audio_stop_looping_sound
