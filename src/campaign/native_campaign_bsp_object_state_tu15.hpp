#pragma once

#include "campaign/ai/native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2::native_campaign_bsp_object_state_tu15 {
using namespace native_campaign_ai_behavior_score_detail;

inline constexpr Word initialize = 0xd7320u;
inline constexpr Word reset = 0xd7360u;
inline constexpr Word state = 0x4ecbf4u;

inline void publish_registered_state(Frame &s, Word continuation) {
    s.gp[7] = s.pop_word(0xd734fu);
    s.store(0xd7350u, state, s.gp[6]);
    s.gp[6] = s.pop_word(0xd7356u);
    s.gp[1] = s.pop_word(0xd7357u);
    s.finish(0xd7358u, continuation);
}

inline void run(SourcePhysicsContactMemory &memory, Word entry, SourcePhysicsWorldRuntimeAbi &abi,
    SourcePhysicsFactoryFloatingPoint fp, const SourcePhysicsWorldRuntimeServices &services,
    const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame s(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    s.load(abi);
    const auto continuation = r(memory, s.gp[4], 4u);
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    try {
        if (entry == initialize) {
            s.push_word(0xd7320u, ecx);
            eax = s.read(0xd7321u, 0x4f2954u);
            ecx = s.read(0xd7326u, 0x4f2950u);
            s.push_word(0xd732cu, esi);
            s.push_word(0xd732du, edi);
            s.at(0xd732eu);
            edi = 4u;
            s.at(0xd7333u);
            esi = eax + ecx;
            s.at(0xd7336u);
            eax = s.flags.plus(eax, edi, 4u);
            s.store(0xd7338u, 0x4f2954u, eax);
            s.push_word(0xd733du, 0x4f295cu);
            s.at(0xd7342u);
            eax = esp + 12u;
            s.store(0xd7346u, esp + 12u, edi);
            s.call(0xd734au, 0x166a80u, 0xd734fu, 4u);
            publish_registered_state(s, continuation);
        } else if (entry == reset) {
            eax = s.read(0xd7360u, state);
            s.at(0xd7365u);
            w(memory, observe, 0xd7365u, eax, 2u, 0xffffu);
            s.finish(0xd736au, continuation);
        } else {
            throw std::invalid_argument("Unowned native BSP object state entry");
        }
    } catch (...) {
        abi = s.save();
        throw;
    }
    abi = s.save();
}
} // namespace halo2::native_campaign_bsp_object_state_tu15
