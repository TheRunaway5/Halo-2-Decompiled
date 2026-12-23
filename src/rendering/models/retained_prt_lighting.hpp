#pragma once
#include "halo2/source_prt.hpp"
#include "model_pose_effects.hpp"

namespace halo2 {
// A SourceObjectGeometry publication owns one immutable coefficient definition
// and lighting owner for all six LODs. Never share these values with a different
// definition, lighting publication or source cache. No map views are retained.
struct RetainedPrtLighting {
    struct Sample {
        unsigned node;
        Transform world;
        std::array<float,12> inverse;
        float inverse_scale;
        SourcePrtSh rotated;
        ModelPoseEffects effects;
    };
    struct Projection {
        unsigned basis;
        decltype(SourcePrtSh::coefficients) coefficients;
        std::shared_ptr<const std::vector<ShaderVector>> values;
        ModelPoseEffects effects;
    };
    // Saturation leaves further distinct samples on their ordinary owner.
    static constexpr unsigned max_entries=32,max_vectors=256;
    std::vector<Sample> samples;
    std::vector<Projection> projections;
    unsigned vectors{};
};

struct PrtLightingBatch {
    const SourcePrtDefinition& definition;
    const SourcePrtLighting& lighting;
    RetainedPrtLighting& next;
    const RetainedPrtLighting* prior;

    SourcePrtSh sample(const RenderModel&,unsigned node,const Transform&)const;
    void append(std::vector<ShaderVector>&,unsigned lod,const SourcePrtSh&)const;
    std::vector<SourcePrtSectionBank> sections(const Cache&,const RenderModel&,unsigned lod,
        std::span<const unsigned> sections,std::span<const Transform> world_nodes)const;
};
} // namespace halo2
