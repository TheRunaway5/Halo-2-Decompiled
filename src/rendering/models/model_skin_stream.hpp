#pragma once
#include "halo2/model.hpp"
#include "halo2/model_skin_gpu_admission.hpp"

namespace halo2 {
struct ModelSkinWorldPose;
// One immutable model on one posing lane. Expanded corners can have distinct
// materials and UVs yet require exactly the same position and directions.
// Keep only a plan for those attributes. A new palette is consumed on each
// update, and the owner keeps the complete vertex bank.
class ModelSkinStream {
    friend class ModelWorldPoseCache;
    friend struct RetainedModelDraws;
    struct Input {
        std::array<float,4> x,y,z;
        SkinBinding binding;
        int last;
    };
    struct Result { Vec3 position,normal,tangent,binormal; };
    std::vector<Input> inputs_;
    std::vector<Result> results_;
    // Only needed when the current publication still lives in results_.
    // A rejected evaluation must leave that publication intact.
    std::vector<Result> staging_;
    std::vector<std::uint32_t> indices_;
    const Vertex* source_{};
    const SkinBinding* bindings_{};
    std::size_t palette_size_{};
    // The compact CPU section path owns all pending rows. Its immutable
    // model summary covers even hidden corners. A later full view can
    // request the remaining rows under the original arithmetic controls.
    ModelSkinAdmissionStatic limits_;
    ModelSkinAdmissionStatic admission(const RenderModel&) const;
    std::vector<std::array<float,12>> palette_;
    std::vector<std::uint32_t> stamps_;
    std::uint32_t generation_{};
    unsigned pending_{},remaining_{};
    void materialize(std::span<const std::uint32_t> ordinals,bool all=false) noexcept;
    bool prepare(const RenderModel&,std::size_t palette_size);
    bool evaluate(const RenderModel&,std::span<const std::array<float,12>>,std::size_t,bool preserve,bool selected=false);
    bool update_factory(const RenderModel&,std::span<const Transform>,std::span<Vertex>,ModelSkinWorldPose&);
    void expand(std::size_t ordinal,Vertex& vertex) const noexcept {
        const auto index=indices_[ordinal];
        if(index==~0u)return;
        const auto& result=results_[index];
        vertex.position=result.position;
        vertex.normal=result.normal;
        vertex.tangent=result.tangent;
        vertex.binormal=result.binormal;
    }
    void expand_all(std::span<Vertex> vertices) noexcept {
        if(pending_)materialize({},true);
        for(std::size_t i=0;i<vertices.size();++i)expand(i,vertices[i]);
    }
public:
    // Returns false without publishing on any unsupported input. The
    // destination must be a previous full CPU pose of the very same model.
    bool update(const RenderModel&,std::span<const std::array<float,12>>,std::span<Vertex>);
    std::size_t unique_inputs() const noexcept {return inputs_.size();}
};
}
