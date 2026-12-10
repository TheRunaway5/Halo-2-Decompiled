#include "halo2/native_campaign_checkpoint_staging_sweep_tu15.hpp"

#include "halo2/native_campaign_checkpoint_staging_release_tu15.hpp"
#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word physical_head = 0x4f2d2cu;
constexpr Word completion = 0x21bb50u;

void call_sweep_callback(Frame &s, Word target) {
    if (target != completion) {
        s.call(0x12ef2fu, target, 0x12ef31u, 8u);
        return;
    }
    const auto expected_sp = s.gp[4] + 8u;
    s.push_word(0x12ef2fu, 0x12ef31u);
    auto abi = s.save();
    try {
        native_campaign_checkpoint_staging_complete_tu15(s.memory, abi,
            *abi.floating_point, s.services, s.observe);
    } catch (...) {
        s.load(abi);
        throw;
    }
    s.load(abi);
    if (s.gp[4] != expected_sp)
        throw std::runtime_error("Checkpoint staging callback returned an unbalanced frame");
}

// Walk the current list again after the callback. If it removed the saved
// header, resume from the new head without reading the retired allocation.
void resume_callback_sweep(Frame &s) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    s.at(0x12ef37u);
    flags.logic(ecx, 4u);
    s.at(0x12ef39u);
    eax = ecx;
    s.at(0x12ef3bu);
    if (!flags.zf) {
        s.at(0x12ef3du);
        for (;;) {
            s.at(0x12ef40u);
            flags.minus(eax, esi, 4u);
            s.at(0x12ef42u);
            if (flags.zf) {
                esi = s.read(0x12ef4fu, esi + 0x20u);
                return;
            }
            eax = s.read(0x12ef44u, eax + 0x20u);
            s.at(0x12ef47u);
            flags.logic(eax, 4u);
            s.at(0x12ef49u);
            if (flags.zf)
                break;
        }
    }
    s.at(0x12ef4bu);
    esi = ecx;
    s.at(0x12ef4du);
}

void sweep(Frame &s, Word continuation) {
    auto &[eax, ecx, edx, ebx, esp, ebp, esi, edi] = s.gp;
    auto &flags = s.flags;
    ecx = s.read(0x12ef10u, physical_head);
    s.at(0x12ef16u);
    flags.logic(ecx, 4u);
    s.push_word(0x12ef18u, esi);
    s.at(0x12ef19u);
    esi = ecx;
    s.at(0x12ef1bu);
    if (!flags.zf) {
        s.at(0x12ef1du);
        do {
            eax = s.read(0x12ef20u, esi + 0x14u);
            s.at(0x12ef23u);
            flags.logic(eax, 4u);
            s.at(0x12ef25u);
            if (!flags.zf) {
                ecx = s.read(0x12ef27u, esi + 0x10u);
                edx = s.read(0x12ef2au, esi + 8u);
                s.push_word(0x12ef2du, ecx);
                s.push_word(0x12ef2eu, edx);
                call_sweep_callback(s, eax);
                ecx = s.read(0x12ef31u, physical_head);
            }
            resume_callback_sweep(s);
            s.at(0x12ef52u);
            flags.logic(esi, 4u);
            s.at(0x12ef54u);
        } while (!flags.zf);
    }
    esi = s.pop_word(0x12ef56u);
    s.finish(0x12ef57u, continuation);
}
} // namespace

void native_campaign_checkpoint_staging_sweep_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    const auto continuation = r(memory, abi.gp[4], 4u);
    if (continuation != 0x12f115u && continuation != 0x1499a8u)
        throw std::runtime_error("Checkpoint allocation sweep requires its original caller");
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        sweep(frame, continuation);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

} // namespace halo2
