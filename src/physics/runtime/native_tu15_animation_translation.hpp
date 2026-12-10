#pragma once

#include "physics/runtime/native_tu15_two_bone_solve.hpp"
#include "physics/runtime/physics_world_runtime_internal.hpp"

namespace halo2::native_tu15_animation_translation {
using physics_world_runtime_detail::WorldState;
using native_tu15_leaves::ordered_difference_ss;
using native_tu15_leaves::ordered_mul_ss;
using native_world_leaves_detail::ordered_add_ss;
using native_world_leaves_detail::eax;
using native_world_leaves_detail::ebp;
using native_world_leaves_detail::ebx;
using native_world_leaves_detail::ecx;
using native_world_leaves_detail::edi;
using native_world_leaves_detail::edx;
using native_world_leaves_detail::esi;
using native_world_leaves_detail::esp;
using Word = std::uint32_t;

class Frame {
    WorldState &state;

public:
    decltype(WorldState::gp) &gp = state.gp;
    decltype(WorldState::xmm) &xmm = state.xmm;
    decltype(WorldState::flags) &flags = state.flags;

    explicit Frame(WorldState &value) : state(value) {}

    void at(Word pc) { state.instruction_literal(pc); }
    Word stack(Word offset) const { return gp[esp] + offset; }
    Word get(unsigned reg, unsigned width) const { return state.reg(reg, width); }
    void set(unsigned reg, Word value, unsigned width) { state.set(reg, value, width); }

    Word read(Word pc, Word address, unsigned width = 4) {
        at(pc);
        return physics_step_detail::r(state.memory, address, width);
    }

    __m128 scalar(Word pc, Word address) {
        return _mm_castsi128_ps(_mm_cvtsi32_si128(std::bit_cast<std::int32_t>(read(pc, address))));
    }

    void store(Word pc, Word address, Word value, unsigned width = 4) {
        at(pc);
        physics_step_detail::w(state.memory, state.observe, pc, address, width, value);
    }

    void store_scalar(Word pc, Word address, __m128 value) {
        store(pc, address, std::uint32_t(_mm_cvtsi128_si32(_mm_castps_si128(value))));
    }

    void push(Word pc, Word value) {
        at(pc);
        native_two_bone_solve::push_word(state, pc, value);
    }

    Word pop(Word pc) {
        at(pc);
        return state.pop();
    }

    void finish(Word pc, Word arguments = 0) {
        (void)pop(pc);
        gp[esp] += arguments;
    }

    void call_owner(Word pc, Word target, Word continuation, Word arguments = 0) {
        const auto expected_sp = gp[esp] + arguments;
        push(pc, continuation);
        state.required(pc, target, false);
        if (gp[esp] != expected_sp)
            throw std::runtime_error("Native TU1.5 animation translation child returned an unbalanced frame");
    }

    template<class Child>
    void call_local(Word pc, Word continuation, Child child) {
        push(pc, continuation);
        child(*this);
    }
};

// 1D61B0. Compare with the original ordered scalar operands before clamping
// the scaled channel weight. MOVAPS also replaces the upper register lanes.
inline void blend_weight(Frame &frame) {
    auto &xmm = frame.xmm;
    auto &flags = frame.flags;
    xmm[0] = frame.scalar(0x1d61b0u, frame.gp[eax] + 0x80u);
    xmm[0] = ordered_add_ss(xmm[0], frame.scalar(0x1d61b8u, 0x46a0ecu));
    frame.at(0x1d61c0u);
    xmm[1] = _mm_setzero_ps();
    frame.at(0x1d61c3u);
    flags.scalar_compare(xmm[1], xmm[0], false);
    frame.at(0x1d61c6u);
    if (!flags.cf && !flags.zf) {
        frame.at(0x1d61c8u);
        xmm[0] = xmm[1];
        frame.at(0x1d61cbu);
    } else {
        xmm[2] = frame.scalar(0x1d61cdu, 0x46a188u);
        frame.at(0x1d61d5u);
        flags.scalar_compare(xmm[0], xmm[2], false);
        frame.at(0x1d61d8u);
        if (!flags.cf && !flags.zf) {
            frame.at(0x1d61dau);
            xmm[0] = xmm[2];
        }
    }

    xmm[0] = ordered_mul_ss(xmm[0], frame.scalar(0x1d61ddu, 0x46a184u));
    frame.at(0x1d61e5u);
    flags.scalar_compare(xmm[1], xmm[0], false);
    frame.at(0x1d61e8u);
    bool clamp = !flags.cf && !flags.zf;
    if (!clamp) {
        xmm[1] = frame.scalar(0x1d61eau, 0x46a0d0u);
        frame.at(0x1d61f2u);
        flags.scalar_compare(xmm[0], xmm[1], false);
        frame.at(0x1d61f5u);
        clamp = !flags.cf && !flags.zf;
    }
    if (clamp) {
        frame.at(0x1d61f7u);
        xmm[0] = xmm[1];
    }
    frame.finish(0x1d61fau);
}

// 1D5F80 selects the override, secondary or base channel. Sample the two
// channels into their original stack slots before publishing a blended result.
class Query {
    Frame &frame;
    decltype(Frame::gp) gp = frame.gp;
    decltype(Frame::xmm) xmm = frame.xmm;
    decltype(Frame::flags) flags = frame.flags;

