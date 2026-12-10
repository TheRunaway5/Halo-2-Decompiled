#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original BB861 -> B92C0 for an inactive cinematic biped with no physics
// component. 1CC3F0 performs the real lookup and returns from its empty lane.
bool native_campaign_clone_active_cluster_owner_tu15(
    SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, SourcePhysicsWorldRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
