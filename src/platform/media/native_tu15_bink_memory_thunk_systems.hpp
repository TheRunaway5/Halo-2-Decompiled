#pragma once
// Native TU1.5 Bink memory callback thunk (3EC900).
// Tail-jumps directly to 0x377460 (bink_memory_handlers).
#include <cstdint>

namespace halo2::native_bink_memory_thunk {

inline constexpr std::uint32_t bink_handlers_target = 0x377460u;

struct bink_memory_thunk {
    enum class Access : unsigned {
        none,
    };

    enum class Outcome : unsigned {
        forwarded,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &, Frame &frame) {
        frame.tail_call_handlers();
        return Outcome::forwarded;
    }
};

} // namespace halo2::native_bink_memory_thunk
