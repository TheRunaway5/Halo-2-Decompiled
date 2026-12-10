#pragma once

#include "physics/runtime/native_tu15_animation_translation.hpp"

namespace halo2::native_tu15_animation_descriptor {
using namespace native_tu15_animation_translation;

// 1D57C0 publishes the selected pair of animation IDs. The empty pair
// occupies the original saved ECX slot, including on successful paths.
class Descriptor {
    Frame &frame;
    decltype(Frame::gp) gp = frame.gp;
    decltype(Frame::xmm) xmm = frame.xmm;
    decltype(Frame::flags) flags = frame.flags;

    void at(Word pc) { frame.at(pc); }

    void policy(Word load, Word test, Word address) {
        frame.set(ebx, frame.read(load, address, 1), 1);
        at(test);
        flags.logic(frame.get(ebx, 1), 1);
    }

    bool valid(Word datum, Word datum_branch, Word clip, Word clip_branch, Word channel) {
        flags.minus(frame.read(datum, channel), gp[edx], 4);
        at(datum_branch);
        if (flags.zf) return false;
        flags.minus(frame.read(clip, channel + 6u, 2), frame.get(edx, 2), 2);
        at(clip_branch);
        return !flags.zf;
    }

    void publish(Word load, Word store, Word restore_ebx, Word restore_ecx, Word ret, Word source) {
        gp[ecx] = frame.read(load, source);
        frame.store(store, gp[eax], gp[ecx]);
        gp[ebx] = frame.pop(restore_ebx);
        gp[ecx] = frame.pop(restore_ecx);
        frame.finish(ret);
    }

public:
    explicit Descriptor(Frame &value) : frame(value) {}

    void run() {
        frame.push(0x1d57c0u, gp[ecx]);
        frame.push(0x1d57c1u, gp[ebx]);
        frame.set(ebx, frame.read(0x1d57c2u, 0x47c1b5u, 1), 1);
        at(0x1d57c8u);
        gp[edx] = flags.logic(0xffffffffu, 4);
        at(0x1d57cbu);
        flags.logic(frame.get(ebx, 1), 1);
        frame.store(0x1d57cdu, frame.stack(4u), frame.get(edx, 2), 2);
        frame.store(0x1d57d2u, frame.stack(6u), frame.get(edx, 2), 2);
        at(0x1d57d7u);
        if (!flags.zf && valid(0x1d57d9u, 0x1d57dcu, 0x1d57deu, 0x1d57e2u, gp[ecx] + 0x40u)) {
            publish(0x1d57e4u, 0x1d57e7u, 0x1d57e9u, 0x1d57eau, 0x1d57ebu, gp[ecx] + 0x44u);
            return;
        }

        policy(0x1d57ecu, 0x1d57f2u, 0x47c1b4u);
        at(0x1d57f4u);
        if (!flags.zf && valid(0x1d57f6u, 0x1d57f9u, 0x1d57fbu, 0x1d57ffu, gp[ecx] + 0x20u)) {
            xmm[0] = frame.scalar(0x1d5801u, gp[ecx] + 0x80u);
            flags.scalar_compare(xmm[0], frame.scalar(0x1d5809u, 0x46a188u), false);
            at(0x1d5810u);
            if (!flags.cf) {
                publish(0x1d5812u, 0x1d5815u, 0x1d5817u, 0x1d5818u, 0x1d5819u, gp[ecx] + 0x24u);
                return;
            }
        }

        if (valid(0x1d581au, 0x1d581cu, 0x1d581eu, 0x1d5822u, gp[ecx])) {
            publish(0x1d5824u, 0x1d5827u, 0x1d5829u, 0x1d582au, 0x1d582bu, gp[ecx] + 4u);
            return;
        }
        publish(0x1d582cu, 0x1d5830u, 0x1d5832u, 0x1d5833u, 0x1d5834u, frame.stack(4u));
    }
};

inline void run(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
                SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
                const SourcePhysicsContactRecordObserver &observe) {
    physics_step_detail::FpScope controls(abi.floating_point.value_or(fp));
    WorldState state(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    state.load(abi);
    Frame frame(state);
    try {
        Descriptor(frame).run();
    } catch (...) {
        abi = state.save();
        throw;
    }
    abi = state.save();
}
} // namespace halo2::native_tu15_animation_descriptor
