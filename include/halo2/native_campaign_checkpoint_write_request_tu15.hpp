#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCheckpointWriteRequestPhaseTu15 { begin, record_acquired };

// 1AAC60 submits a checkpoint write through the shared cache request queue.
// EAX is the optional byte-count output, and EBX is the completion byte.
void native_campaign_checkpoint_write_request_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {},
    NativeCheckpointWriteRequestPhaseTu15 = NativeCheckpointWriteRequestPhaseTu15::begin);

} // namespace halo2
