#include "halo2/native_campaign_save_projectile_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_object_scan.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word diagnostic = 0x47c914u;
constexpr Word projectile_return = 0x22cbe3u;
constexpr Word projectile_mask = 1u << 5u;

void store(Frame &frame, Word site, Word address, Word value, unsigned size) {
    frame.at(site);
    w(frame.memory, frame.observe, site, address, size, value);
}

bool projectile_veto(Frame &frame) {
    auto &eax = frame.gp[0];
    auto &ecx = frame.gp[1];
    auto &edx = frame.gp[2];
    auto &esp = frame.gp[4];
    frame.at(0xff9a0u);
    esp = frame.flags.minus(esp, 0x14u, 4u);
    frame.at(0xff9a3u);
    const auto scan = eax = esp + 4u;
    frame.push_word(0xff9a7u, scan);
    frame.store(0xff9a8u, scan + 0xcu, 0x86868686u);
    frame.store(0xff9b0u, scan, projectile_mask);
    store(frame, 0xff9b8u, scan + 4u, 0u, 1u);
    store(frame, 0xff9bdu, scan + 6u, 0u, 2u);
    frame.store(0xff9c4u, scan + 8u, 0xffffffffu);
    frame.push_word(0xff9ccu, 0xff9d1u);
    native_object_scan_detail::run_source_abi(frame);

    frame.at(0xff9d1u);
    frame.flags.logic(eax, 4u);
    frame.at(0xff9d3u);
    // BCEE0 stops on the first matching header even when its body is null.
    // Only a non-null body lets FF9A0 copy the salted datum to the diagnostic.
    const bool found = eax != 0u;
    if (found) {
        ecx = frame.read(0xff9d5u, esp + 0xcu);
        edx = frame.read(0xff9d9u, esp + 0x18u);
        frame.store(0xff9ddu, edx, ecx);
        frame.at(0xff9dfu);
        frame.set(0, 1u, 1u);
    } else {
        frame.at(0xff9e7u);
        frame.set(0, frame.flags.logic(0u, 1u), 1u);
    }
    frame.at(found ? 0xff9e1u : 0xff9e9u);
    esp = frame.flags.plus(esp, 0x14u, 4u);
    frame.finish(found ? 0xff9e4u : 0xff9ecu, projectile_return, 4u);
    return found;
}
} // namespace

void native_campaign_save_projectile_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        projectile_veto(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

NativeCampaignSaveProjectileStageTu15 native_campaign_save_projectile_stage_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    bool veto{};
    try {
        frame.push_word(0x22cbd9u, diagnostic);
        frame.push_word(0x22cbdeu, projectile_return);
        veto = projectile_veto(frame);
        frame.at(projectile_return);
        frame.flags.logic(frame.reg(0, 1u), 1u);
        frame.at(0x22cbe5u);
        if (veto) {
            frame.at(0x22cc61u);
            frame.set(3, frame.flags.logic(0u, 1u), 1u);
            frame.at(0x22cc63u);
            frame.set(0, frame.reg(3, 1u), 1u);
            frame.gp[3] = frame.pop_word(0x22cc65u);
            static_cast<void>(frame.pop_word(0x22cc66u));
        }
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return veto ? NativeCampaignSaveProjectileStageTu15::projectile_veto
                : NativeCampaignSaveProjectileStageTu15::next_safety_pending;
}
} // namespace halo2
