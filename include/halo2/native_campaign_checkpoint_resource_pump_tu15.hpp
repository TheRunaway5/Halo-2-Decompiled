#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original 21BCC5 -> 128870 during a direct checkpoint-file wait. The real
// millisecond clock, resource manager and selected resource children retain
// their original owners.
void native_campaign_checkpoint_resource_pump_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// The original 2DBF74 yield wrapper used by the two checkpoint file waits.
void native_campaign_checkpoint_worker_yield_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
