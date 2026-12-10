#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original 211DA0 builtin result publication for an authored BOOLEAN and a
// BOOLEAN destination. The actual thread datum is in ECX and the DWORD result
// in EAX. Scenario-script type lookup and coercion require other owners.
void native_campaign_hs_boolean_publish_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

// The same original 211DA0 path for a builtin whose authored and requested
// type are both VOID.
void native_campaign_hs_void_publish_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
