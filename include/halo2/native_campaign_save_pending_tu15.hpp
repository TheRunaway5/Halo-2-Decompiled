#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original 12E2A0, entered from the ordinary save CALL at 22CB3D or the
// cinematic save JMP at 22CA90. The bytes below ESP and the caller's actual
// return word belong to the source frame.
//
// A configured save sound dispatches 12E2E0 -> 18C4B0. A resident notice
// dispatches 12E32B -> 1A9D90. The services must supply those real owners
// when selected. Checkpoint capture and the ordinary timestamp follow later.
void native_campaign_save_pending_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Original 12E630, called from the main loop at 12DFD8. The actual checkpoint
// writer at 126930 and the selected locale service remain required owners.
// The deferred request is cleared after checkpoint and HUD handling.
void native_campaign_save_consume_pending_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
