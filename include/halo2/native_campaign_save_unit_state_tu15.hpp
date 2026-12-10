#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original CE650, called by campaign save safety at 22CC03.
void native_campaign_save_unit_state_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

enum class NativeCampaignSaveUnitStateStageTu15 { unit_state_veto, next_safety_pending };

// Continues the actual effect-miss frame at 22CBFE. A clear result leaves
// the parent at 22CC0C, where it prepares the separate 150A60 check.
NativeCampaignSaveUnitStateStageTu15 native_campaign_save_unit_state_stage_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