    void at(Word pc) { frame.at(pc); }
    Word stack(Word offset) const { return frame.stack(offset); }
    void load_al(Word pc, Word address) { frame.set(eax, frame.read(pc, address, 1), 1); }
    void test_al(Word pc) {
        at(pc);
        flags.logic(frame.get(eax, 1), 1);
    }

    void test_clip(Word pc, Word address) {
        flags.minus(frame.read(pc, address, 2), frame.get(edx, 2), 2);
    }

    void restore(Word restore_esi, Word restore_ebp, Word discard, Word ret) {
        gp[esi] = frame.pop(restore_esi);
        gp[ebp] = frame.pop(restore_ebp);
        at(discard);
        gp[esp] = flags.plus(gp[esp], 0x30u, 4);
        frame.finish(ret, 8);
    }

    bool sample_override() {
        at(0x1d5f93u);
        if (flags.zf) return false;
        gp[eax] = frame.read(0x1d5f95u, gp[edi] + 0x40u);
        at(0x1d5f98u); flags.minus(gp[eax], gp[edx], 4);
        at(0x1d5f9au); gp[ecx] = gp[edi] + 0x40u;
        at(0x1d5f9du);
        if (flags.zf) return false;
        test_clip(0x1d5f9fu, gp[ecx] + 6u);
        at(0x1d5fa3u);
        if (flags.zf) return false;

        gp[eax] = frame.read(0x1d5fa5u, stack(0x3cu));
        frame.push(0x1d5fa9u, gp[eax]);
        at(0x1d5faau); gp[esi] = gp[ebp];
        frame.call_owner(0x1d5facu, 0x1ceeb0u, 0x1d5fb1u, 4);
        restore(0x1d5fb1u, 0x1d5fb2u, 0x1d5fb3u, 0x1d5fb6u);
        return true;
    }

    void mix(Word sub, Word mul, Word add) {
        at(sub); xmm[2] = ordered_difference_ss(xmm[2], xmm[1]);
        at(mul); xmm[2] = ordered_mul_ss(xmm[2], xmm[0]);
        at(add); xmm[2] = ordered_add_ss(xmm[2], xmm[1]);
    }

