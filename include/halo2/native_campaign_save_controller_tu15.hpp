#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCampaignSaveDecisionTu15 { returned, ordinary_accept, cinematic_accept };

// Original per-tick request controller at 22CA50. A refusal returns through
// the original epilogue. Acceptance retains the frame at 22CB32 (ordinary)
// or 22CA90 (cinematic). Its registered 22CB90 child owns the safety decision.
NativeCampaignSaveDecisionTu15 native_campaign_save_controller_decide_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Complete 22CA50. The ordinary acceptance heals players, publishes the
// deferred save and records the tick. Cinematic acceptance tail-calls the
// deferred-save publisher with the original timestamp intact.
NativeCampaignSaveDecisionTu15 native_campaign_save_controller_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
