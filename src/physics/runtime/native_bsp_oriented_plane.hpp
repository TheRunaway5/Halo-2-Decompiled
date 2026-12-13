#pragma once

#include "physics/runtime/native_crt_stack_store.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

namespace halo2::native_bsp_oriented_plane {

// 14CE30 resolves a 15-bit index and publishes the four plane words in
// ascending order. Bit 15 requests the original subtraction from zero.
// Each read follows the previous write because caller memory can overlap.
template<bool Literal, class State>
void copy(State &state) {
    using Port = native_object_tick_detail::boundary::Port<State,true,Literal>;
    Port port{state,nullptr,nullptr,{}};
    auto &gp = state.gp;
    auto &flags = state.flags;
    auto &x = state.xmm;
    auto &out = gp[0], &plane = gp[1], &index = gp[2];
    auto &stack = gp[4], &scratch = gp[6], &base = gp[7];
    const auto bits = [](__m128 value) { return std::bit_cast<std::uint32_t>(_mm_cvtss_f32(value)); };
    const auto negate = [](auto destination, std::uint32_t word) {
        return _mm_sub_ss(destination, _mm_set_ss(std::bit_cast<float>(word)));
    };

    port.at(0x14ce30u); native_crt_stack::push(state, 0x14ce30u, scratch);
    scratch = port.read(0x14ce31u, stack + 8u, 4);
    port.at(0x14ce35u); plane = index;
    port.at(0x14ce37u); plane = flags.logic(plane & 0x7fffu, 4);
    port.at(0x14ce3du); native_crt_stack::push(state, 0x14ce3du, base);
    base = port.read(0x14ce3eu, scratch + 12u, 4);
    port.at(0x14ce41u); plane = flags.shift(plane, 4u, 4);
    port.at(0x14ce44u); plane = flags.plus(plane, base, 4);
    port.at(0x14ce46u); flags.logic((index >> 8u) & 0xffu, 1);
    port.at(0x14ce48u);
    if (flags.sf) {
        port.at(0x14ce4au); x[0] = _mm_setzero_ps();
        struct Word { std::uint32_t copy, read, store; };
        constexpr std::array<Word,3> words{{{0x14ce4du,0x14ce50u,0x14ce54u},
                                           {0x14ce58u,0x14ce5bu,0x14ce60u},
                                           {0x14ce65u,0x14ce68u,0x14ce6du}}};
        for (unsigned n = 0; n < words.size(); ++n) {
            const auto [save, read, store] = words[n];
            port.at(save); x[1] = x[0];
            x[1] = negate(x[1], port.read(read, plane + 4u*n, 4));
            port.store(store, out + 4u*n, 4, bits(x[1]));
        }
        x[0] = negate(x[0], port.read(0x14ce72u, plane + 12u, 4));
        base = port.pop(0x14ce77u);
        port.store(0x14ce78u, out + 12u, 4, bits(x[0]));
        scratch = port.pop(0x14ce7du);
        port.ret(0x14ce7eu, 4);
        return;
    }

    scratch = port.read(0x14ce81u, plane, 4);
    port.at(0x14ce83u); index = out;
    port.store(0x14ce85u, index, 4, scratch);
    scratch = port.read(0x14ce87u, plane + 4u, 4);
    port.store(0x14ce8au, index + 4u, 4, scratch);
    scratch = port.read(0x14ce8du, plane + 8u, 4);
    port.store(0x14ce90u, index + 8u, 4, scratch);
    plane = port.read(0x14ce93u, plane + 12u, 4);
    base = port.pop(0x14ce96u);
    port.store(0x14ce97u, index + 12u, 4, plane);
    scratch = port.pop(0x14ce9au);
    port.ret(0x14ce9bu, 4);
}

} // namespace halo2::native_bsp_oriented_plane
