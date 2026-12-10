#pragma once
// Native TU1.5 Havok vehicle auxiliary static destructor thunk (383B30).
// Pure logic: sets ECX to the global singleton at 0x48CDC4 and tail-jumps to
// the base destructor at 0x2F7A10.
#include <cstdint>

namespace halo2::native_havok_aux_static_dtor {

inline constexpr std::uint32_t singleton_global_addr = 0x48cdc4u;
inline constexpr std::uint32_t dtor_tail_target = 0x2f7a10u;

namespace havok_aux_static_dtor {

enum class Outcome : unsigned {
    tail_dispatched,
};

template<class Frame>
Outcome run(Frame &frame) {
    frame.tail_enter_dtor(singleton_global_addr, dtor_tail_target);
    return Outcome::tail_dispatched;
}

} // namespace havok_aux_static_dtor
} // namespace halo2::native_havok_aux_static_dtor
