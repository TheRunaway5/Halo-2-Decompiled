#pragma once
// Native TU1.5 object loop audio reverb slot blender (129170).
#include <cstdint>

namespace halo2::native_object_loop_audio_blend_reverb_slots {

namespace globals {
inline constexpr std::uint32_t kOne = 0x46a0d0u;
inline constexpr std::uint32_t kEpsilon = 0x46a180u;
inline constexpr std::uint32_t kParamScale = 0x46a2ecu;
inline constexpr std::uint32_t kSoundStatePtr = 0x4f2c50u;
} // namespace globals

inline constexpr std::uint32_t kSlotBaseOff = 0x1a8u;
inline constexpr std::uint32_t kSlotWeightOff = 0x1acu;
inline constexpr std::uint32_t kSlotStride = 0x1cu;
inline constexpr std::uint32_t kDeltaTimeOff = 0x1e0u;
inline constexpr std::uint32_t kSlotCount = 2u;

struct object_loop_audio_blend_reverb_slots {
    enum class Outcome : unsigned {
        all_inputs_invalid_decayed = 0u,
        no_free_slot_found = 1u,
        snapped_into_idle_slot = 2u,
        blended_active_slot = 3u,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.blend_reverb_slots();
    }
};

} // namespace halo2::native_object_loop_audio_blend_reverb_slots
