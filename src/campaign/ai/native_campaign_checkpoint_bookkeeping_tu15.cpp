#include "halo2/native_campaign_checkpoint_bookkeeping_tu15.hpp"

#include "native_campaign_checkpoint_slot_tu15.hpp"

namespace halo2 {

std::uint32_t native_campaign_checkpoint_bookkeeping_tu15(SourcePhysicsContactMemory &memory,
    const SourcePhysicsContactRecordObserver &observe) {
    const SourcePhysicsWorldRuntimeServices services;
    native_campaign_ai_behavior_score_detail::Frame frame{
        memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    frame.gp = {};
    return native_campaign_checkpoint_slot_detail::rotate_slot(frame);
}

} // namespace halo2
