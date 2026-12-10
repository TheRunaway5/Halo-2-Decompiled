#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original 22CB42..22CB58 after the accepted request returns from 12E2A0.
// The caller still owns the complete 22CA50 prologue and preceding actions.
void native_campaign_save_timestamp_tail_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Same timestamp publication for a native accepted save. The caller owns
// request acceptance and must reach this phase before capturing a checkpoint.
void native_campaign_publish_accepted_save_timestamp_tu15(SourcePhysicsContactMemory &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
