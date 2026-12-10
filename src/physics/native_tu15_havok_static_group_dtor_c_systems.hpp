#pragma once
// Native TU1.5 Havok static action-group atexit destructor C (383C10).
// Binds ECX to the static Havok action-group global at 0x48CF90 and tail-calls
// run_31f810.
#include <cstdint>

namespace halo2::native_havok_static_group_dtor_c {

inline constexpr std::uint32_t static_group_global = 0x48cf90u;
inline constexpr std::uint32_t dtor_thunk_target = 0x31f810u;

struct havok_static_group_dtor_c {
    enum class Access : unsigned {
        none,
    };

    enum class Outcome : unsigned {
        dispatched,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &, Frame &frame) {
        frame.bind_and_tail_call(static_group_global, dtor_thunk_target);
        return Outcome::dispatched;
    }
};

} // namespace halo2::native_havok_static_group_dtor_c
