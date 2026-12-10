#pragma once
// Pure native logic for DirectSound static pool byte counter pointer init (0x00387BAA).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_init_pool_counter {

inline constexpr std::uint32_t kCounterPointerSlotAddr = 0x3912a4u;
inline constexpr std::uint32_t kCounterBackingAddr = 0x390bc0u;

struct CounterPointerSlot {
    std::uint32_t counter_ptr;
};
static_assert(offsetof(CounterPointerSlot, counter_ptr) == 0x0u);

namespace sound_sdk_init_pool_counter {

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

} // namespace sound_sdk_init_pool_counter
} // namespace halo2::native_sound_sdk_init_pool_counter
