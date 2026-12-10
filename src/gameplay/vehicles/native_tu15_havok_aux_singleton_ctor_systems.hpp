#pragma once
// Native TU1.5 Havok vehicle auxiliary static instance constructor (30BAE0).
// Pure logic: zeroes field +8 and writes vtable pointer 0x41D638 into field +0
// of the ECX instance, returning it in EAX.
#include <cstddef>
#include <cstdint>

namespace halo2::native_havok_aux_singleton_ctor {

inline constexpr std::uint32_t vtable_addr = 0x41d638u;

struct HavokAuxSingleton {
    std::uint32_t vtable_ptr;
    std::uint32_t reserved;
    std::uint32_t state_word;
};
static_assert(offsetof(HavokAuxSingleton, vtable_ptr) == 0x0u);
static_assert(offsetof(HavokAuxSingleton, state_word) == 0x8u);

namespace havok_aux_singleton_ctor {

enum class Access : unsigned {
    state_zero_write,
    vtable_write,
};

enum class Outcome : unsigned {
    constructed,
};

template<class Memory, class Frame>
Outcome run(Memory &memory, Frame &frame) {
    using enum Access;
    const std::uint32_t self = frame.set_eax_from_ecx();
    memory.store32(state_zero_write, self + offsetof(HavokAuxSingleton, state_word), 0u);
    memory.store32(vtable_write, self + offsetof(HavokAuxSingleton, vtable_ptr), vtable_addr);
    frame.finish();
    return Outcome::constructed;
}

} // namespace havok_aux_singleton_ctor
} // namespace halo2::native_havok_aux_singleton_ctor
