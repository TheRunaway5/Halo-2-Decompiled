#pragma once
// Native TU1.5 Havok static action-group atexit destructor (383BF0).
// Binds ECX to the static Havok action-group global at 0x48D1B0 and tail-calls
// run_31f660.
#include <cstdint>

namespace halo2::native_havok_static_group_dtor_a {

inline constexpr std::uint32_t static_group_global = 0x48d1b0u;
inline constexpr std::uint32_t action_group_dtor_target = 0x31f660u;

struct havok_static_group_dtor_a {
    enum class Access : unsigned {
        none,
    };

    enum class Outcome : unsigned {
        dispatched,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &, Frame &frame) {
        frame.bind_and_tail_call(static_group_global, action_group_dtor_target);
        return Outcome::dispatched;
    }
};

} // namespace halo2::native_havok_static_group_dtor_a
