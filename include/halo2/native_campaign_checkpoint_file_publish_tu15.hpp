#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCheckpointFilePublishPhaseTu15 { begin, allocation_returned, submission_returned };

// Original 21BC00 checkpoint file publication. The selected slot arrives in
// AX. The original staging, write submission, and wait services own their
// retained frames. Staged and direct writes share the same byte-count gate.
void native_campaign_checkpoint_file_publish_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {},
    NativeCheckpointFilePublishPhaseTu15 = NativeCheckpointFilePublishPhaseTu15::begin);

} // namespace halo2
