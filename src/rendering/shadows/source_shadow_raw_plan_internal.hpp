#pragma once
#include "halo2/source_shadow_raw_plan.hpp"

namespace halo2::detail {
// Only the Scene can prove that every draw just passed its factory checks
// against this very root and no callback or publication has intervened.
// The public plan validator independently rechecks every draw on every call.
class ShadowScenePlanChecks {
    friend class ::halo2::SourceShadowScene;
    static void validate_new_root(const SourceShadowRawPlan&,
        std::span<const SourceShadowRawPlanMaterial>);
};
} // namespace halo2::detail
