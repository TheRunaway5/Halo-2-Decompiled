#include "halo2/native_campaign_save_effect_entry_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"
#include "gameplay/weapons/native_tu15_effect_slot_scan.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
constexpr Word effect_return = 0x22cbfau;
constexpr Word none = 0xffffffffu;

bool has_effect(Frame &frame) {
    auto &eax = frame.gp[0];
    auto &ecx = frame.gp[1];
    auto &edx = frame.gp[2];
    auto &ebx = frame.gp[3];
    auto &esp = frame.gp[4];
    auto &ebp = frame.gp[5];
    frame.at(0x17a760u);
    esp = frame.flags.minus(esp, 0x50u, 4u);
    frame.push_word(0x17a763u, ebx);
    frame.push_word(0x17a764u, ebp);
    ebp = frame.read(0x17a765u, 0x4f720cu);
    frame.at(0x17a76bu);
    edx = frame.flags.logic(0, 4u);
    frame.at(0x17a76du);
    ecx = ebp;
    frame.at(0x17a76fu);
    frame.set(3, frame.flags.logic(0, 1u), 1u);
    frame.push_word(0x17a771u, 0x17a776u);
    auto flags = frame.flags.bits() | frame.other_flags;
    native_effect_slot_scan_detail::run(frame.memory, frame.gp, flags, frame.observe);
    frame.flags.load(flags);

    frame.at(0x17a776u);
    ecx = frame.flags.logic(none, 4u);
    frame.at(0x17a779u);
    frame.flags.minus(eax, none, 4u);
    frame.at(0x17a77cu);
    if (eax != none) {
        ecx = frame.read(0x17a77eu, ebp + 0x24u);
        edx = frame.read(0x17a781u, ebp + 0x44u);
        frame.at(0x17a784u);
        ecx = frame.flags.product(ecx, eax);
        const auto salt = std::bit_cast<std::int16_t>(std::uint16_t(frame.read(0x17a787u, ecx + edx, 2u)));
        ecx = Word(salt);
        frame.at(0x17a78bu);
        ecx = frame.flags.shift(ecx, 16u, 4u);
        frame.at(0x17a78eu);
        ecx = frame.flags.logic(ecx | eax, 4u);
    }
    frame.at(0x17a790u);
    frame.flags.minus(ecx, none, 4u);
    frame.store(0x17a793u, esp + 0xcu, ecx);
    frame.at(0x17a797u);
    if (ecx != none)
        return true;

    ebp = frame.pop_word(0x17aa9au);
    frame.at(0x17aa9bu);
    frame.set(0, frame.reg(3, 1u), 1u);
    ebx = frame.pop_word(0x17aa9du);
    frame.at(0x17aa9eu);
    esp = frame.flags.plus(esp, 0x50u, 4u);
    frame.finish(0x17aaa1u, effect_return);
    return false;
}
} // namespace

NativeCampaignSaveEffectEntryTu15 native_campaign_save_effect_entry_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    bool populated{};
    try {
        frame.push_word(0x22cbf5u, effect_return);
        populated = has_effect(frame);
        if (!populated) {
            frame.at(effect_return);
            frame.flags.logic(frame.reg(0, 1u), 1u);
            frame.at(0x22cbfcu);
        }
    } catch (...) {
        abi = frame.save();
        throw;
    }
    abi = frame.save();
    return populated ? NativeCampaignSaveEffectEntryTu15::effect_loop_pending
                     : NativeCampaignSaveEffectEntryTu15::next_safety_pending;
}
} // namespace halo2
