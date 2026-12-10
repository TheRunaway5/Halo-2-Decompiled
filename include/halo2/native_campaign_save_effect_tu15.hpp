#pragma once

#include "halo2/native_tu15_physics_frame.hpp"

namespace halo2 {

// Semantic 17A760 world-effect safety query after the item check clears. Its
// boolean result needs no object diagnostic write. The caller owns the frame.
bool native_campaign_save_effect_veto_tu15(const SourcePhysicsContactMemory &,
    NativeTu15PhysicsFrameFp &);

} // namespace halo2
