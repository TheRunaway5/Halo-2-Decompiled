#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original FF9A0, reached by the save predicate's 22CBDE call.
void native_campaign_save_projectile_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

enum class NativeCampaignSaveProjectileStageTu15 { projectile_veto, next_safety_pending };

// Continues the actual 22CBD9 actor-miss frame. It either vetoes the save and
// returns from 22CB90 or leaves the parent suspended at 22CBE7 for FBFC0.
NativeCampaignSaveProjectileStageTu15 native_campaign_save_projectile_stage_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
