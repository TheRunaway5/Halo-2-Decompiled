#pragma once

#include "physics/runtime/native_tu15_wake_world_frame.hpp"

namespace halo2::native_tu15_base_lock_growth_frame {
using namespace native_tu15_wake_world_frame;

inline constexpr std::uint32_t grow = 0x2e3550u;
inline constexpr std::uint32_t fill = 0x2e2e60u;

template<class RegistryFrame>
void fill_keys(RegistryFrame &frame) {
    auto &g = frame.gp;
    frame.state.set(eax, frame.read(fill, frame.sp + 8u, 1), 1);
    g[ecx] = frame.read(0x2e2e64u, frame.sp + 12u);
    frame.push(0x2e2e68u, g[ebx]);
    frame.at(0x2e2e69u);
    frame.state.set(ebx, frame.state.reg(eax, 1), 1);
    frame.at(0x2e2e6bu);
    frame.state.set(ebx, frame.state.reg(ebx, 1), 1, 8);
    frame.copy(0x2e2e6du, edx, g[ecx]);
    frame.push(0x2e2e6fu, g[edi]);
    g[edi] = frame.read(0x2e2e70u, frame.sp + 12u);
    frame.at(0x2e2e74u);
    g[ecx] = frame.flags.right(g[ecx], 2u, 4, false);
    frame.copy(0x2e2e77u, eax, g[ebx]);
    frame.at(0x2e2e79u);
    g[eax] = frame.flags.shift(g[eax], 16u, 4);
    frame.at(0x2e2e7cu);
    frame.state.set(eax, frame.state.reg(ebx, 2), 2);

    const auto store = [&](std::uint32_t pc, unsigned width) {
        const auto stride = (frame.state.other_flags & 0x400u) ? 0u - width : width;
        frame.at(pc);
        while (g[ecx]) {
            w(frame.state.memory, frame.state.observe, frame.site(pc), g[edi], width, g[eax]);
            g[edi] += stride;
            --g[ecx];
            frame.at(pc);
        }
    };
    store(0x2e2e7fu, 4u);
    frame.copy(0x2e2e81u, ecx, g[edx]);
    frame.at(0x2e2e83u);
    g[ecx] = frame.flags.logic(g[ecx] & 3u, 4);
    store(0x2e2e86u, 1u);
    frame.pop(0x2e2e88u, edi);
    frame.pop(0x2e2e89u, ebx);
    frame.ret(0x2e2e8au);
}

// Allocate adjacent key/value arrays, then reinsert live records in the
// original table order before releasing the old allocation.
template<class RegistryFrame>
void grow_table(RegistryFrame &frame) {
    auto &g = frame.gp;
    frame.push(grow, g[ebx]);
    g[ebx] = frame.read(0x2e3551u, frame.sp + 8u);
    frame.push(0x2e3555u, g[ebp]);
    frame.push(0x2e3556u, g[esi]);
    frame.push(0x2e3557u, g[edi]);
    frame.copy(0x2e3558u, esi, g[ecx]);
    g[ecx] = frame.read(0x2e355au, 0x48c938u);
    g[edi] = frame.read(0x2e3560u, g[esi] + 8u);
    g[eax] = frame.read(0x2e3563u, g[ecx]);
    g[ebp] = frame.read(0x2e3565u, g[esi]);
    frame.push(0x2e3567u, 0x12u);
    frame.copy(0x2e3569u, edx, g[ebx] * 8u);
    frame.push(0x2e3570u, g[edx]);
    frame.adjust_register(0x2e3571u, edi, false);
    frame.virtual_call(0x2e3572u, g[eax] + 0x10u, 0x2e3575u);
    frame.copy(0x2e3575u, ecx, g[ebx] * 4u);
    frame.push(0x2e357cu, g[ecx]);
    frame.push(0x2e357du, 0u);
    frame.push(0x2e357fu, g[eax]);
    frame.write(0x2e3580u, g[esi], g[eax]);
    frame.call(0x2e3582u, fill, 0x2e3587u);
    frame.at(0x2e3587u);
    g[esp] = frame.flags.plus(frame.sp, 12u, 4);
    frame.adjust_register(0x2e358au, ebx);
    frame.write(0x2e358bu, g[esi] + 8u, g[ebx]);
    frame.at(0x2e358eu);
    g[ebx] = frame.flags.logic(0, 4);
    frame.test(0x2e3590u, g[edi]);
    frame.write(0x2e3592u, g[esi] + 4u, 0u);
    frame.at(0x2e3599u);
    if (!frame.le()) {
        frame.copy(0x2e359bu, edx, g[ebp] + g[edi] * 4u);
        frame.write(0x2e359fu, frame.sp + 0x14u, g[edx]);
        do {
            g[eax] = frame.read(0x2e35a3u, g[ebp] + g[ebx] * 4u);
            frame.test(0x2e35a7u, g[eax]);
            frame.at(0x2e35a9u);
            if (!frame.flags.zf) {
                g[ecx] = frame.read(0x2e35abu, frame.sp + 0x14u);
                g[edx] = frame.read(0x2e35afu, g[ecx]);
                frame.push(0x2e35b1u, g[edx]);
                frame.push(0x2e35b2u, g[eax]);
                frame.copy(0x2e35b3u, ecx, g[esi]);
                frame.call(0x2e35b5u, 0x2e3370u, 0x2e35bau);
            }
            g[ecx] = frame.read(0x2e35bau, frame.sp + 0x14u);
            frame.adjust_register(0x2e35beu, ebx, false);
            frame.at(0x2e35bfu);
            g[ecx] = frame.flags.plus(g[ecx], 4u, 4);
            frame.cmp(0x2e35c2u, g[ebx], g[edi]);
            frame.write(0x2e35c4u, frame.sp + 0x14u, g[ecx]);
            frame.at(0x2e35c8u);
        } while (frame.lt());
    }
    g[ecx] = frame.read(0x2e35cau, 0x48c938u);
    g[eax] = frame.read(0x2e35d0u, g[ecx]);
    frame.push(0x2e35d2u, 0x12u);
    frame.copy(0x2e35d4u, edx, g[edi] * 8u);
    frame.push(0x2e35dbu, g[edx]);
    frame.push(0x2e35dcu, g[ebp]);
    frame.virtual_call(0x2e35ddu, g[eax] + 0x14u, 0x2e35e0u);
    frame.pop(0x2e35e0u, edi);
    frame.pop(0x2e35e1u, esi);
    frame.pop(0x2e35e2u, ebp);
    frame.pop(0x2e35e3u, ebx);
    frame.ret(0x2e35e4u, 1);
}
} // namespace halo2::native_tu15_base_lock_growth_frame
