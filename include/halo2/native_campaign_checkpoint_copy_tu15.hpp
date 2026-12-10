#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original 126991 through 1269DA, entered after the real 21BC00 file
// publication has returned. The source frame still owns saved EDI, saved
// ESI and the 12E64F or 126C8C return address. Reopens the ordinary physics checkpoint
// scope through 1CC130. Selected object or island rebuild dependencies
// require their actual native owners through services.required_owner.
void native_campaign_checkpoint_copy_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

// The original second prepare owner at 47A8E4, called through 126942.
// Consumes its single stack argument and returns to 126944.
void native_campaign_checkpoint_prepare_activity_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
