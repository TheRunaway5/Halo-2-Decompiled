#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original third checkpoint preparation callback at 171E50. Occupied local
// views call the native BSP point-location owner with their retained camera
// points. The caller's complete argument and return frame stays live.
void native_campaign_checkpoint_locations_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Original 171EB2 -> 11E600 camera lookup, including the selected BSP's
// native packed-leaf traversal. No translated point-query route is used.
void native_campaign_checkpoint_point_location_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
