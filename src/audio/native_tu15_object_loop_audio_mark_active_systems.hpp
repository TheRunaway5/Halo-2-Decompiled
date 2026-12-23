#pragma once
// Pure native domain logic for object loop audio mark-active (18D3D0).
#include <cstdint>

namespace halo2::native_object_loop_audio_mark_active {

namespace globals {
inline constexpr std::uint32_t kLoopingSoundPoolPtr = 0x4f9b5cu;
} // namespace globals

inline constexpr std::uint32_t kPoolDataOff = 0x44u;
inline constexpr std::uint32_t kEntryFlagsOff = 0x4u;
inline constexpr std::uint8_t kUpdatedThisFrameBit = 0x2u;

struct object_loop_audio_mark_active {
    enum class Outcome : unsigned {
        marked_active,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        b.mark_entry();
        return Outcome::marked_active;
    }
};

} // namespace halo2::native_object_loop_audio_mark_active
