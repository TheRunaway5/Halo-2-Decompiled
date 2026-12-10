#include "halo2/native_campaign_save_state_flags_tu15.hpp"

#include "native_campaign_ai_behavior_score_frame_tu15.hpp"

namespace halo2 {
namespace {
using namespace native_campaign_ai_behavior_score_detail;
constexpr Word local_players=0x4f54f0u, game_globals=0x4f3218u;

bool state_veto(Frame &frame) {
    auto &gp=frame.gp;
    gp[1]=frame.read(0x22cc28u,local_players);
    frame.set(0,frame.read(0x22cc2eu,gp[1]+5u,1u),1u);
    frame.at(0x22cc31u);
    frame.flags.logic(frame.reg(0,1u),1u);
    frame.at(0x22cc33u);
    // The game-state flag is read only if the local-player flag clears.
    if(frame.flags.zf) {
        gp[2]=frame.read(0x22cc35u,game_globals);
        frame.set(0,frame.read(0x22cc3bu,gp[2]+0x1121u,1u),1u);
        frame.at(0x22cc41u);
        frame.flags.logic(frame.reg(0,1u),1u);
        frame.at(0x22cc43u);
        if(frame.flags.zf)return false;
    }
    frame.at(0x22cc61u);
    frame.set(3,frame.flags.logic(0u,1u),1u);
    frame.at(0x22cc63u);
    frame.set(0,frame.reg(3,1u),1u);
    gp[3]=frame.pop_word(0x22cc65u);
    static_cast<void>(frame.pop_word(0x22cc66u));
    return true;
}
} // namespace

NativeCampaignSaveStateFlagsStageTu15 native_campaign_save_state_flags_stage_tu15(
    SourcePhysicsContactMemory &memory, SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    FpScope controls(abi.floating_point.value_or(fp));
    Frame frame(memory,observe,services,SourcePhysicsContactImage::TitleUpdate15);
    frame.load(abi);
    bool veto{};
    try {
        veto=state_veto(frame);
    } catch(...) {
        abi=frame.save();
        throw;
    }
    abi=frame.save();
    return veto?NativeCampaignSaveStateFlagsStageTu15::state_veto
               :NativeCampaignSaveStateFlagsStageTu15::next_safety_pending;
}

} // namespace halo2
