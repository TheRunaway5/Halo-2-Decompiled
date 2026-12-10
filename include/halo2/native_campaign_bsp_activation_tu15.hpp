#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original 11E8E0 structure BSP selection. Resource loading, collision shape
// preparation and registered subsystem callbacks retain their own ABI owners.
void native_campaign_bsp_activation_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Original 171120 instanced collision preparation, including its nested
// 24FF70 MOPP and child-shape initialization. EAX is the loaded BSP tag.
void native_campaign_bsp_prepare_collision_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
