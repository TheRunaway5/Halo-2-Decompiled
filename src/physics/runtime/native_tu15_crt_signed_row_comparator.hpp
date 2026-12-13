#pragma once

#include "halo2/detail/native_crt_image.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_crt_signed_row_comparator {

// 26CF00 / 269460 compares the signed 16-bit key at +4 in two rows.
// The original returns +1 when the left key is smaller and -1 otherwise.
template<bool Literal, SourcePhysicsContactImage Image = SourcePhysicsContactImage::TitleUpdate15, class State>
void run(State& state) {
    using namespace native_object_tick_detail::boundary;
    constexpr auto entry = Image == SourcePhysicsContactImage::TitleUpdate15 ? 0x26cf00u : 0x269460u;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto& g = port.gp;
    auto& flags = port.flags;
    const auto read = [&](std::uint32_t address, unsigned width = 4u) {
        return physics_step_detail::r(state.memory, address, width);
    };

    port.at(entry); g[eax] = read(g[esp] + 4u);
    port.at(entry + 4u); state.set(ecx, read(g[eax] + 4u, 2), 2, 0);
    port.at(entry + 8u); g[edx] = read(g[esp] + 8u);
    port.at(entry + 0xcu); g[eax] = flags.logic(0u, 4);
    port.at(entry + 0xeu); flags.minus(g[ecx], read(g[edx] + 4u, 2), 2);
    port.at(entry + 0x12u); set_low_byte(g[eax], flags.sf != flags.of);
    port.at(entry + 0x15u); g[eax] = g[eax] * 2u - 1u;
    port.ret(entry + 0x19u, 0u);
}

} // namespace halo2::native_tu15_crt_signed_row_comparator
