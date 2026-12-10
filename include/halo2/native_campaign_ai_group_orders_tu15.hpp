#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

struct NativeCampaignAiOrderScriptTu15 {
    std::uint32_t expression;
    std::uint32_t script_rows;
    std::uint32_t script_index_times_five;
};

struct NativeCampaignAiGroupOrderServicesTu15 {
    // 20B150 and 211690 must consume the retained state and perform their
    // actual work. They can refuse at their call boundaries.
    std::function<void(std::uint32_t squad, std::int16_t order, std::uint8_t force)> squad;
    std::function<void(const NativeCampaignAiOrderScriptTu15 &)> script;
};

// 27F9C0 dispatches the authored AI reference. The encounter-group arm owns
// 20B3E0 traversal, 20B0F0 publication and 29B450 script selection.
void native_campaign_ai_set_orders_tu15(SourcePhysicsContactMemory &, std::uint32_t reference,
    std::int16_t order, const NativeCampaignAiGroupOrderServicesTu15 &,
    const SourcePhysicsContactRecordObserver & = {});

// 20B3E0 is also entered with force clear. Its previous-order protection
// and child traversal still apply independently of the HS dispatcher.
void native_campaign_ai_group_order_tu15(SourcePhysicsContactMemory &, std::uint32_t group,
    std::int16_t order, std::uint8_t force, const NativeCampaignAiGroupOrderServicesTu15 &,
    const SourcePhysicsContactRecordObserver & = {});

// Existing squad-order caller 20B285 → 29B450. Carry the actual HS expression
// and execution frame into 211690, then retire the original RET 4 frame.
void native_campaign_ai_squad_order_script_call_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, const SourcePhysicsWorldRuntimeServices::RequiredOwner &,
    const SourcePhysicsContactRecordObserver & = {});

}
