#pragma once
// Pure native domain logic for object loop audio tick-impulse-slots (18ED80).
#include <cstdint>

namespace halo2::native_object_loop_audio_tick_impulse_slots {

namespace globals {
inline constexpr std::uint32_t kGameTimePtr = 0x51df54u;
inline constexpr std::uint32_t kLoopGlobalsPtr = 0x4f9b58u;
inline constexpr std::uint32_t kDurationScale = 0x46a110u;
} // namespace globals

inline constexpr std::uint32_t kFrameBytes = 0x8u;
inline constexpr std::uint32_t kSlotsBaseOff = 0x128u;
inline constexpr std::uint32_t kSlotStride = 0x10u;
inline constexpr std::uint32_t kSlotTableBytes = 0x100u;

inline constexpr std::uint32_t kLookupObjectTarget = 0xbcdf0u;
inline constexpr std::uint32_t kEvalFunctionTarget = 0x213690u;
inline constexpr std::uint32_t kApplyImpulseTarget = 0x18f510u;

struct object_loop_audio_tick_impulse_slots {
    enum class Outcome : unsigned {
        all_inactive,
        cleared_missing_object,
        updated_active_kept,
        updated_active_expired,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.tick_all_slots();
    }
};

} // namespace halo2::native_object_loop_audio_tick_impulse_slots
