#pragma once

#include "physics/runtime/native_tu15_animation_translation.hpp"
#include "physics/runtime/native_tu15_mopp_aabb_traversal.hpp"

namespace halo2::native_tu15_animation_channel {
using native_tu15_animation_translation::Frame;
using native_tu15_animation_translation::Word;
using native_tu15_animation_translation::eax;
using native_tu15_animation_translation::ebx;
using native_tu15_animation_translation::ecx;
using native_tu15_animation_translation::edi;
using native_tu15_animation_translation::edx;
using native_tu15_animation_translation::esi;
using native_tu15_animation_translation::esp;
using native_tu15_animation_translation::ordered_mul_ss;

// 1CEEB0. Sample the channel and scale the three stored components by its weight.
inline void sample_scaled(Frame &frame) {
    auto &gp = frame.gp;
    auto &xmm = frame.xmm;
    auto &flags = frame.flags;
    gp[edx] = frame.read(0x1ceeb0u,gp[ecx]);
    frame.at(0x1ceeb2u);
    gp[esp] = flags.minus(gp[esp],0x10,4);
    frame.at(0x1ceeb5u);
    frame.set(eax,flags.logic(0,1),1);
    frame.at(0x1ceeb7u);
    flags.minus(gp[edx],0xffffffffu,4);
    frame.at(0x1ceebau);
    bool valid = !flags.zf;
    if (valid) {
        flags.minus(frame.read(0x1ceebcu,gp[ecx]+6u,2),0xffffu,2);
        frame.at(0x1ceec1u);
        valid = !flags.zf;
    }
    if (valid) {
        xmm[0] = frame.scalar(0x1ceec3u,gp[ecx]+0x18u);
        xmm[0] = ordered_mul_ss(xmm[0],frame.scalar(0x1ceec8u,0x46a20cu));
        gp[eax] = frame.read(0x1ceed0u,frame.stack(0x14));
        frame.push(0x1ceed4u,gp[ebx]);
        frame.store_scalar(0x1ceed5u,frame.stack(4),xmm[0]);
        xmm[0] = frame.scalar(0x1ceedbu,gp[ecx]+0x1cu);
        frame.push(0x1ceee0u,gp[eax]);
        frame.at(0x1ceee1u);
        gp[ebx] = frame.stack(0xc);
        frame.call_owner(0x1ceee5u,0x1cef30u,0x1ceeeau,4);

        xmm[0] = frame.scalar(0x1ceeeau,frame.stack(4));
        xmm[1] = frame.scalar(0x1ceef0u,frame.stack(8));
        frame.at(0x1ceef6u);
        xmm[1] = ordered_mul_ss(xmm[1],xmm[0]);
        frame.store_scalar(0x1ceefau,gp[esi],xmm[1]);
        xmm[1] = frame.scalar(0x1ceefeu,frame.stack(0xc));
        frame.at(0x1cef04u);
        xmm[1] = ordered_mul_ss(xmm[1],xmm[0]);
        frame.store_scalar(0x1cef08u,gp[esi]+4u,xmm[1]);
        xmm[1] = frame.scalar(0x1cef0du,frame.stack(0x10));
        frame.at(0x1cef13u);
        xmm[1] = ordered_mul_ss(xmm[1],xmm[0]);
        frame.store_scalar(0x1cef17u,gp[esi]+8u,xmm[1]);
        frame.at(0x1cef1cu);
        frame.set(eax,1,1);
        gp[ebx] = frame.pop(0x1cef1eu);
    }
    frame.at(0x1cef1fu);
    gp[esp] = flags.plus(gp[esp],0x10,4);
    frame.finish(0x1cef22u,4);
}

// 1CEF30. Prepare the original clip record, then sample its vector channel.
inline void sample_vector(Frame &frame) {
    auto &gp = frame.gp;
    auto &xmm = frame.xmm;
    auto &flags = frame.flags;
    frame.at(0x1cef30u);
    gp[esp] = flags.minus(gp[esp],0x10,4);
    frame.push(0x1cef33u,gp[esi]);
    gp[esi] = frame.read(0x1cef34u,gp[ecx]);
    frame.at(0x1cef36u);
    gp[edx] = flags.logic(0,4);
    frame.at(0x1cef38u);
    frame.set(eax,flags.logic(0,1),1);
    frame.at(0x1cef3au);
    flags.minus(gp[esi],0xffffffffu,4);
    frame.at(0x1cef3du);
    bool valid = !flags.zf;
    if (valid) {
        flags.minus(frame.read(0x1cef3fu,gp[ecx]+6u,2),0xffffu,2);
        frame.at(0x1cef44u);
        valid = !flags.zf;
    }
    if (valid) {
        frame.push(0x1cef46u,gp[edi]);
        frame.store_scalar(0x1cef47u,frame.stack(8),xmm[0]);
        xmm[0] = frame.scalar(0x1cef4du,frame.stack(8));
        frame.at(0x1cef53u);
        gp[eax] = Word(_mm_cvttss_si32(xmm[0]));
        frame.at(0x1cef57u);
        gp[esi] = gp[eax];
        gp[eax] = frame.read(0x1cef59u,gp[ecx]+4u);
        frame.push(0x1cef5cu,gp[eax]);
        gp[eax] = frame.read(0x1cef5du,gp[ecx]);
        gp[ecx] = frame.read(0x1cef5fu,0x4f0414u);
        frame.at(0x1cef65u);
        gp[eax] = flags.logic(gp[eax] & 0xffffu,4);
        frame.at(0x1cef6au);
        gp[eax] = native_mopp_aabb_abi_detail::shifted_immediate<4>(frame,gp[eax]);
        frame.store(0x1cef6du,frame.stack(0x10),gp[edx]);
        frame.store(0x1cef71u,frame.stack(0x14),gp[edx]);
        frame.store(0x1cef75u,frame.stack(0x18),gp[edx],1);
        frame.store(0x1cef79u,frame.stack(0x19),gp[edx],1);
        gp[edx] = frame.read(0x1cef7du,gp[eax]+gp[ecx]+8u);
        frame.push(0x1cef81u,gp[edx]);
        frame.at(0x1cef82u);
        gp[edi] = frame.stack(0x14);
        frame.call_owner(0x1cef86u,0x1e5df0u,0x1cef8bu,8);
        gp[edx] = frame.read(0x1cef8bu,frame.stack(0x1c));
        frame.at(0x1cef8fu);
        gp[eax] = gp[esi];
        frame.at(0x1cef91u);
        gp[edi] = frame.stack(0xc);
        frame.call_owner(0x1cef95u,0x213010u,0x1cef9au);
        frame.at(0x1cef9au);
        frame.set(eax,1,1);
        gp[edi] = frame.pop(0x1cef9cu);
    }
    gp[esi] = frame.pop(0x1cef9du);
    frame.at(0x1cef9eu);
    gp[esp] = flags.plus(gp[esp],0x10,4);
    frame.finish(0x1cefa1u,4);
}
} // namespace halo2::native_tu15_animation_channel
