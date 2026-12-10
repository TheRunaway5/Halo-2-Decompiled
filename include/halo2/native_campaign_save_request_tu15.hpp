#pragma once

#include "halo2/physics_world_runtime.hpp"

#include <optional>

namespace halo2 {

enum class NativeCampaignSaveRequestTu15 { regular, no_timeout, immediate, cinematic_skip };

// Original request changes in 2B3990, 2B39F0, 2B3A30 and 2B60B0. Only a
// request with greater priority resets the cooldown, request time and streak.
bool native_campaign_save_request_tu15(SourcePhysicsContactMemory &, NativeCampaignSaveRequestTu15,
    const SourcePhysicsContactRecordObserver & = {});

// The original request evaluator retains the tick it loaded in EDX, even
// when an observer or an aliased field subsequently changes the stored tick.
std::optional<std::uint32_t> native_campaign_publish_save_request_tu15(SourcePhysicsContactMemory &,
    NativeCampaignSaveRequestTu15, const SourcePhysicsContactRecordObserver & = {},
    const std::function<void(std::uint32_t)> &instruction = {});

// Original 2B39D0 clears the request priority.
void native_campaign_cancel_save_request_tu15(SourcePhysicsContactMemory &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
