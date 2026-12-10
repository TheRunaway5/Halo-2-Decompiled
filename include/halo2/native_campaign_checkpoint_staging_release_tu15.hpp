#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original checkpoint staging retirement at 21BB90. It waits through the
// real platform callback, publishes the completed transfer result, and frees
// the staging allocation through native page and datum retirement. The
// caller gives the original two-word frame and owns platform protection,
// waits, and any associated resource callback selected by the live page.
void native_campaign_checkpoint_staging_release_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Original 21BB50 completion callback. Its ready-byte guard leaves an
// in-flight transfer with its current owner.
void native_campaign_checkpoint_staging_complete_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
