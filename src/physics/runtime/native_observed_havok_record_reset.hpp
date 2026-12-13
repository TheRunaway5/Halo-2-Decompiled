#pragma once

#include "gameplay/objects/native_tu15_havok_record_reset.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_observed_havok_record_reset {

template<bool Literal, class State>
void reset(State &s) {
    using namespace native_object_tick_detail::boundary;
    Port<State, true, Literal> port{s, nullptr, nullptr, {}};
    port.at(0x1d3270u);
    s.xmm[0] = _mm_setzero_ps();
    const auto scale = port.read(0x1d3273u, 0x46a0d0u, 4u);
    s.xmm[1] = _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(scale)));
    port.at(0x1d327bu);
    port.gp[ecx] = port.flags.logic(0xffffffffu, 4u);
    port.at(0x1d327eu);
    port.gp[edx] = port.flags.logic(0u, 4u);
    native_object_factory_tu15::detail::reset_havok_record(scale,
        [&](std::uint32_t pc, std::uint32_t offset, unsigned width, std::uint32_t value) {
            port.store(pc, port.gp[eax] + offset, width, value);
        });
    port.ret(0x1d334cu, 0u);
}

} // namespace halo2::native_observed_havok_record_reset
