#pragma once
#include "halo2/source_live_model_geometry_tu15.hpp"
#include "model_material_runs.hpp"

namespace halo2 {
class ModelFramePoseCache;

// An admitted live base can supersede the collector's selected records.
// Still evaluate the original WORLD pose and validate every selected section.
void validate_selected_model_pose(std::uint32_t owner,unsigned lod,const RenderModel&,
    std::span<const Transform>,std::span<const unsigned> sections,const SourceLiveModelPoseProviderTu15&);

// Loose WORLD objects can bake their fixed material offset directly into the
// selection. Keep the source ordinals and offset with the same immutable data.
struct ModelBaseVertices {
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> ordinals;
    unsigned material_base{};
    ModelMaterialRuns material_runs;
};

struct RetainedModelDraws : ModelBaseVertices {
    static std::shared_ptr<const ModelBaseVertices> select(ModelFramePoseCache&,
        std::uint32_t owner,std::uint32_t definition,std::uint32_t render_model,
        std::span<const SourceLiveModelBaseDrawTu15>,std::span<const RenderModel,6>,
        const SourceDynamicModelShaders&,std::span<const Transform>,const SourceModelShaderView&,
        unsigned material_base=0);
private:
    struct Draw {
        unsigned section,stipple;
        std::vector<unsigned> slots;
        bool operator==(const Draw&)const=default;
    };
    std::vector<Draw> draws;
    const SourceDynamicModelShaders* shaders{};
    std::uint64_t publication{};
};
}
