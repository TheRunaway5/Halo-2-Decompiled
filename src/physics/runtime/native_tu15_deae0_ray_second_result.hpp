#pragma once

#include "physics/runtime/native_tu15_animation_translation.hpp"
#include <cstdlib>

namespace halo2::native_deae0_ray_second_result {
using native_tu15_animation_translation::Frame;
using native_tu15_animation_translation::WorldState;
using native_tu15_animation_translation::Word;
using native_tu15_animation_translation::eax;
using native_tu15_animation_translation::ecx;
using native_tu15_animation_translation::edx;
using native_tu15_animation_translation::ordered_add_ss;
using native_tu15_animation_translation::ordered_difference_ss;
using native_tu15_animation_translation::ordered_mul_ss;

class RayResult {
    Frame frame;
    decltype(Frame::xmm) xmm = frame.xmm;

    void load(Word pc, unsigned reg, Word slot) {
        xmm[reg] = frame.scalar(pc,frame.stack(slot));
    }
    void subtract(Word pc, unsigned left, unsigned right) {
        frame.at(pc);
        xmm[left] = ordered_difference_ss(xmm[left],xmm[right]);
    }
    void multiply(Word pc, unsigned left, unsigned right) {
        frame.at(pc);
        xmm[left] = ordered_mul_ss(xmm[left],xmm[right]);
    }
    void add(Word pc, unsigned left, unsigned right) {
        frame.at(pc);
        xmm[left] = ordered_add_ss(xmm[left],xmm[right]);
    }

    // Project the returned hit and the original endpoint from the first
    // ray's point. Compare in the original scalar accumulation order.
    bool advances_past_hit() {
        load(0xdf32cu,1,0x54u);
        load(0xdf332u,2,0xb8u);
        load(0xdf33bu,6,0x58u);
        load(0xdf341u,7,0x5cu);
        load(0xdf347u,4,0x48u);
        load(0xdf34du,3,0xbcu);
        load(0xdf356u,0,0xc0u);
        load(0xdf35fu,5,0x4cu);
        subtract(0xdf365u,2,1);
        subtract(0xdf369u,4,1);
        load(0xdf36du,1,0x50u);
        subtract(0xdf373u,1,7);
        subtract(0xdf377u,0,7);
        load(0xdf37bu,7,0x68u);
        subtract(0xdf381u,3,6);
        subtract(0xdf385u,5,6);
        load(0xdf389u,6,0x6cu);
        multiply(0xdf38fu,0,6);
        multiply(0xdf393u,3,7);
        add(0xdf397u,0,3);
        load(0xdf39bu,3,0x64u);
        multiply(0xdf3a1u,1,6);
        multiply(0xdf3a5u,2,3);
        add(0xdf3a9u,0,2);
        xmm[2] = frame.scalar(0xdf3adu,0x46a12cu);
        multiply(0xdf3b5u,5,7);
        add(0xdf3b9u,1,5);
        multiply(0xdf3bdu,4,3);
        add(0xdf3c1u,1,4);
        add(0xdf3c5u,1,2);
        frame.at(0xdf3c9u);
        frame.flags.scalar_compare(xmm[1],xmm[0],false);
        frame.at(0xdf3ccu);
        return !frame.flags.cf && !frame.flags.zf;
    }

    void position_component(Word read, Word scaled, Word subtract_site, Word write, Word axis, unsigned direction) {
        load(read,0,0xb8u+axis);
        multiply(scaled,direction,2);
        subtract(subtract_site,0,direction);
        frame.store_scalar(write,frame.stack(0x18u+axis),xmm[0]);
    }

public:
    explicit RayResult(WorldState &state) : frame(state) {}

    void run() {
        frame.at(0xdf324u);
        frame.flags.logic(frame.get(eax,1),1);
        frame.at(0xdf326u);
        if (!frame.flags.zf && advances_past_hit()) {
            position_component(0xdf3ceu,0xdf3d7u,0xdf3dbu,0xdf3dfu,0,3);
            position_component(0xdf3e5u,0xdf3eeu,0xdf3f2u,0xdf3f6u,4,7);
            position_component(0xdf3fcu,0xdf405u,0xdf409u,0xdf40du,8,6);
            frame.at(0xdf413u);
            return;
        }

        auto &gp = frame.gp;
        gp[ecx] = frame.read(0xdf415u,frame.stack(0x48u));
        gp[edx] = frame.read(0xdf419u,frame.stack(0x4cu));
        gp[eax] = frame.read(0xdf41du,frame.stack(0x50u));
        frame.store(0xdf421u,frame.stack(0x18u),gp[ecx]);
        frame.store(0xdf425u,frame.stack(0x1cu),gp[edx]);
        frame.store(0xdf429u,frame.stack(0x20u),gp[eax]);
    }
};

inline bool run(WorldState &state) {
    static const bool reference = [] {
        const auto *value = std::getenv("HALO2_REFERENCE_DEAE0_RAY_SECOND_RESULT");
        return value && *value;
    }();
    if (reference || state.image != SourcePhysicsContactImage::TitleUpdate15 || state.active_mmx)
        return false;
    RayResult(state).run();
    return true;
}
} // namespace halo2::native_deae0_ray_second_result
