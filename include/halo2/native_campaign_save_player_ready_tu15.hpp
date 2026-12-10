#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original 150A60, reached by the save predicate at 22CC11.
void native_campaign_save_player_ready_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

enum class NativeCampaignSavePlayerReadyStageTu15 { player_ready_veto, next_safety_pending };

// Continues 22CC0C after the previous unit check clears. A miss leaves the
// retained save-safety frame at 22CC1A for 1509D0.
NativeCampaignSavePlayerReadyStageTu15 native_campaign_save_player_ready_stage_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
