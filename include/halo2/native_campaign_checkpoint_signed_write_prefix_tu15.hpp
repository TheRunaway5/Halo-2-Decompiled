#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCheckpointSignedWritePrefixTu15 {
    open_failed,
    query_existing_size,
    initialize_scratch,
};

// Original 2B7820 phase zero through the real write-open and initial header
// signing calls. Returns at the first original continuation that this prefix
// does not own, leaving the actual ABI, handle and signature context live.
NativeCheckpointSignedWritePrefixTu15 native_campaign_checkpoint_signed_write_prefix_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Complete one original 2B7820 callback for a current-title keyed request
// or an unsigned request without a header. EAX reports yield or retirement
// to the real queue owner. The keyed form requires native signature services.
void native_campaign_checkpoint_signed_write_worker_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
