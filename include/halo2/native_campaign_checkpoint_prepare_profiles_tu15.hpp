#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// 1EEDA0 is the fourth 126942 prepare callback. Its tail clears the stack
// argument and synchronizes the selected local controller profiles in
// 1EF880. The changed-profile route rebuilds the selected mapping before
// calling the actual controller refresh and persistence owners.
void native_campaign_checkpoint_prepare_profiles_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

// The original 1929B6 call to 193A4C. EAX selects the controller whose
// active settings produce one 28-byte row at 52D4A8.
void native_campaign_checkpoint_input_mapping_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
