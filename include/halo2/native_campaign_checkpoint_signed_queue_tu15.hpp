#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// The 2B7780 signed read and its 1AB3E0 request producer. This consumes the
// original 21DF11 frame, constructs the job, and publishes through the native
// shared queue. Callers supply the queue's synchronization owners.
void native_campaign_checkpoint_signed_queue_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// The 2B7BD0 signed publication producer, from original 21DF81.
void native_campaign_checkpoint_signed_write_queue_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// The 1AB3C0 queue callback, entered from the original worker at 123639.
// It forwards the signed-read or signed-write request to its actual owner.
void native_campaign_checkpoint_signed_worker_handoff_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
