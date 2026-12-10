#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {
// Descriptor 92 at 1B0128 checks the actor's target and may issue unit action
// 0x1D before returning the default behavior selector.
bool native_campaign_ai_behavior_score_92_tu15_try_run(SourcePhysicsContactMemory &,
    SourcePhysicsContactImage, const SourcePhysicsContactRuntimeCall &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver &);
}
