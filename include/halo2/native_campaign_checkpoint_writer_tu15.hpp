#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCheckpointWriterPhaseTu15 { begin, preparation_returned };

// 126930 walks the registered preparation callbacks, publishes the newest
// save slot, and then copies the arena record before reopening physics work.
void native_campaign_checkpoint_writer_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {},
    NativeCheckpointWriterPhaseTu15 = NativeCheckpointWriterPhaseTu15::begin);

} // namespace halo2
