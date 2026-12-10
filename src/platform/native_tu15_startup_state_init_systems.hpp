#pragma once
// Native TU1.5 startup state reset (22C100).
// Clears the four globals at 0x50EBFC..0x50EC08 and sets the sentinel slot
// at 0x50EC04 to 0xFFFFFFFF.
#include <cstdint>

namespace halo2::native_startup_state_init {

inline constexpr std::uint32_t state_slot_0_global = 0x50ebfcu;
inline constexpr std::uint32_t state_slot_1_global = 0x50ec00u;
inline constexpr std::uint32_t state_sentinel_global = 0x50ec04u;
inline constexpr std::uint32_t state_slot_3_global = 0x50ec08u;
inline constexpr std::uint32_t invalid_handle = 0xffffffffu;

struct startup_state_init {
    enum class Access : unsigned {
        slot_0_zero,
        slot_1_zero,
        slot_2_zero,
        slot_3_zero,
        slot_2_sentinel,
    };

    enum class Outcome : unsigned {
        initialized,
    };

    template<class Memory, class Frame>
    static Outcome run(Memory &memory, Frame &frame) {
        using enum Access;
        const std::uint32_t zero = frame.zero_eax();
        memory.store32(slot_0_zero, state_slot_0_global, zero);
        memory.store32(slot_1_zero, state_slot_1_global, zero);
        memory.store32(slot_2_zero, state_sentinel_global, zero);
        memory.store32(slot_3_zero, state_slot_3_global, zero);
        memory.store32(slot_2_sentinel, state_sentinel_global, invalid_handle);
        frame.finish();
        return Outcome::initialized;
    }
};

} // namespace halo2::native_startup_state_init
