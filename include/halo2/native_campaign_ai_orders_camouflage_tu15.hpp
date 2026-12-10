#pragma once
#include "halo2/physics_world_runtime.hpp"
namespace halo2 {
struct NativeCampaignAiOrdersFp {std::uint32_t mxcsr=0x1f80u;};
// Whole actor camo-control1EB590, including the original unit deactivation
// D3340 and dirty-entity B7E50 gate. Borrow retained actor/unit/session owners;
// return false only for actor.unit==NONE. No action or network result supplied.
bool native_campaign_ai_orders_camouflage_tu15(SourcePhysicsContactMemory &,
    std::uint32_t actor,bool enabled,NativeCampaignAiOrdersFp &);
// 1EC8AC calls 1EB590 with EAX actor and a byte in the RET 4 stack slot.
// The caller overwrites AL and flags. SSE status remains part of the ABI.
void native_campaign_ai_order_reset_camouflage_tu15(
    SourcePhysicsContactMemory &,SourcePhysicsWorldRuntimeAbi &);
}
