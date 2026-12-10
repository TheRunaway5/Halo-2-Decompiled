#pragma once
// Pure native logic for DirectSound static voice counter pointer init (0x0038A993).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_init_voice_counter {

inline constexpr std::uint32_t kCounterPointerSlotAddr = 0x39134cu;
inline constexpr std::uint32_t kCounterBackingAddr = 0x390bccu;

struct CounterPointerSlot {
    std::uint32_t counter_ptr;
};
static_assert(offsetof(CounterPointerSlot, counter_ptr) == 0x0u);

namespace sound_sdk_init_voice_counter {

enum class Access : unsigned {
    counter_ptr_w,
};

enum class Outcome : unsigned {
    initialized,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    memory.store32(Access::counter_ptr_w, kCounterPointerSlotAddr + std::uint32_t(offsetof(CounterPointerSlot, counter_ptr)), kCounterBackingAddr);
    control.finish();
    return Outcome::initialized;
}

} // namespace sound_sdk_init_voice_counter
} // namespace halo2::native_sound_sdk_init_voice_counter
