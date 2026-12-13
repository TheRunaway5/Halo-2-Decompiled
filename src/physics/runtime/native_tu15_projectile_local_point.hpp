#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_tu15_projectile_local_point {

// Transform the point to local space using the authored inverse scale,
// translation and three basis rows. Zero scale publishes a zero point.
template<bool Literal, class State>
void transform(State &state) {
    using namespace native_object_tick_detail::boundary;
    using namespace native_bsp_surface_2d_detail;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &x = state.xmm;
    auto &flags = state.flags;
    auto &matrix = g[ecx];
    auto &output = g[edx];
    auto &point = g[esi];
    const auto at = [&](std::uint32_t pc) { port.at(pc); };
    const auto sample = [&](std::uint32_t pc, std::uint32_t address) {
        return scalar(port.read(pc, address, 4u));
    };
    const auto save = [&](std::uint32_t pc, unsigned offset, unsigned lane) {
        port.store(pc, output + offset, 4u, std::bit_cast<std::uint32_t>(_mm_cvtss_f32(x[lane])));
    };
    const auto compare = [&](std::uint32_t cmp, unsigned left, unsigned right) {
        at(cmp); flags.scalar_compare(x[left], x[right], true);
        at(cmp + 3u); state.set(eax, flags.bits() | 2u, 1u, 8u);
        at(cmp + 4u); flags.logic((g[eax] >> 8u) & 0x44u, 1u);
        at(cmp + 7u);
        return flags.pf;
    };

    x[1] = sample(0x145200u, matrix);
    at(0x145204u); x[0] = _mm_setzero_ps();
    if (!compare(0x145207u, 1u, 0u)) {
        save(0x1452dfu, 0u, 0u);
        save(0x1452e3u, 4u, 0u);
        save(0x1452e8u, 8u, 0u);
        at(0x1452edu); g[eax] = output;
        port.ret(0x1452efu, 0u);
        return;
    }

    x[4] = sample(0x145214u, matrix);
    x[3] = sample(0x145218u, 0x46a0d0u);
    x[0] = sample(0x145220u, point);
    x[1] = sample(0x145224u, point + 4u);
    x[2] = sample(0x145229u, point + 8u);
    x[0] = subtract(x[0], sample(0x14522eu, matrix + 0x28u));
    x[1] = subtract(x[1], sample(0x145233u, matrix + 0x2cu));
    x[2] = subtract(x[2], sample(0x145238u, matrix + 0x30u));
    if (compare(0x14523du, 4u, 3u)) {
        at(0x145246u);
        asm volatile("divss %1,%0" : "+x"(x[3]) : "x"(x[4]) : "memory");
        at(0x14524au); x[4] = x[3];
        at(0x14524du); x[4] = multiply(x[4], x[0]);
        at(0x145251u); x[0] = x[4];
        at(0x145254u); x[4] = x[3];
        at(0x145257u); x[4] = multiply(x[4], x[1]);
        at(0x14525bu); x[3] = multiply(x[3], x[2]);
        at(0x14525fu); x[1] = x[4];
        at(0x145262u); x[2] = x[3];
    }

    x[3] = sample(0x145265u, matrix + 0xcu);
    x[4] = sample(0x14526au, matrix + 8u);
    at(0x14526fu); x[3] = multiply(x[3], x[2]);
    at(0x145273u); x[4] = multiply(x[4], x[1]);
    at(0x145277u); x[3] = add(x[3], x[4]);
    x[4] = sample(0x14527bu, matrix + 4u);
    at(0x145280u); x[4] = multiply(x[4], x[0]);
    at(0x145284u); x[3] = add(x[3], x[4]);
    save(0x145288u, 0u, 3u);

    x[3] = sample(0x14528cu, matrix + 0x18u);
    x[4] = sample(0x145291u, matrix + 0x14u);
    at(0x145296u); x[3] = multiply(x[3], x[2]);
    at(0x14529au); x[4] = multiply(x[4], x[1]);
    at(0x14529eu); x[3] = add(x[3], x[4]);
    x[4] = sample(0x1452a2u, matrix + 0x10u);
    at(0x1452a7u); x[4] = multiply(x[4], x[0]);
    at(0x1452abu); x[3] = add(x[3], x[4]);
    save(0x1452afu, 4u, 3u);

    x[3] = sample(0x1452b4u, matrix + 0x24u);
    at(0x1452b9u); x[3] = multiply(x[3], x[2]);
    x[2] = sample(0x1452bdu, matrix + 0x20u);
    at(0x1452c2u); x[2] = multiply(x[2], x[1]);
    x[1] = sample(0x1452c6u, matrix + 0x1cu);
    at(0x1452cbu); x[3] = add(x[3], x[2]);
    at(0x1452cfu); x[1] = multiply(x[1], x[0]);
    at(0x1452d3u); x[3] = add(x[3], x[1]);
    save(0x1452d7u, 8u, 3u);
    at(0x1452dcu); g[eax] = output;
    port.ret(0x1452deu, 0u);
}

} // namespace halo2::native_tu15_projectile_local_point
