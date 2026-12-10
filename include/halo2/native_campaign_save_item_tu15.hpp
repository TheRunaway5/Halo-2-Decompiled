#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original FBFC0 item check on the save predicate's 22CBEC call path.
void native_campaign_save_item_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

enum class NativeCampaignSaveItemStageTu15 { item_veto, next_safety_pending };

// Continues the actual 22CBE7 projectile-miss frame. The two outcomes are a
// completed save veto and the parent suspended at 22CBF5 for the next check.
NativeCampaignSaveItemStageTu15 native_campaign_save_item_stage_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
