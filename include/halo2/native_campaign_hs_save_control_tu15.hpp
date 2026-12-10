#pragma once

#include "halo2/physics_world_runtime.hpp"

#include <array>

namespace halo2 {

struct NativeCampaignHsSaveBuiltinTu15 {
    std::uint32_t opcode, descriptor, entry, result_call;
};

inline constexpr std::array native_campaign_hs_save_builtins_tu15{
    NativeCampaignHsSaveBuiltinTu15{588u,0x459838u,0x2b3990u,0x2b39c6u},
    NativeCampaignHsSaveBuiltinTu15{589u,0x459848u,0x2b39d0u,0x2b39e0u},
    NativeCampaignHsSaveBuiltinTu15{590u,0x459858u,0x2b39f0u,0x2b3a26u},
    NativeCampaignHsSaveBuiltinTu15{591u,0x459868u,0x2b3a30u,0x2b3a66u},
    NativeCampaignHsSaveBuiltinTu15{592u,0x459878u,0x2b3a70u,0x2b3a94u},
    NativeCampaignHsSaveBuiltinTu15{880u,0x45aef0u,0x2b60b0u,0x2b60e6u},
};

// The original zero-argument checkpoint request, cancel and status
// evaluators, entered from the 211C1B HS dispatcher.
void native_campaign_hs_save_control_tu15(const NativeCampaignHsSaveBuiltinTu15 &,
    SourcePhysicsContactMemory &, SourcePhysicsWorldRuntimeAbi &, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
