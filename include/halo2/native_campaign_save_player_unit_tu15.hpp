#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original 1509D0, reached by the save predicate at 22CC1F.
void native_campaign_save_player_unit_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

enum class NativeCampaignSavePlayerUnitStageTu15 { player_unit_veto, next_safety_pending };

// Continues 22CC1A after the preceding check clears. A miss leaves the
// retained save-safety frame at 22CC28.
NativeCampaignSavePlayerUnitStageTu15 native_campaign_save_player_unit_stage_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
