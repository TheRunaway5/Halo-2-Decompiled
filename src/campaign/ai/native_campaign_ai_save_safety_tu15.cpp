#include "halo2/native_campaign_ai_save_safety_tu15.hpp"

#include "halo2/native_campaign_ai_save_actor_tu15.hpp"
#include "halo2/native_campaign_ai_save_timer_tu15.hpp"
#include "halo2/native_campaign_save_biped_motion_tu15.hpp"
#include "halo2/native_campaign_save_biped_records_tu15.hpp"
#include "halo2/native_campaign_save_effect_loop_tu15.hpp"
#include "halo2/native_campaign_save_item_tu15.hpp"
#include "halo2/native_campaign_save_player_ready_tu15.hpp"
#include "halo2/native_campaign_save_player_unit_tu15.hpp"
#include "halo2/native_campaign_save_projectile_tu15.hpp"
#include "halo2/native_campaign_save_state_flags_tu15.hpp"
#include "halo2/native_campaign_save_unit_state_tu15.hpp"

namespace halo2 {

bool native_campaign_ai_save_safety_tu15(SourcePhysicsContactMemory &memory,
    SourcePhysicsWorldRuntimeAbi &abi, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    // Each clear guard leaves the same caller frame at the next original
    // instruction. A veto has already returned through the original epilogue.
    if(native_campaign_ai_save_safety_timer_stage_tu15(memory,abi,fp,services,observe) !=
        NativeCampaignAiSaveSafetyStageTu15::actor_safety_pending)return false;
    if(native_campaign_ai_save_safety_actor_stage_tu15(memory,abi,fp,services,observe) !=
        NativeCampaignAiSaveActorStageTu15::next_safety_pending)return false;
    if(native_campaign_save_projectile_stage_tu15(memory,abi,fp,services,observe) !=
        NativeCampaignSaveProjectileStageTu15::next_safety_pending)return false;
    if(native_campaign_save_item_stage_tu15(memory,abi,fp,services,observe) !=
        NativeCampaignSaveItemStageTu15::next_safety_pending)return false;
    if(native_campaign_save_effect_stage_tu15(memory,abi,fp,services,observe) !=
        NativeCampaignSaveEffectStageTu15::next_safety_pending)return false;
    if(native_campaign_save_unit_state_stage_tu15(memory,abi,fp,services,observe) !=
        NativeCampaignSaveUnitStateStageTu15::next_safety_pending)return false;
    if(native_campaign_save_player_ready_stage_tu15(memory,abi,fp,services,observe) !=
        NativeCampaignSavePlayerReadyStageTu15::next_safety_pending)return false;
    if(native_campaign_save_player_unit_stage_tu15(memory,abi,fp,services,observe) !=
        NativeCampaignSavePlayerUnitStageTu15::next_safety_pending)return false;
    if(native_campaign_save_state_flags_stage_tu15(memory,abi,fp,services,observe) !=
        NativeCampaignSaveStateFlagsStageTu15::next_safety_pending)return false;
    if(native_campaign_save_biped_motion_stage_tu15(memory,abi,fp,services,observe) !=
        NativeCampaignSaveBipedMotionStageTu15::next_safety_pending)return false;
    return native_campaign_save_biped_records_stage_tu15(memory,abi,fp,services,observe) ==
        NativeCampaignSaveBipedRecordsStageTu15::safe;
}

} // namespace halo2
