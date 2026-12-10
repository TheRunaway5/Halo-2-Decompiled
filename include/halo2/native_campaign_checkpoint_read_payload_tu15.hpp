#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// The original 126C7D caller supplies the destination, length and profile.
// The request and resource owners perform the file transfer and publish its
// completion. This reader keeps the original wait and resource-pump order.
void native_campaign_checkpoint_read_payload_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
