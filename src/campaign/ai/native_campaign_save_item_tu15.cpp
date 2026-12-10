#include "halo2/native_campaign_save_item_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "physics/runtime/native_tu15_object_scan.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;

constexpr Word diagnostic = 0x47c914u;
constexpr Word item_return = 0x22cbf1u;
constexpr Word item_types = (1u << 2u) | (1u << 3u) | (1u << 4u);

void store(Frame &frame, Word site, Word address, Word value, unsigned size) {
    frame.at(site);
    w(frame.memory, frame.observe, site, address, size, value);
}

bool item_veto(Frame &frame) {
    auto &eax = frame.gp[0];
    auto &ecx = frame.gp[1];
    auto &edx = frame.gp[2];
    auto &ebx = frame.gp[3];
    auto &esp = frame.gp[4];
    frame.at(0xfbfc0u);
    esp = frame.flags.minus(esp, 0x14u, 4u);
    frame.push_word(0xfbfc3u, ebx);
    frame.at(0xfbfc4u);
    const auto scan = eax = esp + 8u;
    frame.at(0xfbfc8u);
    ebx = frame.flags.logic(0u, 4u);
    frame.push_word(0xfbfcau, scan);
    frame.store(0xfbfcbu, scan + 0xcu, 0x86868686u);
    frame.store(0xfbfd3u, scan, item_types);
    store(frame, 0xfbfdbu, scan + 4u, 1u, 1u);
    store(frame, 0xfbfe0u, scan + 6u, 0u, 2u);
    frame.store(0xfbfe5u, scan + 8u, 0xffffffffu);
    frame.push_word(0xfbfedu, 0xfbff2u);
    native_object_scan_detail::run_source_abi(frame);
    frame.at(0xfbff2u);
    frame.flags.minus(eax, ebx, 4u);
    frame.store(0xfbff4u, esp + 4u, eax);
    frame.at(0xfbff8u);
    if (eax != ebx)
        frame.at(0xfbffau);

    // The shared scan advances between matching weapons, equipment and
    // garbage. A null body terminates the scan even if a later row is usable.
    bool found = false;
    while (eax != ebx) {
        const auto state = frame.read(0xfc000u, eax + 0x12eu, 2u);
        frame.flags.minus(state, ebx & 0xffffu, 2u);
        frame.at(0xfc007u);
        if (std::bit_cast<std::int16_t>(std::uint16_t(state)) >
            std::bit_cast<std::int16_t>(std::uint16_t(ebx))) {
            found = true;
            break;
        }
        frame.at(0xfc009u);
        ecx = esp + 8u;
        frame.push_word(0xfc00du, ecx);
        frame.push_word(0xfc00eu, 0xfc013u);
        native_object_scan_detail::run_source_abi(frame);
        frame.at(0xfc013u);
        frame.flags.minus(eax, ebx, 4u);
        frame.store(0xfc015u, esp + 4u, eax);
        frame.at(0xfc019u);
    }

    if (found) {
        eax = frame.read(0xfc024u, esp + 0x1cu);
        edx = frame.read(0xfc028u, esp + 0x10u);
        frame.store(0xfc02cu, eax, edx);
        frame.at(0xfc02eu);
        frame.set(0, 1u, 1u);
    } else {
        frame.at(0xfc01bu);
        frame.set(0, frame.reg(3, 1u), 1u);
    }
    ebx = frame.pop_word(found ? 0xfc030u : 0xfc01du);
    frame.at(found ? 0xfc031u : 0xfc01eu);
    esp = frame.flags.plus(esp, 0x14u, 4u);
    frame.finish(found ? 0xfc034u : 0xfc021u, item_return, 4u);
    return found;
}
} // namespace

void native_campaign_save_item_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    try {
        item_veto(frame);
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
}

NativeCampaignSaveItemStageTu15 native_campaign_save_item_stage_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    bool veto{};
    try {
        frame.push_word(0x22cbe7u, diagnostic);
        frame.push_word(0x22cbecu, item_return);
        veto = item_veto(frame);
        frame.at(item_return);
        frame.flags.logic(frame.reg(0, 1u), 1u);
        frame.at(0x22cbf3u);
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
    return veto ? NativeCampaignSaveItemStageTu15::item_veto
                : NativeCampaignSaveItemStageTu15::next_safety_pending;
}
} // namespace halo2
