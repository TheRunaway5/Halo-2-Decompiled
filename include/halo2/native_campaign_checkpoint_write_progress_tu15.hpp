#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCheckpointWriteProgressPhaseTu15 { begin, seek_returned, write_returned };

// 1AABC0 advances one write request by at most the original write chunk size.
// The file owner supplies the seek, write, and optional close calls.
void native_campaign_checkpoint_write_progress_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {},
    NativeCheckpointWriteProgressPhaseTu15 = NativeCheckpointWriteProgressPhaseTu15::begin);

} // namespace halo2
