#pragma once

#include "physics/runtime/native_tu15_wake_world_frame.hpp"

namespace halo2::native_tu15_sized_release_frame {
using namespace native_tu15_wake_world_frame;

inline constexpr std::uint32_t router = 0x149e00u;
inline constexpr std::uint32_t primary_pool = 0x233420u;

template<class ReleaseFrame>
bool select_heap(ReleaseFrame &frame) {
    auto &g = frame.gp;
    g[ecx] = frame.read(0x149e09u, 0x48606cu);
    frame.copy(0x149e0fu, eax, g[ecx] + 0x4340u);
    frame.cmp(0x149e15u, g[eax], g[esi]);
    frame.at(0x149e17u);
    if (frame.le()) {
        frame.copy(0x149e19u, eax, g[ecx] + 0xf0340u);
        frame.cmp(0x149e1fu, g[eax], g[esi]);
        frame.at(0x149e21u);
        if (!frame.lt()) return true;
        frame.at(0x149e23u);
    }
    g[ecx] = frame.read(0x149e39u, 0x486068u);
    frame.copy(0x149e3fu, eax, g[ecx] + 0x30u);
    frame.cmp(0x149e42u, g[eax], g[esi]);
    frame.at(0x149e44u);
    if (frame.le()) {
        frame.copy(0x149e46u, eax, g[ecx] + 0x15030u);
        frame.cmp(0x149e4cu, g[eax], g[esi]);
        frame.at(0x149e4eu);
        if (!frame.lt()) return true;
    }
    g[ecx] = frame.read(0x149e50u, 0x486070u);
    g[eax] = frame.read(0x149e56u, g[ecx] + 0x18u);
    frame.cmp(0x149e59u, g[eax], g[esi]);
    frame.at(0x149e5bu);
    if (!frame.le()) return false;

    g[edx] = frame.read(0x149e5du, g[ecx] + 0x1cu);
    frame.at(0x149e60u);
    g[eax] = frame.flags.plus(g[eax], g[edx], 4);
    frame.cmp(0x149e62u, g[eax], g[esi]);
    frame.at(0x149e64u);
    return !frame.lt();
}

template<class ReleaseFrame>
void release(ReleaseFrame &frame) {
    auto &g = frame.gp;
    frame.push(router, g[esi]);
    g[esi] = frame.read(0x149e01u, frame.sp + 8u);
    frame.test(0x149e05u, g[esi]);
    frame.at(0x149e07u);
    if (!frame.flags.zf) {
        if (select_heap(frame)) {
            g[edx] = frame.read(0x149e25u, frame.sp + 16u);
            g[eax] = frame.read(0x149e29u, g[ecx]);
            frame.push(0x149e2bu, g[edx]);
            g[edx] = frame.read(0x149e2cu, frame.sp + 16u);
            frame.push(0x149e30u, g[edx]);
            frame.push(0x149e31u, g[esi]);
            frame.virtual_call(0x149e32u, g[eax] + 0x14u, 0x149e35u);
            frame.pop(0x149e35u, esi);
            frame.ret(0x149e36u, 3);
            return;
        }

        frame.call(0x149e66u, 0x149930u, 0x149e6bu);
        g[ecx] = frame.read(0x149e6bu, frame.sp + 16u);
        g[edx] = frame.read(0x149e6fu, g[eax]);
        frame.push(0x149e71u, g[ecx]);
        g[ecx] = frame.read(0x149e72u, frame.sp + 16u);
        frame.push(0x149e76u, g[ecx]);
        frame.push(0x149e77u, g[esi]);
        frame.copy(0x149e78u, ecx, g[eax]);
        frame.virtual_call(0x149e7au, g[edx] + 0x14u, 0x149e7du);
    }
    frame.pop(0x149e7du, esi);
    frame.ret(0x149e7eu, 3);
}

template<class ReleaseFrame>
void release_to_pool(ReleaseFrame &frame) {
    auto &g = frame.gp;
    g[eax] = frame.read(primary_pool, frame.sp + 8u);
    frame.cmp(0x233424u, g[eax], 0x2000u);
    frame.at(0x233429u);
    if (!frame.le()) {
        g[eax] = frame.read(0x233478u, frame.sp + 4u);
        frame.push(0x23347cu, g[eax]);
        frame.virtual_call(0x23347du, 0x46e33cu, 0x233483u);
        frame.pop(0x233483u, ecx);
        frame.ret(0x233484u, 3);
        return;
    }

    frame.cmp(0x23342bu, g[eax], 0x200u);
    frame.at(0x233430u);
    if (frame.le()) {
        const auto size_class = std::bit_cast<std::int8_t>(std::uint8_t(frame.read(0x233432u, g[eax] + g[ecx] + 0xacu, 1)));
        g[eax] = std::uint32_t(size_class);
        frame.at(0x23343au);
    } else {
        frame.adjust_register(0x23343cu, eax);
        frame.at(0x23343du);
        g[eax] = frame.flags.right(g[eax], 10u, 4, true);
        g[eax] = frame.read(0x233440u, g[ecx] + g[eax] * 4u + 0x2b0u);
    }
    const auto size_class = g[ecx] + g[eax] * 4u;
    g[edx] = frame.read(0x233447u, size_class + 0x2e8u);
    frame.push(0x23344eu, g[esi]);
    g[esi] = frame.read(0x23344fu, size_class + 0xf0388u);
    frame.adjust_register(0x233456u, esi, false);
    frame.adjust_register(0x233457u, edx);
    frame.write(0x233458u, size_class + 0xf0388u, g[esi]);
    g[esi] = frame.read(0x23345fu, size_class + 0x24u);
    frame.write(0x233463u, size_class + 0x2e8u, g[edx]);
    g[edx] = frame.read(0x23346au, frame.sp + 8u);
    frame.write(0x23346eu, g[edx], g[esi]);
    frame.write(0x233470u, size_class + 0x24u, g[edx]);
    frame.pop(0x233474u, esi);
    frame.ret(0x233475u, 3);
}
} // namespace halo2::native_tu15_sized_release_frame
