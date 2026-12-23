#pragma once
#include "halo2/source_live_model_geometry_tu15.hpp"
#include "model_material_runs.hpp"

namespace halo2 {
class ModelFramePoseCache;
class ModelSkinStream;
struct ModelSectionIndex;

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
    // A layout hit can report admission before gathering any selected
    // vertices. The move-only packet owns the exact CPU pose or all inputs
    // needed to finish it after the local native camera has been released.
    // A different viewer or a later display can replace the cache meanwhile.
    class Packet {
        friend struct RetainedModelDraws;
        struct Skin;
        std::shared_ptr<const Skin> skin_;
        std::shared_ptr<const ModelBaseVertices> ready_;
        std::shared_ptr<const RetainedModelDraws> layout_;
        std::shared_ptr<const std::vector<Vertex>> pose_;
        std::uint64_t publication_{};
        std::uint32_t owner_{};
        unsigned lod_{};
    public:
        Packet()=default;
        Packet(Packet&&) noexcept=default;
        Packet& operator=(Packet&&) noexcept=default;
        explicit operator bool() const noexcept {return ready_ || layout_;}
        bool deferred() const noexcept {return pose_ || skin_;}
        bool pending_skin() const noexcept {return bool(skin_);}
        std::shared_ptr<const ModelBaseVertices> finish(ModelFramePoseCache&) &&;
    };
    static Packet seal(ModelFramePoseCache&,
        std::uint32_t owner,std::uint32_t definition,std::uint32_t render_model,
        std::span<const SourceLiveModelBaseDrawTu15>,std::span<const RenderModel,6>,
        const SourceDynamicModelShaders&,std::span<const Transform>,const SourceModelShaderView&,
        unsigned material_base=0,
        const std::shared_ptr<const std::array<RenderModel,6>>& pinned_lods={});
    static std::shared_ptr<const ModelBaseVertices> select(ModelFramePoseCache&,
        std::uint32_t owner,std::uint32_t definition,std::uint32_t render_model,
        std::span<const SourceLiveModelBaseDrawTu15>,std::span<const RenderModel,6>,
        const SourceDynamicModelShaders&,std::span<const Transform>,const SourceModelShaderView&,
        unsigned material_base=0,bool* plan_reused=nullptr);
    // The live vehicle collector has already validated the model and owner.
    // Preserve a separate draw, colors and depth ordinals for each command.
    static std::shared_ptr<const ModelBaseVertices> select_section(ModelFramePoseCache&,
        std::uint32_t owner,const SourceLiveModelBaseDrawTu15&,const RenderModel&,
        const SourceDynamicModelShaders&,std::span<const Transform>,const SourceModelShaderView&,
        unsigned material_base, bool &reused, bool *plan_reused=nullptr);
private:
    static std::shared_ptr<const ModelBaseVertices> admit(ModelFramePoseCache&,
        std::uint32_t owner,std::uint32_t definition,std::uint32_t render_model,
        std::span<const SourceLiveModelBaseDrawTu15>,std::span<const RenderModel,6>,
        const SourceDynamicModelShaders&,std::span<const Transform>,const SourceModelShaderView&,
        unsigned material_base,bool*,Packet*,
        const std::shared_ptr<const std::array<RenderModel,6>>& pinned_lods={});
    struct Draw {
        unsigned section,stipple;
        std::vector<unsigned> slots;
        bool operator==(const Draw&)const=default;
    };
    static std::shared_ptr<const ModelBaseVertices> gather(
        std::shared_ptr<const RetainedModelDraws>&,std::uint64_t,const SourceDynamicModelShaders&,
        std::vector<Draw>,const ModelSectionIndex&,std::span<const Vertex>,std::size_t,unsigned,
        bool *refreshed,bool defer=false,ModelSkinStream* compact=nullptr);
    static std::shared_ptr<const RetainedModelDraws> repose(
        const RetainedModelDraws&,std::uint64_t,std::span<const Vertex>,ModelSkinStream* compact=nullptr);
    std::shared_ptr<const std::vector<Draw>> draws;
    const SourceDynamicModelShaders* shaders{};
    std::uint64_t publication{};
};
}
