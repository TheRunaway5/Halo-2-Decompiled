#pragma once
// Native TU1.5 object loop audio sound-effect garbage collector (223DA0).
#include <cstdint>

namespace halo2::native_object_loop_audio_gc_sound_effects {

namespace globals {
inline constexpr std::uint32_t kSoundEffectsArrayPtr = 0x52d670u;
inline constexpr std::uint32_t kParentEffectsArrayPtr = 0x52d668u;
} // namespace globals

inline constexpr std::uint32_t kDatumSizeOff = 0x24u;
inline constexpr std::uint32_t kMaxIndexOff = 0x38u;
inline constexpr std::uint32_t kDataPtrOff = 0x44u;
inline constexpr std::uint32_t kBitmapPtrOff = 0x48u;
inline constexpr std::uint32_t kParentStride = 0x1cu;

inline constexpr std::uint32_t kFreeDatumTarget = 0x16e8a0u;
inline constexpr std::uint32_t kShouldStopTarget = 0x223fb0u;
inline constexpr std::uint32_t kStopEffectTarget = 0x224040u;

struct object_loop_audio_gc_sound_effects {
    enum class Outcome : unsigned {
        no_active_effects = 0u,
        active_effect_kept = 1u,
        active_effect_stopped = 2u,
        freed_without_parent = 3u,
        freed_with_parent_retained = 4u,
        freed_with_parent_released = 5u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.collect_sound_effects();
    }
};

} // namespace halo2::native_object_loop_audio_gc_sound_effects
