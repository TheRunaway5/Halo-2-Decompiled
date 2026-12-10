#pragma once

#include "campaign/native_campaign_bsp_pre_switch_objects_tu15.hpp"
#include "campaign/scripting/native_campaign_cinematic_clone_internal_tu15.hpp"

namespace halo2::native_campaign_bsp_object_retirement_tu15 {
using namespace native_campaign_ai_behavior_score_detail;
namespace outer = native_campaign_bsp_pre_switch_objects_tu15;

inline void classify_object_definition(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0xd7ed0u, ebx);
    s.at(0xd7ed1u);
    ebx = 1u;
    s.at(0xd7ed6u);
    ebx = flags.shift(ebx, ecx & 31u, 4u);
    s.at(0xd7ed8u);
    flags.logic(ebx & 0x199fu, 4u);
    s.at(0xd7edeu);
    s.set(0, !flags.zf, 1u);
    s.at(0xd7ee1u);
    flags.logic(eax & 0xffu, 1u);
    s.at(0xd7ee3u);
    if (flags.zf) {
        s.at(0xd7ee5u);
        flags.logic(ebx & 0x40u, 1u);
        s.at(0xd7ee8u);
        if (!flags.zf) {
            s.at(0xd7eeau);
            edx = flags.logic(edx & 0xffffu, 4u);
            s.push_word(0xd7ef0u, esi);
            esi = s.read(0xd7ef1u, 0x4f0414u);
            s.at(0xd7ef7u);
            edx = flags.shift(edx, 4u, 4u);
            edx = s.read(0xd7efau, edx + esi + 8u);
            s.at(0xd7efeu);
            flags.logic(edx, 4u);
            s.at(0xd7f00u);
            if (!flags.zf) {
                ecx = s.read(0xd7f02u, edx + 0x38u);
                s.at(0xd7f05u);
                flags.minus(ecx, outer::none, 4u);
                s.at(0xd7f08u);
                if (!flags.zf) {
                    s.at(0xd7f0au);
                    ecx = flags.logic(ecx & 0xffffu, 4u);
                    s.at(0xd7f10u);
                    ecx = flags.shift(ecx, 4u, 4u);
                    eax = s.read(0xd7f13u, ecx + esi + 8u);
                    ecx = s.read(0xd7f17u, eax + 0x60u);
                    s.at(0xd7f1au);
                    flags.logic(ecx, 4u);
                    s.at(0xd7f1cu);
                    s.set(0, !flags.zf && flags.sf == flags.of, 1u);
                }
            }
            esi = s.pop_word(0xd7f1fu);
        }
    }
    ebx = s.pop_word(0xd7f20u);
    s.finish(0xd7f21u, continuation);
}

inline void retire_unselected_object(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.push_word(0xd77f0u, ebp);
    ebp = s.read(0xd77f1u, outer::object_pool);
    eax = flags.logic(ebx & 0xffffu, 4u);
    s.push_word(0xd77feu, esi);
    esi = eax * 3u;
    eax = s.read(0xd7802u, ebp + 0x44u);
    esi = flags.shift(esi, 2u, 4u);
    s.push_word(0xd7808u, edi);
    edi = s.read(0xd7809u, eax + esi + 8u);
    flags.minus(s.read(0xd780du, edi + 0xacu, 2u), 0xffffu, 2u);
    bool defer = !flags.zf;
    if (!defer) {
        ecx = outer::signed_byte(s.read(0xd7817u, edi + 0xaau, 1u));
        edx = s.read(0xd781eu, edi);
        s.push_word(0xd7820u, 0xd7825u);
        classify_object_definition(s, 0xd7825u);
        flags.logic(eax & 0xffu, 1u);
        defer = !flags.zf;
    }
    if (defer) {
        ecx = s.read(0xd7829u, ebp + 0x44u);
        esi = s.read(0xd782cu, ecx + esi + 8u);
        edx = ebx;
        s.push_word(0xd7832u, 0xd7837u);
        native_campaign_clone_detail::unpark_child(s, 0xd7837u);
        edx = s.read(0xd7837u, esi + 4u);
        edx = flags.right(edx, 8u, 4u, false);
        flags.logic(edx & 1u, 1u);
        if (!flags.zf) {
            s.push_word(0xd7842u, ebx);
            s.call(0xd7843u, 0xba7e0u, 0xd7848u, 4u);
        }
        ecx = s.read(0xd7848u, esi + 4u);
        ecx = flags.logic(ecx | 0x80u, 4u);
        eax = ecx;
        s.store(0xd7853u, esi + 4u, ecx);
        eax = flags.logic(eax | 0x8000000u, 4u);
        edi = s.pop_word(0xd785bu);
        s.store(0xd785cu, esi + 4u, eax);
        esi = s.pop_word(0xd785fu);
        ebp = s.pop_word(0xd7860u);
        s.finish(0xd7861u, 0xd750bu);
        return;
    }
    eax = s.read(0xd7862u, 0x4f3218u);
    flags.minus(s.read(0xd7867u, eax + 0xcu, 1u), 4u, 1u);
    bool registered = false;
    if (flags.zf) {
        flags.minus(s.read(0xd786du, edi + 0xd4u), outer::none, 4u);
        s.set(0, !flags.zf, 1u);
        flags.logic(eax & 0xffu, 1u);
        registered = !flags.zf;
    }
    if (!registered) {
        s.push_word(0xd787bu, 1u);
        s.push_word(0xd787du, ebx);
        s.call(0xd787eu, 0xba3e0u, 0xd7883u, 8u);
        s.push_word(0xd7883u, 1u);
        s.push_word(0xd7885u, ebx);
        s.call(0xd7886u, 0xba490u, 0xd788bu, 8u);
    }
    edi = s.pop_word(0xd788bu);
    esi = s.pop_word(0xd788cu);
    ebp = s.pop_word(0xd788du);
    s.finish(0xd788eu, 0xd750bu);
}

inline bool try_run(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe = {}) {
    if (call.tail)
        return false;
    const bool retirement = call.target == 0xd77f0u && call.instruction == 0xd7506u;
    const bool classification = call.target == 0xd7ed0u && call.instruction == 0xd7f6eu;
    if ((!retirement && !classification) || r(memory, abi.gp[4], 4u) != (retirement ? 0xd750bu : 0xd7f73u))
        return false;
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        if (retirement)
            retire_unselected_object(frame);
        else
            classify_object_definition(frame, 0xd7f73u);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return true;
}
} // namespace halo2::native_campaign_bsp_object_retirement_tu15
