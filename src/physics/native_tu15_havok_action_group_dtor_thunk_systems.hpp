#pragma once
// Native TU1.5 Havok static action-group destructor thunk (31F810).
// Tail-calls the shared action-group destructor (0x31F660) with ECX unchanged.
#include <cstdint>

namespace halo2::native_havok_action_group_dtor_thunk {

inline constexpr std::uint32_t action_group_dtor_target = 0x31f660u;

struct havok_action_group_dtor_thunk {
    enum class Access : unsigned {
        none,
    };

    enum class Outcome : unsigned {
        forwarded,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &, Frame &frame) {
        frame.tail_call_dtor(action_group_dtor_target);
        return Outcome::forwarded;
    }
};

} // namespace halo2::native_havok_action_group_dtor_thunk
