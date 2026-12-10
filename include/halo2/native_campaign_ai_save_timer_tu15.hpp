#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// TU1.5 timer owner 22CC70, entered by the genuine 22CB9D call.
void native_campaign_ai_save_timer_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

enum class NativeCampaignAiSaveSafetyStageTu15 { timer_veto, actor_safety_pending };

// Execute 22CB90 through its timer. On an open timer, the caller must resume
// the live frame at 22CBAA to enter actor safety. A veto completes the return.
NativeCampaignAiSaveSafetyStageTu15 native_campaign_ai_save_safety_timer_stage_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
