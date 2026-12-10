#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Complete TU1.5 22CB90 frame. The original caller reads AL on return and
// the selected guard can publish its diagnostic datum at 47C914.
bool native_campaign_ai_save_safety_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
