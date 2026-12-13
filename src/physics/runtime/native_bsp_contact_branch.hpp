#pragma once

#include "physics/runtime/native_bsp_contact_visit.hpp"
#include "physics/runtime/native_crt_stack_store.hpp"

namespace halo2::native_bsp_contact_visit_detail {

#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
template<bool Literal, SourcePhysicsContactImage Image, class State, class Surface>
void visit_projected_tree(State &state, Surface &&surface) {
    using Port = native_object_tick_detail::boundary::Port<State, true, Literal>;
    constexpr auto entry = Image == tu15 ? 0x1e64d0u : 0x1e1c10u;
    constexpr auto leaf = ImageLayout<Image>::entry;
    constexpr unsigned eax = 0, ecx = 1, edx = 2, ebx = 3, esp = 4, esi = 6, edi = 7;
    auto &gp = state.gp;
    auto &flags = state.flags;
    auto &xmm = state.xmm;
    Port port{state, nullptr, nullptr, {}};
    const auto at = [&](auto offset) { port.at(entry + offset); };
    const auto read = [&](auto offset, auto address, unsigned bytes = 4) {
        return port.read(entry + offset, address, bytes);
    };
    const auto push = [&](auto offset, auto value) {
        at(offset);
        native_crt_stack::push(state, entry + offset, value);
    };
    const auto load_signed_half = [&](auto offset, auto address) {
        return std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(read(offset,address,2)))));
    };
    const auto float_word = [&](auto offset, auto address) { return sse::scalar(read(offset,address)); };
    const auto test_node_kind = [&] { flags.logic(gp[eax] >> 8u & 0xffu, 1); };

    gp[eax] = read(0x00u, gp[esp] + 8u);
    at(0x04u); test_node_kind();
    push(0x06u, gp[ebx]);
    push(0x07u, gp[esi]);
    push(0x08u, gp[edi]);
    gp[edi] = read(0x09u, gp[esp] + 0x10u);
    at(0x0du);
    bool reached_surface = flags.sf;
    if (!reached_surface) {
        at(0x0fu);
        // The accepted front branch has its own stack frame; the back
        // branch iterates in this frame and reuses its saved registers.
        for (;;) {
            gp[ecx] = read(0x10u, gp[edi]);
            gp[edx] = read(0x12u, gp[ecx] + 0x24u);
            xmm[1] = float_word(0x15u, gp[edi] + 0x220u);
            at(0x1du); gp[eax] = flags.logic(gp[eax] & 0x7fffu, 4);
            at(0x22u); gp[eax] = flags.shift(gp[eax], 4u, 4);
            at(0x25u); gp[eax] = flags.plus(gp[eax], gp[edx], 4);
            at(0x27u); gp[esi] = gp[eax];
            xmm[0] = float_word(0x29u, gp[esi] + 4u);
            xmm[0] = sse::multiply(xmm[0], float_word(0x2eu, gp[edi] + 0x224u));
            xmm[1] = sse::multiply(xmm[1], float_word(0x36u, gp[esi]));
            at(0x3au); xmm[0] = sse::add(xmm[0], xmm[1]);
            xmm[0] = sse::subtract(xmm[0], float_word(0x3eu, gp[esi] + 8u));
            xmm[1] = float_word(0x43u, gp[edi] + 0x10u);
            at(0x48u); flags.scalar_compare(xmm[1], xmm[0], false);
            at(0x4bu);
            if (flags.cf) {
                at(0x51u); state.set(eax, flags.logic(0, 1), 1);
            } else {
                at(0x4du); state.set(eax, 1, 1);
                at(0x4fu);
            }
            at(0x53u); xmm[1] = sse::scalar(0);
            xmm[1] = sse::subtract(xmm[1], float_word(0x56u, gp[edi] + 0x10u));
            at(0x5bu); flags.scalar_compare(xmm[0], xmm[1], false);
            at(0x5eu);
            if (flags.cf) {
                at(0x64u); state.set(ebx, flags.logic(0, 1), 1);
            } else {
                at(0x60u); state.set(ebx, 1, 1);
                at(0x62u);
            }
            at(0x66u); flags.logic(gp[eax] & 0xffu, 1);
            at(0x68u);
            if (!flags.zf) {
                gp[edx] = load_signed_half(0x6au, gp[esi] + 0xcu);
                push(0x6eu, gp[edx]);
                push(0x6fu, gp[edi]);
                push(0x70u, entry + 0x75u);
                visit_projected_tree<Literal, Image>(state, surface);
            }
            at(0x75u); flags.logic(gp[ebx] & 0xffu, 1);
            at(0x77u);
            if (flags.zf) break;
            gp[eax] = load_signed_half(0x79u, gp[esi] + 0xeu);
            at(0x7du); test_node_kind();
            at(0x7fu);
            if (flags.sf) {
                reached_surface = true;
                break;
            }
        }
    }
    if (reached_surface) {
        at(0x81u); gp[eax] = flags.logic(gp[eax] & 0x7fffu, 4);
        push(0x86u, gp[eax]);
        at(0x87u); gp[eax] = gp[edi];
        push(0x89u, entry + 0x8eu);
        port.enter(leaf, surface);
    }
    gp[edi] = port.pop(entry + 0x8eu);
    gp[esi] = port.pop(entry + 0x8fu);
    gp[ebx] = port.pop(entry + 0x90u);
    port.ret(entry + 0x91u, 8u);
}
#else
template<bool Literal, SourcePhysicsContactImage Image, class State, class Surface>
void visit_projected_tree(State &, Surface &&) {
    throw std::runtime_error("Native projected BSP contact arithmetic backend unavailable");
}
#endif

} // namespace halo2::native_bsp_contact_visit_detail
