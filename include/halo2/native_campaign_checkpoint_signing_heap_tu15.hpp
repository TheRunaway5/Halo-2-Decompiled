#pragma once

#include "halo2/physics_world_runtime.hpp"
#include "halo2/source_runtime_memory.hpp"

namespace halo2 {

// Admit the two original signing heap calls to the caller's retained process
// heap. The process-heap service executes the original allocation or release
// against the same memory. It owns synchronization, growth and free lists.
bool native_campaign_checkpoint_signing_heap_tu15(SourceRuntimeMemory &, NativeRuntimeAddress heap,
    SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, SourcePhysicsWorldRuntimeAbi &,
    const SourcePhysicsWorldRuntimeServices &process_heap, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
