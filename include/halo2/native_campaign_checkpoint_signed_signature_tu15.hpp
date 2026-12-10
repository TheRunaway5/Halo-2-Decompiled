#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Binds the signed checkpoint worker's current-title signature calls to
// the native SDK, keyed lifecycle and SHA-1 owners. The service below that
// stack supplies the process heap's real allocation and release.
bool native_campaign_checkpoint_signed_signature_tu15(SourcePhysicsContactMemory &,
    const SourcePhysicsContactRuntimeCall &, SourcePhysicsWorldRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
