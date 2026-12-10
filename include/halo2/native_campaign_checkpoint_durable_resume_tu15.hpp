#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Restore from an original selected campaign profile. The signed read,
// map/BSP admission, and resource owners retain their original call frames.
void native_campaign_checkpoint_durable_resume_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
