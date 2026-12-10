#pragma once

#include "halo2/physics_world_runtime.hpp"

namespace halo2 {

// Original game_safe_to_save evaluator 2B3910. The caller frame supplies the
// opcode, thread datum and initial-evaluation flag. The evaluator consumes
// the actual return and all three arguments. Required owners are the full
// 22CB90 predicate and the 211DA0 HS result publication, each with RET0.
void native_campaign_hs_save_evaluator_tu15(SourcePhysicsContactMemory &,
    SourcePhysicsWorldRuntimeAbi &, const SourcePhysicsWorldRuntimeServices &,
    const SourcePhysicsContactRecordObserver & = {});

} // namespace halo2
