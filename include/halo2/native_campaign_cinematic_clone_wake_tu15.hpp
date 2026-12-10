#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Execute BBBC0 with the deferred flag established at BB7E5, then prepare
// the actual BB808 -> BF050 frame. The root and network tests use live state.
void native_campaign_clone_attachment_wake_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Resume a completed BB808 rebuild at BB80D. Publish updates and return from
// BB3E0 to the enclosing BAF10 caller, with actual child services as needed.
void native_campaign_clone_attachment_after_refresh_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
