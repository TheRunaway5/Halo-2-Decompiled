#pragma once

#include "physics/runtime/native_tu15_animation_translation.hpp"
#include <cstdlib>

namespace halo2::native_deae0_ray_first_result {
using native_tu15_animation_translation::Frame;
using native_tu15_animation_translation::WorldState;
using native_tu15_animation_translation::Word;
using native_tu15_animation_translation::eax;
using native_tu15_animation_translation::ecx;
using native_tu15_animation_translation::edx;
using native_tu15_animation_translation::ordered_add_ss;
using native_tu15_animation_translation::ordered_mul_ss;

// On a hit use the scaled ray position. On a miss consume the original
// vector returned in the query record. The next query uses the same slots.
inline bool run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_RAY_FIRST_RESULT");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;

    Frame frame(state);
    auto &gp = frame.gp;
    auto &xmm = frame.xmm;
    frame.at(0xdf28au);
    frame.flags.logic(frame.get(eax,1),1);
    frame.at(0xdf28cu);
    if (frame.flags.zf) {
        gp[ecx] = frame.read(0xdf2e3u,frame.stack(0xb8u));
        gp[edx] = frame.read(0xdf2eau,frame.stack(0xbcu));
        gp[eax] = frame.read(0xdf2f1u,frame.stack(0xc0u));
        frame.store(0xdf2f8u,frame.stack(0x54u),gp[ecx]);
        frame.store(0xdf2fcu,frame.stack(0x58u),gp[edx]);
        frame.store(0xdf300u,frame.stack(0x5cu),gp[eax]);
        return true;
    }

    xmm[0] = frame.scalar(0xdf28eu,frame.stack(0xb4u));
    xmm[0] = ordered_mul_ss(xmm[0],frame.scalar(0xdf297u,0x46a194u));
    const auto component = [&](Word load, Word multiply, Word add, Word store, Word axis) {
        xmm[1] = frame.scalar(load,frame.stack(0x2cu+axis));
        frame.at(multiply);
        xmm[1] = ordered_mul_ss(xmm[1],xmm[0]);
        xmm[1] = ordered_add_ss(xmm[1],frame.scalar(add,frame.stack(0x18u+axis)));
        frame.store_scalar(store,frame.stack(0x54u+axis),xmm[1]);
    };
    component(0xdf29fu,0xdf2a5u,0xdf2a9u,0xdf2afu,0);
    component(0xdf2b5u,0xdf2bbu,0xdf2bfu,0xdf2c5u,4);
    component(0xdf2cbu,0xdf2d1u,0xdf2d5u,0xdf2dbu,8);
    frame.at(0xdf2e1u);
    return true;
}
} // namespace halo2::native_deae0_ray_first_result
