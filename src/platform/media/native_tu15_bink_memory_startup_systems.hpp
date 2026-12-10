#pragma once
// Native TU1.5 Bink memory subsystem startup (1589D0).
// Zeroes the 0x38-dword Bink state block at 0x4F5A58 via REP STOSD, installs
// Bink alloc/free callbacks (0x159240/0x159340) via run_3ec900, and marks
// initialized=1 at 0x4F5A58.
#include <cstdint>

namespace halo2::native_bink_memory_startup {

inline constexpr std::uint32_t bink_state_global = 0x4f5a58u;
inline constexpr std::uint32_t bink_state_dwords = 0x38u;
inline constexpr std::uint32_t bink_alloc_fn_addr = 0x159240u;
inline constexpr std::uint32_t bink_free_fn_addr = 0x159340u;
inline constexpr std::uint32_t bink_thunk_target = 0x3ec900u;

struct bink_memory_startup {
    enum class Access : unsigned {
        state_zero_dword,
        state_initialized_write,
    };

    enum class Outcome : unsigned {
        cleared_forward,
        cleared_backward,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;

        frame.prepare_rep_stosd();
        const bool backward = frame.direction_backward();
        std::uint32_t dst = bink_state_global;
        const std::uint32_t step = backward ? 0xfffffffcu : 4u;
        for (std::uint32_t left = bink_state_dwords; left > 0u; --left) {
            memory.store32(state_zero_dword, dst, 0u);
            dst += step;
            frame.step_rep_stosd(dst, left - 1u);
        }

        frame.call_install_handlers();
        memory.store8(state_initialized_write, bink_state_global, 1u);
        frame.finish();
        return backward ? Outcome::cleared_backward : Outcome::cleared_forward;
    }
};

} // namespace halo2::native_bink_memory_startup
