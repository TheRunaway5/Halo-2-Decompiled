#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Actual TU1.5 physical allocation callback sweep at 12EF10. Its registered
// 21BB50 staging callback is native. Other callbacks retain their original
// call frames and enter the caller's required-owner service.
void native_campaign_checkpoint_staging_sweep_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
