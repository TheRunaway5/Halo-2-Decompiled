#pragma once

#include "physics/runtime/native_tu15_raw_x87_scope.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_projectile_abi {

template<unsigned Shift>
std::uint32_t shift_index(physics_world_runtime_detail::WorldState &state, std::uint32_t value) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // Preserve the observed auxiliary/overflow status as well as the index.
    unsigned low_flags;
    unsigned char overflow;
    asm volatile("shll $%c3,%0\n\tlahf\n\tseto %2"
        : "+r"(value), "=a"(low_flags), "=qm"(overflow) : "i"(Shift) : "cc");
    state.flags.load((low_flags >> 8u & 0xffu) | (unsigned(overflow) << 11u));
    return value;
#else
    return state.flags.shift(value, Shift, 4);
#endif
}

template<class State>
void spill_single(native_raw_x87_detail::Scope<State> &scope, State &state,
                  std::uint32_t pc, std::uint32_t address, bool pop) {
    const auto spill = scope.stage_single(pop);
    const auto written = std::as_bytes(std::span(&spill.bits, 1));
    SourcePhysicsContactRecordStore event{pc, address, {}, {}};
    scope.io([&] {
        if (state.observe) {
            event.before.resize(4);
            event.written.assign(written.begin(), written.end());
            state.memory.read(address, event.before);
        }
        state.memory.write(address, written);
    });
    scope.commit(spill);
    if (state.observe) scope.io([&] { state.observe(event); });
}

inline std::uint32_t round_single(long double input, std::uint16_t &status) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    std::uint32_t bits;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1" : "=m"(bits), "=m"(actual) : "m"(input) : "st");
    status = std::uint16_t((status & ~0x200u) | (actual & 0x200u));
    return bits;
#else
    throw std::runtime_error("Required TU1.5 FSTP32 backend unavailable");
#endif
}

} // namespace halo2::native_projectile_abi
