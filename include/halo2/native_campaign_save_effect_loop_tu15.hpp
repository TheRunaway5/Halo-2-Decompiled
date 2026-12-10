#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCampaignSaveEffectStageTu15 { effect_veto, next_safety_pending };

// Whole save caller path from 22CBF5 over mounted world-effect locations.
// Encoded first-person locations require the actual 17DCE0 owner service.
// A veto completes 22CB90. A miss leaves the caller at 22CBFE.
NativeCampaignSaveEffectStageTu15 native_campaign_save_effect_stage_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
