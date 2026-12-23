#pragma once
// Pure native domain logic for object loop audio update-gain (18D390).
#include <cstdint>

namespace halo2::native_object_loop_audio_update_gain {

namespace globals {
inline constexpr std::uint32_t kLoopingSoundPoolPtr = 0x4f9b5cu;
} // namespace globals

inline constexpr std::uint32_t kFindLoopTarget = 0x18bd80u;
inline constexpr std::uint32_t kPoolDataOff = 0x44u;
inline constexpr std::uint32_t kEntryFlagsOff = 0x4u;
inline constexpr std::uint32_t kEntryGainOff = 0x8u;
inline constexpr std::uint8_t kDirtyGainBit = 0x1u;

struct object_loop_audio_update_gain {
    enum class Outcome : unsigned {
        null_owner,
        loop_not_found,
        gain_updated,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        if (!b.begin_and_check_owner()) {
            b.finish();
            return Outcome::null_owner;
        }
        if (!b.find_loop()) {
            b.finish();
            return Outcome::loop_not_found;
        }
        b.store_gain_and_mark();
        b.finish();
        return Outcome::gain_updated;
    }
};

} // namespace halo2::native_object_loop_audio_update_gain
