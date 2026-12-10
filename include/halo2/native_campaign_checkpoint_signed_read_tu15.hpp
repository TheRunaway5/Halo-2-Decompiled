#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// 21DEC0 resolves the original profile selector in EDI, builds the path to
// auxilary.bin, and submits the signed read through 2B7780. Includes the
// 21CAC0 path controller, 21D210 profile lookup, and 125200 path append.
// The caller owns the original wait/pump services and the signed read queue.
void native_campaign_checkpoint_signed_read_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// 21DF30 uses the same original profile path, then submits through 2B7BD0.
// Admits the two original durable publication callers.
void native_campaign_checkpoint_signed_write_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
