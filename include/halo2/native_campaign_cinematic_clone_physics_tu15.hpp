#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original clone-only leaf refresh: BB89B -> 1CC290 and the rejected type-2
// component creation at 1CC2BF -> 1CC190. On a weapon without a component,
// the two 1496F0 calls and the intervening 282C10 remain actual owners.
bool native_campaign_clone_weapon_physics_owner_tu15(
    SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, SourcePhysicsWorldRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
