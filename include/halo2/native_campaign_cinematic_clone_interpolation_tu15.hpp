#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// The clone scale command passes zero seconds to B9708 -> BC380. A present
// animation block still enters the interpolation guard and wakes ancestors.
bool native_campaign_clone_scale_zero_time_interpolation_tu15(
    SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &, SourcePhysicsWorldRuntimeAbi &,
    SourcePhysicsFactoryFloatingPoint, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
