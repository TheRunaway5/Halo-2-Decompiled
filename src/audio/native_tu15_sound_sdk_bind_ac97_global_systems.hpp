#pragma once
// Pure native logic for DirectSound AC97 global instance pointer bind (0x0038ECF7).
#include <cstddef>
#include <cstdint>

namespace halo2::native_sound_sdk_bind_ac97_global {

inline constexpr std::uint32_t kAc97GlobalPtrAddr = 0x391200u;

struct Ac97GlobalSlot {
    std::uint32_t instance_ptr;
};
static_assert(offsetof(Ac97GlobalSlot, instance_ptr) == 0x0u);

namespace sound_sdk_bind_ac97_global {

enum class Access : unsigned {
    global_ptr_w,
};

enum class Outcome : unsigned {
    bound,
};

template<class Memory, class Control>
Outcome run(Memory &memory, Control &control) {
    const std::uint32_t obj = control.capture_this();
    memory.store32(Access::global_ptr_w, kAc97GlobalPtrAddr + std::uint32_t(offsetof(Ac97GlobalSlot, instance_ptr)), obj);
    control.finish();
    return Outcome::bound;
}

} // namespace sound_sdk_bind_ac97_global
} // namespace halo2::native_sound_sdk_bind_ac97_global
