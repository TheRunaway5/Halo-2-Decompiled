#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// The first 126942 callback, 1CC0E0, with its ordinary zero argument.
// The 1CB6B0 physics scope uses native deferred-reference and object scans
// and calls the selected native physics and CRT owners through services.
void native_campaign_checkpoint_prepare_physics_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

// 1CC0F0 accepts the existing callback frame after 1CB6B0 returns, with saved
// ESI and EBX still on the stack. It resets both real constraint data arrays.
void native_campaign_checkpoint_resume_prepare_physics_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

// Clone attachment and leaf refresh enter the same pressure owner and quiet
// dirty-object gate with the original return word already on the stack.
bool native_tu15_clone_object_physics_maintenance(SourcePhysicsContactMemory &,
    const SourcePhysicsContactRuntimeCall &, SourcePhysicsWorldRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