    void sample_blend() {
        at(0x1d603du); gp[eax] = gp[edi];
        frame.call_local(0x1d603fu, 0x1d6044u, blend_weight);
        at(0x1d6044u); gp[eax] = stack(0xcu);
        frame.push(0x1d6048u, gp[eax]);
        at(0x1d6049u); gp[esi] = stack(0x28u);
        frame.store_scalar(0x1d604du, stack(0x48u), xmm[0]);
        frame.call_owner(0x1d6053u, 0x1ceeb0u, 0x1d6058u, 4);
        at(0x1d6058u); gp[ecx] = stack(0x18u);
        frame.push(0x1d605cu, gp[ecx]);
        at(0x1d605du); gp[esi] = stack(0x34u);
        at(0x1d6061u); gp[ecx] = gp[edi];
        at(0x1d6063u); frame.set(ebx, frame.get(eax, 1), 1);
        frame.call_owner(0x1d6065u, 0x1ceeb0u, 0x1d606au, 4);

        xmm[0] = frame.scalar(0x1d606au, stack(0x44u));
        xmm[1] = frame.scalar(0x1d6070u, stack(0x18u));
        xmm[2] = frame.scalar(0x1d6076u, stack(0xcu));
        mix(0x1d607cu, 0x1d6080u, 0x1d6084u);
        xmm[1] = frame.scalar(0x1d6088u, stack(0x1cu));
        at(0x1d608eu); frame.set(ebx, flags.logic(frame.get(ebx, 1) & frame.get(eax, 1), 1), 1);
        gp[eax] = frame.read(0x1d6090u, stack(0x40u));
        frame.store_scalar(0x1d6094u, gp[eax], xmm[2]);

        xmm[2] = frame.scalar(0x1d6098u, stack(0x10u));
        mix(0x1d609eu, 0x1d60a2u, 0x1d60a6u);
        xmm[1] = frame.scalar(0x1d60aau, stack(0x20u));
        frame.store_scalar(0x1d60b0u, gp[eax] + 4u, xmm[2]);
        xmm[2] = frame.scalar(0x1d60b5u, stack(0x14u));
        mix(0x1d60bbu, 0x1d60bfu, 0x1d60c3u);
        xmm[1] = frame.scalar(0x1d60c7u, stack(0x30u));
        frame.store_scalar(0x1d60cdu, gp[eax] + 8u, xmm[2]);

        xmm[2] = frame.scalar(0x1d60d2u, stack(0x24u));
        mix(0x1d60d8u, 0x1d60dcu, 0x1d60e0u);
        xmm[1] = frame.scalar(0x1d60e4u, stack(0x34u));
        frame.store_scalar(0x1d60eau, gp[ebp], xmm[2]);
        xmm[2] = frame.scalar(0x1d60efu, stack(0x28u));
        mix(0x1d60f5u, 0x1d60f9u, 0x1d60fdu);
        xmm[1] = frame.scalar(0x1d6101u, stack(0x38u));
        frame.store_scalar(0x1d6107u, gp[ebp] + 4u, xmm[2]);
        xmm[2] = frame.scalar(0x1d610cu, stack(0x2cu));
        at(0x1d6112u); xmm[2] = ordered_difference_ss(xmm[2], xmm[1]);
        at(0x1d6116u); frame.set(eax, frame.get(ebx, 1), 1);
        gp[ebx] = frame.pop(0x1d6118u);
        at(0x1d6119u); xmm[2] = ordered_mul_ss(xmm[2], xmm[0]);
        at(0x1d611du); xmm[2] = ordered_add_ss(xmm[2], xmm[1]);
        gp[esi] = frame.pop(0x1d6121u);
        frame.store_scalar(0x1d6122u, gp[ebp] + 8u, xmm[2]);
        gp[ebp] = frame.pop(0x1d6127u);
        at(0x1d6128u); gp[esp] = flags.plus(gp[esp], 0x30u, 4);
        frame.finish(0x1d612bu, 8);
    }

    bool sample_secondary() {
        at(0x1d5fc1u);
        if (flags.zf) return false;
        gp[eax] = frame.read(0x1d5fc7u, gp[edi] + 0x20u);
        at(0x1d5fcau); flags.minus(gp[eax], gp[edx], 4);
        xmm[0] = frame.scalar(0x1d5fccu, 0x46a188u);
        at(0x1d5fd4u); gp[ecx] = gp[edi] + 0x20u;
        at(0x1d5fd7u);
        if (flags.zf) return false;
        test_clip(0x1d5fddu, gp[ecx] + 6u);
        at(0x1d5fe1u);
        if (!flags.zf) {
            xmm[1] = frame.scalar(0x1d5fe3u, gp[edi] + 0x80u);
            at(0x1d5febu); flags.scalar_compare(xmm[1], xmm[0], false);
            at(0x1d5feeu);
            if (!flags.cf) {
                gp[edx] = frame.read(0x1d5ff0u, stack(0x40u));
                frame.push(0x1d5ff4u, gp[edx]);
                at(0x1d5ff5u); gp[esi] = gp[ebp];
                frame.call_owner(0x1d5ff7u, 0x1ceeb0u, 0x1d5ffcu, 4);
                gp[ebx] = frame.pop(0x1d5ffcu);
                restore(0x1d5ffdu, 0x1d5ffeu, 0x1d5fffu, 0x1d6002u);
                return true;
            }
        }

        flags.minus(frame.read(0x1d6005u, gp[ecx]), gp[edx], 4);
        at(0x1d6007u);
        if (flags.zf) return false;
        test_clip(0x1d600du, gp[ecx] + 6u);
        at(0x1d6011u);
        if (flags.zf) return false;
        xmm[1] = frame.scalar(0x1d6017u, 0x46a0ecu);
        flags.scalar_compare(xmm[1], frame.scalar(0x1d601fu, gp[edi] + 0x80u), false);
        at(0x1d6026u);
        if (!flags.cf) return false;
        xmm[1] = frame.scalar(0x1d602cu, gp[edi] + 0x80u);
        at(0x1d6034u); flags.scalar_compare(xmm[1], xmm[0], false);
        at(0x1d6037u);
        if (!flags.cf) return false;
        sample_blend();
        return true;
    }

