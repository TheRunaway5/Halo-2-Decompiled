#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCampaignSaveStateFlagsStageTu15 { state_veto, next_safety_pending };

// Original 22CC28 after both player-unit checks clear. A clear result leaves
// the caller at 22CC45, before the F9FC0 biped check.
NativeCampaignSaveStateFlagsStageTu15 native_campaign_save_state_flags_stage_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
