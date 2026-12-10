#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Execute the B9460 relocation entered by BAF10 at BB1CD. Child services use
// their original frames. Once relocation returns, prepare the BB3E0 frame
// that publishes the child link.
void native_campaign_clone_attachment_position_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Execute the same relocation entered by BB3E0 at BB7DF. On return, the
// actual deferred wake frame for BBBC0 is ready at BB7E7.
void native_campaign_clone_attachment_local_position_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
