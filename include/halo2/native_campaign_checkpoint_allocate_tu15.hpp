#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original 21BC34 -> 12FF10 in checkpoint mode ECX=0. Its four source
// arguments are the requested length and the three allocator attributes.
// The native timestamp source and selected page provider retain their real
// boundaries. An allocation refusal returns zero without running a retry.
void native_campaign_checkpoint_allocate_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
