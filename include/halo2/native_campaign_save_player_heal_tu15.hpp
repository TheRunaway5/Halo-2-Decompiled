#pragma once

#include "halo2/native_tu15_physics_frame.hpp"
#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original 22CCD0 on the accepted 22CB38 call frame (return 22CB3D).
void native_campaign_save_player_heal_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

// Semantic 22CCD0. The caller owns save acceptance and its subsequent
// pending publication. Only admitted player units are updated here.
void native_campaign_heal_players_for_save_tu15(SourcePhysicsContactMemory &,
    NativeTu15PhysicsFrameFp &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