    void sample_base() {
        xmm[0] = frame.scalar(0x1d613cu, gp[edi] + 0x18u);
        xmm[0] = ordered_mul_ss(xmm[0], frame.scalar(0x1d6141u, 0x46a20cu));
        gp[edx] = frame.read(0x1d6149u, stack(0x40u));
        frame.store_scalar(0x1d614du, stack(0x44u), xmm[0]);
        xmm[0] = frame.scalar(0x1d6153u, gp[edi] + 0x1cu);
        frame.push(0x1d6158u, gp[edx]);
        at(0x1d6159u); gp[ebx] = stack(0x34u);
        at(0x1d615du); gp[ecx] = gp[edi];
        frame.call_owner(0x1d615fu, 0x1cef30u, 0x1d6164u, 4);
        xmm[0] = frame.scalar(0x1d6164u, stack(0x44u));
        xmm[1] = frame.scalar(0x1d616au, stack(0x30u));
        at(0x1d6170u); xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        frame.store_scalar(0x1d6174u, gp[ebp], xmm[1]);
        at(0x1d6179u); xmm[1] = xmm[0];
        xmm[1] = ordered_mul_ss(xmm[1], frame.scalar(0x1d617cu, stack(0x34u)));
        frame.store_scalar(0x1d6182u, gp[ebp] + 4u, xmm[1]);
        xmm[1] = frame.scalar(0x1d6187u, stack(0x38u));
        at(0x1d618du); xmm[1] = ordered_mul_ss(xmm[1], xmm[0]);
        frame.store_scalar(0x1d6191u, gp[ebp] + 8u, xmm[1]);
        at(0x1d6196u); frame.set(eax, 1u, 1);
    }

    void base_or_empty() {
        gp[ecx] = frame.read(0x1d612eu, gp[edi]);
        at(0x1d6130u); frame.set(eax, flags.logic(0u, 1), 1);
        at(0x1d6132u); flags.minus(gp[ecx], gp[edx], 4);
        at(0x1d6134u);
        if (!flags.zf) {
            test_clip(0x1d6136u, gp[edi] + 6u);
            at(0x1d613au);
            if (!flags.zf) sample_base();
        }
        gp[ebx] = frame.pop(0x1d6198u);
        restore(0x1d6199u, 0x1d619au, 0x1d619bu, 0x1d619eu);
    }

public:
    explicit Query(Frame &value) : frame(value) {}

    void run() {
        load_al(0x1d5f80u, 0x47c1b5u);
        at(0x1d5f85u); gp[esp] = flags.minus(gp[esp], 0x30u, 4);
        frame.push(0x1d5f88u, gp[ebp]);
        gp[ebp] = frame.read(0x1d5f89u, stack(0x3cu));
        at(0x1d5f8du); gp[edx] = flags.logic(0xffffffffu, 4);
        test_al(0x1d5f90u);
        frame.push(0x1d5f92u, gp[esi]);
        if (sample_override()) return;

        load_al(0x1d5fb9u, 0x47c1b4u);
        test_al(0x1d5fbeu);
        frame.push(0x1d5fc0u, gp[ebx]);
        if (!sample_secondary()) base_or_empty();
    }
};

inline void run_query(SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi,
                      SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
                      const SourcePhysicsContactRecordObserver &observe) {
    physics_step_detail::FpScope scope(abi.floating_point.value_or(fp));
    WorldState state(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    state.load(abi);
    Frame frame(state);
    try {
        Query(frame).run();
    } catch (...) {
        abi = state.save();
        throw;
    }
    abi = state.save();
}
} // namespace halo2::native_tu15_animation_translation
