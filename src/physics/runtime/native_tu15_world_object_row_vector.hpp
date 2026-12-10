#pragma once

#include "physics/runtime/native_tu15_world_object_bitmap_scan.hpp"

namespace halo2::native_world_object_row_vector {
using namespace native_world_leaves_detail;
using physics_step_detail::f;
using physics_step_detail::r;

enum class Next { Unwind, Scan, Distance };

template<class State>
bool enabled(const State &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_WORLD_OBJECT_ROW_VECTOR");
        return value && *value && *value != '0';
    }();
    return !reference && state.selected_observation_pcs && state.image == SourcePhysicsContactImage::TitleUpdate15;
}

template<class Flags>
std::uint32_t multiply(Flags &flags, std::uint32_t left, std::uint32_t right) {
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    // The next instruction observer can inspect undefined IMUL flags too.
    const auto previous = flags.bits();
    auto seed = ((previous & 0xd5u) << 8u) | ((previous >> 11u) & 1u);
    unsigned overflow{};
    asm volatile("addb $127,%%al;sahf;imull %3,%2;seto %%dl;lahf;movzbl %%ah,%%eax"
                 : "+&a"(seed), "=&d"(overflow), "+&r"(left) : "rm"(right) : "cc");
    flags.load((seed & 0xd5u) | ((overflow & 1u) << 11u));
    return left;
#else
    return flags.product(left,right);
#endif
}

template<class State>
Next run(State &state) {
    native_world_object_bitmap_scan::Frame frame{state};
    auto &g = frame.gp;
    auto &flags = frame.flags;
    auto &xmm = state.xmm;
    frame.at(0x230fa7u);
    g[ecx] = r(state.memory,g[edi]+0x24u,4);
    frame.at(0x230faau);
    g[edx] = r(state.memory,g[edi]+0x44u,4);
    frame.at(0x230fadu);
    g[ecx] = multiply(flags,g[ecx],g[eax]);
    frame.at(0x230fb0u);
    g[ecx] = flags.plus(g[ecx],g[edx],4u);
    frame.at(0x230fb2u);
    if (flags.zf) return Next::Unwind;
    frame.at(0x230fb4u);
    g[ecx] = (g[ecx]&0xffff0000u) | r(state.memory,g[ecx]+0x28u,2);
    frame.at(0x230fb8u);
    flags.minus(g[ecx]&0xffffu,0xffffu,2u);
    frame.at(0x230fbcu);
    if (flags.zf) return Next::Scan;
    frame.at(0x230fbeu);
    g[ecx] = std::uint32_t(std::int32_t(std::bit_cast<std::int16_t>(std::uint16_t(g[ecx]))));
    frame.at(0x230fc1u);
    g[edx] = flags.logic(0u,4u);
    frame.at(0x230fc3u);
    flags.minus(g[ecx],0xffffffffu,4u);
    frame.at(0x230fc6u);
    if (!flags.zf) {
        frame.at(0x230fc8u);
        flags.minus(r(state.memory,0x474c24u,2),0xffffu,2u);
        frame.at(0x230fd0u);
        if (!flags.zf) {
            frame.at(0x230fd2u);
            g[ecx] = multiply(flags,g[ecx],0x358u);
            frame.at(0x230fd8u);
            g[ecx] = flags.plus(g[ecx],0x4f64a4u,4u);
            frame.at(0x230fdeu);
            g[edx] = g[ecx]+0xb8u;
        }
    }
    frame.at(0x230fe4u);
    xmm[2] = _mm_set_ss(f(r(state.memory,g[edx],4)));
    frame.at(0x230fe8u);
    xmm[3] = _mm_set_ss(f(r(state.memory,g[edx]+4u,4)));
    frame.at(0x230fedu);
    xmm[1] = _mm_set_ss(f(r(state.memory,g[edx]+8u,4)));
    frame.at(0x230ff2u);
    xmm[2] = _mm_sub_ss(xmm[2],_mm_set_ss(f(r(state.memory,g[ebx],4))));
    frame.at(0x230ff6u);
    xmm[3] = _mm_sub_ss(xmm[3],_mm_set_ss(f(r(state.memory,g[ebx]+4u,4))));
    frame.at(0x230ffbu);
    xmm[1] = _mm_sub_ss(xmm[1],_mm_set_ss(f(r(state.memory,g[ebx]+8u,4))));
    frame.at(0x231000u);
    g[edx] = r(state.memory,g[esp]+0x10u,4);
    return Next::Distance;
}
} // namespace halo2::native_world_object_row_vector
