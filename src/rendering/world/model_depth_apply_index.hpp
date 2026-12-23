#pragma once
#include "halo2/source_model_depth_selection.hpp"
#include "halo2/source_shadow_raw_plan.hpp"
#include <tuple>
#include <vector>

namespace halo2::detail {
// One completed, immutable camera plan. The index never crosses an observer
// callback or survives the view's depth preparation.
class ModelDepthApplyIndex {
    using Part=std::tuple<std::uint32_t,std::uint32_t,unsigned,unsigned>;
    const SourceShadowRawPlan &plan;
    std::vector<Part> receiving;
    const SourceShadowModelPart &authored(std::uint32_t model,unsigned section,unsigned part) const;
public:
    explicit ModelDepthApplyIndex(const SourceShadowRawPlan &);
    // A pose cache is keyed by the complete object handle. Keep all of
    // that object's models on the CPU if any of them supplies Apply depth.
    bool receives(std::uint32_t object) const;
    std::vector<SourceModelDepthSelection> select(std::span<const SourceModelDepthSelection>) const;
};
}
