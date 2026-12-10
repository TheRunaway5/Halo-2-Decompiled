#pragma once

#include "halo2/physics_contact_record.hpp"

namespace halo2 {

// The retained 12694A..12698C checkpoint phase after the four prepare
// callbacks. Returns the full slot-cell operand passed to 21BC00.
std::uint32_t native_campaign_checkpoint_bookkeeping_tu15(SourcePhysicsContactMemory &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
