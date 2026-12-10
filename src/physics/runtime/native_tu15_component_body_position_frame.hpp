#pragma once

#include "physics/runtime/native_tu15_matrix_leaves.hpp"
#include "physics/runtime/native_tu15_wake_world_frame.hpp"

namespace halo2::native_tu15_component_body_position_frame {
using namespace native_tu15_wake_world_frame;

inline constexpr std::uint32_t entry = 0x1d8b20u;

struct Activity {
    std::uint64_t queries{};
    std::uint64_t composed_transforms{};
};

inline Activity &activity() {
    thread_local Activity counters;
    return counters;
}

template<class PositionFrame>
void compose_body_transform(PositionFrame &frame) {
    auto &g = frame.gp;
    auto &matrix_row = frame.state.xmm[0];
    const auto load = [&](std::uint32_t pc, std::uint32_t address) {
        frame.at(pc);
        native_tu15_leaves::require_vector_alignment(address);
        matrix_row = v(frame.state.memory, address);
    };
    const auto store = [&](std::uint32_t pc, std::uint32_t address) {
        frame.at(pc);
        native_tu15_leaves::require_vector_alignment(address);
        vw(frame.state.memory, frame.state.observe, frame.site(pc), address, matrix_row);
    };
    // Preserve the left transform on aligned stack storage before composing
    // into its original destination. The right transform remains in place.
    frame.push(0x2e4650u, g[ebp]);
    frame.copy(0x2e4651u, ebp, frame.sp);
    frame.at(0x2e4653u);
    g[esp] = frame.flags.logic(frame.sp & ~15u, 4);
    frame.at(0x2e4656u);
    g[esp] = frame.flags.minus(frame.sp, 0x40u, 4);
    load(0x2e4659u, g[ecx]);
    g[eax] = frame.read(0x2e465cu, g[ebp] + 8u);
    store(0x2e465fu, frame.sp);
    load(0x2e4663u, g[ecx] + 0x10u);
    store(0x2e4667u, frame.sp + 0x10u);
    load(0x2e466cu, g[ecx] + 0x20u);
    frame.push(0x2e4670u, g[eax]);
    frame.copy(0x2e4671u, edx, frame.sp + 4u);
    store(0x2e4675u, frame.sp + 0x24u);
    load(0x2e467au, g[ecx] + 0x30u);
    frame.push(0x2e467eu, g[edx]);
    store(0x2e467fu, frame.sp + 0x38u);
    frame.call(0x2e4684u, 0x2e44d0u, 0x2e4689u);
    frame.copy(0x2e4689u, esp, g[ebp]);
    frame.pop(0x2e468bu, ebp);
    frame.ret(0x2e468cu, 1);
    ++activity().composed_transforms;
}

template<class PositionFrame>
void query(PositionFrame &frame) {
    auto &g = frame.gp;
    g[edx] = frame.read(entry, g[ecx] + 4u);
    frame.at(0x1d8b23u);
    g[edx] = frame.flags.right(g[edx], 6u, 4, false);
    frame.at(0x1d8b26u);
    g[esp] = frame.flags.minus(frame.sp, 0x34u, 4);
    frame.test(0x1d8b29u, g[edx] & 1u, 1);
    frame.at(0x1d8b2cu);
    if (!frame.flags.zf) {
        frame.push(0x1d8b2eu, g[esi]);
        frame.copy(0x1d8b2fu, esi, frame.sp + 4u);
        frame.call(0x1d8b33u, 0x1d8b90u, 0x1d8b38u);
        g[eax] = frame.read(0x1d8b38u, frame.sp + 0x2cu);
        g[ecx] = frame.read(0x1d8b3cu, frame.sp + 0x30u);
        g[edx] = frame.read(0x1d8b40u, frame.sp + 0x34u);
        frame.write(0x1d8b44u, g[edi], g[eax]);
        frame.write(0x1d8b46u, g[edi] + 4u, g[ecx]);
        frame.write(0x1d8b49u, g[edi] + 8u, g[edx]);
        frame.pop(0x1d8b4cu, esi);
        frame.at(0x1d8b4du);
        g[esp] = frame.flags.plus(frame.sp, 0x34u, 4);
        frame.ret(0x1d8b50u);
        ++activity().queries;
        return;
    }

    g[ecx] = frame.read(0x1d8b51u, g[ecx] + 0x70u);
    frame.copy(0x1d8b54u, eax, 3u * g[eax]);
    frame.at(0x1d8b57u);
    g[eax] = frame.flags.shift(g[eax], 5u, 4);
    g[edx] = frame.read(0x1d8b5au, g[ecx] + g[eax] + 0x40u);
    g[eax] = frame.read(0x1d8b5eu, g[edx] + 0x3cu);
    const auto z = frame.read(0x1d8b61u, g[eax] + 0xb8u);
    frame.state.xmm[0] = _mm_set_ss(f(z));
    const auto y = frame.read(0x1d8b69u, g[eax] + 0xb4u);
    frame.state.xmm[1] = _mm_set_ss(f(y));
    frame.at(0x1d8b71u);
    g[eax] = frame.flags.plus(g[eax], 0xb0u, 4);
    g[eax] = frame.read(0x1d8b76u, g[eax]);
    frame.write(0x1d8b78u, g[edi], g[eax]);
    frame.write(0x1d8b7au, g[edi] + 4u, y);
    frame.write(0x1d8b7fu, g[edi] + 8u, z);
    frame.at(0x1d8b84u);
    g[esp] = frame.flags.plus(frame.sp, 0x34u, 4);
    frame.ret(0x1d8b87u);
    ++activity().queries;
}
} // namespace halo2::native_tu15_component_body_position_frame
