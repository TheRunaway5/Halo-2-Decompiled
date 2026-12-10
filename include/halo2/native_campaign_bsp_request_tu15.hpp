#pragma once

#include "halo2/physics_contact_record.hpp"

#include <optional>
#include <stdexcept>

namespace halo2 {

class CampaignBspResourceRejectedTu15 : public std::runtime_error {
public:
    explicit CampaignBspResourceRejectedTu15(std::uint16_t target)
        :std::runtime_error("Original campaign BSP resource publication failed"),target_(target) {}
    std::uint16_t target() const { return target_; }
private:
    std::uint16_t target_;
};

// Original 12E360. A valid request replaces the queued BSP, or cancels a
// queued change when it selects the currently resident BSP.
void native_campaign_request_bsp_tu15(SourcePhysicsContactMemory &,std::int16_t target,
    const SourcePhysicsContactRecordObserver & = {});

// 12DFC3 and 12E858. The request remains in retained DATA across the loader.
std::optional<std::int16_t> native_campaign_pending_bsp_tu15(const SourcePhysicsContactMemory &);

// 11E984..11EA0D, after the previous BSP's resource-retirement call.
// Publish the new ordinal with no resident BSP, collision or lightmap.
void native_campaign_stage_bsp_resources_tu15(SourcePhysicsContactMemory &,std::uint16_t target,
    const SourcePhysicsContactRecordObserver & = {});

// 11EA9B. The resource owner returned false and never published a BSP.
void native_campaign_reject_bsp_resources_tu15(SourcePhysicsContactMemory &,
    const SourcePhysicsContactRecordObserver & = {});

// The shared 12E850 completion notice. The failed path publishes this
// before entering recovery at 12E8E3, with the request still active.
void native_campaign_publish_bsp_completion_notice_tu15(SourcePhysicsContactMemory &,
    const SourcePhysicsContactRecordObserver & = {});

// Successful 12E850 continuation. Publish the completion notice and retire
// the original queue after the new World BSP and its callbacks are active.
void native_campaign_complete_bsp_tu15(SourcePhysicsContactMemory &,
    const SourcePhysicsContactRecordObserver & = {});

}
