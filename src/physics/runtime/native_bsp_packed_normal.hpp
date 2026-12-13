#pragma once

#include "halo2/native_tu15_bsp_surface_2d_kernel.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_bsp_packed_normal {

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
// 183AF0 clamps and packs a normal into a signed 11/11/10-bit word.
// Inputs are loaded again along the original clamp and rounding branches.
template<bool Literal, class State>
void pack(State &state) {
    using namespace native_object_tick_detail::boundary;
    using namespace native_bsp_surface_2d_detail;
    Port<State, true, Literal> port{state, nullptr, nullptr, {}};
    auto &g = state.gp;
    auto &x = state.xmm;
    auto &flags = state.flags;
    const auto at = [&](std::uint32_t pc) { port.at(pc); };
    const auto sample = [&](std::uint32_t pc, std::uint32_t address) {
        return scalar(port.read(pc, address, 4u));
    };
    const auto push = [&](std::uint32_t pc, std::uint32_t value) {
        at(pc);
        native_crt_stack::push(state, pc, value);
    };
    struct QuantizeSites {
        std::uint32_t store, reload, truncate, convert, fractional, negative, mask, movemask, correct;
    };
    const auto floor_component = [&](const QuantizeSites &pc, unsigned lane) {
        const auto scratch = g[esp] + 8u;
        const auto bits = std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(x[lane])));
        port.store(pc.store, scratch, 4u, bits);
        x[0] = sample(pc.reload, scratch);
        at(pc.truncate); g[eax] = std::uint32_t(_mm_cvttss_si32(x[0]));
        at(pc.convert); x[1] = _mm_cvtsi32_ss(x[1], std::bit_cast<std::int32_t>(g[eax]));
        at(pc.fractional); x[1] = _mm_cmpneq_ss(x[1], x[0]);
        x[0] = _mm_cmplt_ss(x[0], sample(pc.negative, 0x46a0e8u));
        at(pc.mask); x[0] = _mm_and_ps(x[0], x[1]);
        at(pc.movemask); g[ecx] = std::uint32_t(_mm_movemask_ps(x[0]));
        at(pc.correct); g[eax] = flags.minus(g[eax], g[ecx], 4u);
    };
    struct ClampSites {
        std::uint32_t branch_low, use_low, done, reload, compare_high, use_high, branch_high, load_value;
    };
    const auto clamp_xy = [&](const ClampSites &pc, unsigned offset) {
        const auto load = [&](std::uint32_t site) { return sample(site, g[edx] + offset); };
        at(pc.branch_low);
        if (!flags.cf && !flags.zf) {
            at(pc.use_low); x[0] = x[2];
            at(pc.done);
            return;
        }
        x[0] = load(pc.reload);
        at(pc.compare_high); flags.scalar_compare(x[0], x[4], false);
        at(pc.use_high); x[0] = x[4];
        at(pc.branch_high);
        if (flags.cf || flags.zf) x[0] = load(pc.load_value);
    };

    push(0x183af0u, g[ecx]);
    x[2] = sample(0x183af1u, 0x46a0dcu);
    flags.scalar_compare(x[2], sample(0x183af9u, g[edx]), false);
    x[4] = sample(0x183afcu, 0x46a0d0u);
    clamp_xy({0x183b04u, 0x183b06u, 0x183b09u, 0x183b0bu, 0x183b0fu, 0x183b12u, 0x183b15u, 0x183b17u}, 0u);
    x[3] = sample(0x183b1bu, 0x46a33cu);
    push(0x183b23u, g[esi]);
    at(0x183b24u); x[0] = multiply(x[0], x[3]);
    push(0x183b28u, g[edi]);
    floor_component({0x183b29u, 0x183b2fu, 0x183b35u, 0x183b39u, 0x183b3du, 0x183b42u, 0x183b4bu, 0x183b4eu, 0x183b51u}, 0);
    at(0x183b53u); g[eax] = flags.logic(g[eax] & 0x7ffu, 4u);

    flags.scalar_compare(x[2], sample(0x183b58u, g[edx] + 4u), false);
    at(0x183b5cu); g[edi] = g[eax];
    clamp_xy({0x183b5eu, 0x183b60u, 0x183b63u, 0x183b65u, 0x183b6au, 0x183b6du, 0x183b70u, 0x183b72u}, 4u);
    at(0x183b77u); x[0] = multiply(x[0], x[3]);
    floor_component({0x183b7bu, 0x183b81u, 0x183b87u, 0x183b8bu, 0x183b8fu, 0x183b94u, 0x183b9du, 0x183ba0u, 0x183ba3u}, 0);
    at(0x183ba5u); g[eax] = flags.logic(g[eax] & 0x7ffu, 4u);

    flags.scalar_compare(x[2], sample(0x183baau, g[edx] + 8u), false);
    at(0x183baeu); g[esi] = g[eax];
    at(0x183bb0u);
    if (flags.cf || flags.zf) {
        x[0] = sample(0x183bb2u, g[edx] + 8u);
        at(0x183bb7u); flags.scalar_compare(x[0], x[4], false);
        at(0x183bbau); x[2] = x[4];
        at(0x183bbdu);
        if (flags.cf || flags.zf) {
            at(0x183bbfu); x[2] = x[0];
        }
    }
    x[2] = multiply(x[2], sample(0x183bc2u, 0x46a338u));
    floor_component({0x183bcau, 0x183bd0u, 0x183bd6u, 0x183bdau, 0x183bdeu, 0x183be3u, 0x183becu, 0x183befu, 0x183bf2u}, 2);
    at(0x183bf4u); g[eax] = flags.shift(g[eax], 11u, 4u);
    at(0x183bf7u); g[eax] = flags.logic(g[eax] | g[esi], 4u);
    at(0x183bf9u); g[eax] = flags.shift(g[eax], 11u, 4u);
    at(0x183bfcu); g[eax] = flags.logic(g[eax] | g[edi], 4u);
    g[edi] = port.pop(0x183bfeu);
    g[esi] = port.pop(0x183bffu);
    g[ecx] = port.pop(0x183c00u);
    port.ret(0x183c01u, 0);
}
#else
template<bool Literal, class State>
void pack(State &) {
    throw std::runtime_error("Native BSP packed-normal arithmetic backend unavailable");
}
#endif

} // namespace halo2::native_bsp_packed_normal
