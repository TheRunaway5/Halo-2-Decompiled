#pragma once
// Pure native domain logic for object loop audio listener-radius check (190460).
#include <cstdint>

namespace halo2::native_object_loop_audio_point_within_listener_radius {

namespace globals {
inline constexpr std::uint32_t kSoundStatePtr = 0x4f2c50u;
} // namespace globals

inline constexpr std::uint32_t kListenerBaseOff = 0xc0u;
inline constexpr std::uint32_t kListenerStride = 0x48u;
inline constexpr std::uint32_t kMaxListeners = 4u;

struct object_loop_audio_point_within_listener_radius {
    enum class Outcome : unsigned {
        outside_all_listeners,
        within_listener_radius,
    };

    template<class Boundary>
    static Outcome run(Boundary &b) {
        return b.test_listeners();
    }
};

} // namespace halo2::native_object_loop_audio_point_within_listener_radius
