#pragma once

#include "physics/runtime/native_tu15_wake_world_frame.hpp"

namespace halo2::native_tu15_body_deletion_listener_frame {
using namespace native_tu15_wake_world_frame;

inline constexpr std::uint32_t entry = 0x2815f0u;

template<class ListenerFrame>
void queue_removed_body(ListenerFrame &frame) {
    auto &g = frame.gp;
    frame.adjust(0x2815fdu, g[edi] + 6u, false, 2);
    g[eax] = frame.read(0x281601u, g[ecx] + 0x10u);
    frame.copy(0x281604u, esi, g[ecx] + 8u);
    g[ecx] = frame.read(0x281607u, g[esi] + 4u);
    frame.at(0x28160au);
    g[eax] = frame.flags.logic(g[eax] & 0x7fffffffu, 4);
    frame.cmp(0x28160fu, g[ecx], g[eax]);
    frame.at(0x281611u);
    if (frame.flags.zf) {
        frame.push(0x281613u, 4u);
        frame.push(0x281615u, g[esi]);
        frame.call(0x281616u, 0x2e3250u, 0x28161bu);
        frame.at(0x28161bu);
        g[esp] = frame.flags.plus(frame.sp, 8u, 4);
    }
    g[ecx] = frame.read(0x28161eu, g[esi] + 4u);
    g[edx] = frame.read(0x281621u, g[esi]);
    frame.write(0x281623u, g[edx] + g[ecx] * 4u, g[edi]);
    frame.adjust(0x281626u, g[esi] + 4u, false);
}

template<class ListenerFrame>
bool find_component_property(ListenerFrame &frame) {
    auto &g = frame.gp;
    g[edx] = frame.read(0x281629u, g[edi] + 0x34u);
    frame.at(0x28162cu);
    g[eax] = frame.flags.logic(0, 4);
    frame.test(0x28162eu, g[edx]);
    frame.at(0x281630u);
    if (!frame.le()) {
        g[edi] = frame.read(0x281632u, g[edi] + 0x30u);
        frame.copy(0x281635u, ecx, g[edi]);
        do {
            frame.flags.minus(frame.read(0x281637u, g[ecx]), 0x2001u, 4);
            frame.at(0x28163du);
            if (frame.flags.zf) {
                g[eax] = frame.read(0x28164bu, g[edi] + g[eax] * 8u + 4u);
                frame.cmp(0x28164fu, g[eax], 0xffffffffu);
                frame.at(0x281652u);
                return !frame.flags.zf;
            }
            frame.adjust_register(0x28163fu, eax, false);
            frame.at(0x281640u);
            g[ecx] = frame.flags.plus(g[ecx], 8u, 4);
            frame.cmp(0x281643u, g[eax], g[edx]);
            frame.at(0x281645u);
        } while (frame.lt());
    }
    frame.at(0x281647u);
    g[eax] = frame.flags.logic(0, 4);
    frame.at(0x281649u);
    return true;
}

template<class ListenerFrame>
void update_component_motion(ListenerFrame &frame) {
    auto &g = frame.gp;
    frame.at(0x281654u);
    g[eax] = frame.flags.logic(g[eax] & 0xffffu, 4);
    frame.copy(0x281659u, esi, g[eax] + g[eax] * 4u);
    g[eax] = frame.read(0x28165cu, 0x52be5cu);
    g[edi] = frame.read(0x281661u, g[eax] + 0x44u);
    frame.at(0x281664u);
    g[esi] = frame.flags.shift(g[esi], 5u, 4);
    g[ecx] = frame.read(0x281667u, g[esi] + g[edi] + 4u);
    frame.at(0x28166bu);
    g[esi] = frame.flags.plus(g[esi], g[edi], 4);
    frame.at(0x28166du);
    g[ecx] = frame.flags.right(g[ecx], 5u, 4, false);
    frame.test(0x281670u, frame.state.reg(ecx, 1) & 1u, 1);
    frame.at(0x281673u);
    if (frame.flags.zf) return;

    g[eax] = frame.read(0x281675u, g[esi] + 0x74u);
    frame.at(0x281678u);
    g[edi] = frame.flags.logic(0, 4);
    frame.test(0x28167au, g[eax]);
    frame.at(0x28167cu);
    if (frame.le()) return;

    frame.at(0x28167eu);
    do {
        frame.push(0x281680u, g[esi]);
        frame.copy(0x281681u, eax, g[edi]);
        frame.call(0x281683u, 0x1d7260u, 0x281688u);
        g[eax] = frame.read(0x281688u, g[esi] + 0x74u);
        frame.adjust_register(0x28168bu, edi, false);
        frame.cmp(0x28168cu, g[edi], g[eax]);
        frame.at(0x28168eu);
    } while (frame.lt());
}

template<class ListenerFrame>
void remove(ListenerFrame &frame) {
    auto &g = frame.gp;
    frame.state.set(eax, frame.read(entry, g[ecx] + 0x18u, 1), 1);
    frame.test(0x2815f3u, frame.state.reg(eax, 1), 1);
    frame.push(0x2815f5u, g[esi]);
    frame.push(0x2815f6u, g[edi]);
    g[edi] = frame.read(0x2815f7u, frame.sp + 12u);
    frame.at(0x2815fbu);
    if (!frame.flags.zf) queue_removed_body(frame);
    if (find_component_property(frame)) update_component_motion(frame);
    frame.pop(0x281690u, edi);
    frame.pop(0x281691u, esi);
    frame.ret(0x281692u, 1);
}
} // namespace halo2::native_tu15_body_deletion_listener_frame
