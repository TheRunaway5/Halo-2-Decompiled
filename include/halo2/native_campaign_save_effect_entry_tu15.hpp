#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

enum class NativeCampaignSaveEffectEntryTu15 { next_safety_pending, effect_loop_pending };

// Continue the live 22CBF5 item-miss frame. An empty effect array completes
// the original false return and suspends the caller at 22CBFE. A populated array
// suspends the effect owner's actual frame at 17A79D for the location loop.
NativeCampaignSaveEffectEntryTu15 native_campaign_save_effect_entry_tu15(
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
