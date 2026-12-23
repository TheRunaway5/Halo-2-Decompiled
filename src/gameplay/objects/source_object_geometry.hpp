#pragma once
#include "gameplay/objects/source_scene_skin_stats.hpp"
#include "halo2/source_object_view.hpp"
#include "halo2/source_geometry_lod.hpp"
#include "halo2/source_prt.hpp"
#include "halo2/model_selection.hpp"
#include "halo2/appearance.hpp"
#include "halo2/model.hpp"
#include "halo2/source_transparent_parts.hpp"
#include "halo2/model_skin_submission.hpp"
#include "gameplay/objects/selected_object_section.hpp"
#include <array>
#include <functional>
#include <memory>
#include <type_traits>
#include <utility>

namespace halo2 {
class ModelWorldPoseCache;
//Resident geometry/material union shared by source MACH/BLOC scenes. Source
//section order, stream LOD and coefficient LOD stay together in each record.
class SourceObjectGeometry {
public:
    struct Lod {
        RenderModel model;
        std::vector<unsigned> sections,vertex_materials;
        std::vector<Vertex> vertices;
        // pose_world_lod may leave this bank's records in local space with
        // the WORLD palette the renderer deforms them with (deferred).
        std::vector<std::array<float,12>> palette;
        bool deferred{};
        bool ordinary_lighting{};
        SourceTransparentModelParts authored_parts;
    };
    struct Slot {unsigned material{},section{},lod{};bool prt{};unsigned shader_lod{};};
    using ViewDraw=SelectedObjectSection;
    struct ViewSelection {
        bool valid{},shader{};
        unsigned lod{};
        std::vector<unsigned> parts;
        // A different pose replaces vertex values without changing which
        // source ordinals an identical ordered part selection will admit.
        bool ordinals_valid{};
        std::uint64_t vertex_revision{};
    };
    // A transient CPU selection can leave the definition's scratch with its
    // owner. Its receipt has no authority over LOD or shader selection.
    class CpuDrawReceipt {
        friend class SourceObjectGeometry;
        ViewSelection selection;
        std::vector<unsigned> sections;
        const RenderModel *model{};
        const void *pose_owner{};
        std::uint64_t publication{};
        unsigned material_base{};
        const Vertex *records{};
        const std::uint32_t *indices{};
        std::size_t count{};
        bool ordinary{};
    };
    struct PreviousCpuDraw {
        CpuDrawReceipt &receipt;
        std::vector<Vertex> &vertices;
        std::vector<std::uint32_t> &ordinals;
        bool ordinary_lighting;
        bool reused{};
    };
    // Exact mutable presentation outputs only. The resident RenderModel/LOD,
    // shader/material catalog, section schemas and PRT definitions stay here.
    // The enclosing scene authenticates owner/executor/revision and quiesces
    // exported spans before exchanging this value; no pose is reevaluated.
    struct PresentationState {
        std::array<std::vector<Vertex>,6> vertices;
        std::array<std::vector<std::array<float,12>>,6> palettes;
        std::array<bool,6> deferred{};
        std::array<std::vector<unsigned>,6> active_sections;
        std::array<ViewDraw,4> views;
        std::array<ViewSelection,4> selections;
        std::array<std::int8_t,4> previous_lod;
    };
    PresentationState capture_presentation()const {
        publish_pending();
        PresentationState out;
        for(unsigned n=0;n<6;++n){out.vertices[n]=lods[n].vertices;out.palettes[n]=lods[n].palette;out.deferred[n]=lods[n].deferred;}
        out.active_sections=active_sections;out.views=views;
        out.selections=view_selection;out.previous_lod=previous_lod;return out;
    }
    void exchange_presentation(PresentationState &state)noexcept {
        // The restored banks replace every live bank, including one whose
        // cached publication was never copied; that publication is retired.
        pending_poses.fill({});
        pose_publications.fill({});
        static_assert(std::is_nothrow_swappable_v<PresentationState>);
        for(unsigned n=0;n<6;++n){lods[n].vertices.swap(state.vertices[n]);lods[n].palette.swap(state.palettes[n]);std::swap(lods[n].deferred,state.deferred[n]);}
        active_sections.swap(state.active_sections);views.swap(state.views);
        active_permutations.reset();retained_prt.reset();
        view_selection.swap(state.selections);previous_lod.swap(state.previous_lod);
        for(auto &item:view_selection)item.vertex_revision=0;
    }
    struct Stats {
        unsigned dynamic_materials{},prt_materials{},section_banks{};
        unsigned resident_dynamic_materials{},resident_prt_materials{};
        unsigned union_dynamic_materials{},union_prt_materials{},union_section_banks{};
    };
    SourceObjectGeometry()=default;
    void load(const Cache &,const ScenarioObject &,const SourceInitialModelDefinition &,
              const SourceInitialModelSelection &,std::uint32_t render_model,bool prepare_region_variants=false);
    // Prepare every authored section without choosing a live permutation.
    // Active draws stay empty until regions() receives completed source state.
    void load_union(const Cache &,const ScenarioObject &,const SourceInitialModelDefinition &,
                    std::uint32_t render_model);
    void regions(const SourceInitialModelSelection &);
    ViewDraw active_draw(unsigned lod)const;
    Stats prepare(const Cache &,const ObjectColors &,std::span<const Transform> world_nodes,
                  const SourcePrtLighting &,Mesh &,std::optional<float> camouflage = {},
                  std::optional<Vec3> retained_incident = {});
    // Callback already skins the rooted WORLD bank; do not place it again.
    void pose_world(const std::function<std::vector<Vertex>(const RenderModel &)> &);
    // pose_world with skin_model_world_nodes. The six independent LOD skins
    // deform together and publish in LOD order with identical results.
    void pose_world_nodes(std::span<const Transform> world_nodes);
    // The LOD select() chooses for this owner/view: metric, history and
    // policy alone decide it, posed records take no part.
    unsigned choose_lod(std::size_t source_object,std::uint32_t handle,Vec3 sphere_center,float radius,
                        const SourceObjectViewLod &,const std::array<std::int8_t,4> &owner_previous_lod)const;
    // pose_world for one LOD bank. A pose with gpu set keeps local records
    // and the WORLD palette; select() then records source ordinals and
    // view_skin() publishes the deferred geometry. Other LOD banks keep
    // their earlier records; select() reads only its chosen LOD.
    void pose_world_lod(unsigned lod,const std::function<ModelSkinWorldPose(const RenderModel &)> &);
    // Consume a frame-owned complete pose without allocating a temporary
    // return-vector copy. Geometry retains its own material-remapped bank;
    // no borrowed span survives the callback or enters a checkpoint.
    void pose_world_lod_view(unsigned lod,const std::function<ModelSkinWorldPoseView(const RenderModel &)> &);
    struct CachedWorldPose {
        ModelSkinWorldPoseView pose;
        const void *owner{};
        std::uint64_t publication{};
        // A validated local bank + palette for a CPU consumer. Unlike a
        // renderer-deferred skin, this must become WORLD vertices on read.
        bool cpu_on_demand{};
        SourceSceneSkin source{};
    };
    // The producer still samples WORLD and runs its native FP-effects gate.
    // Only a bank already published from that exact result may skip its copy.
    void pose_world_lod_cached_view(unsigned lod,
        const std::function<CachedWorldPose(const RenderModel &)> &,bool verify=false);
    // The renderer-deformed geometry of a view whose selected LOD bank is
    // deferred; null when that bank holds WORLD records.
    std::shared_ptr<ModelSkinGeometry> view_skin(unsigned view_index,std::uint32_t owner,
                        std::uint32_t definition,std::uint32_t render_model)const;
    // Each call publishes fresh owners. True means the coefficients were reused.
    bool update_banks(const Cache &,std::span<const Transform>,const std::shared_ptr<const SourcePrtLighting> &,Mesh &);
    std::vector<SourcePrtMaterialBank> owner_banks(const Cache &,std::span<const Transform>,
                                                const SourcePrtLighting &,unsigned lod,
                                                std::optional<Vec3> retained_incident = {})const;
    ViewDraw selected_section(unsigned lod,unsigned section,const SourceModelShaderCollector&,
                              const SourceModelShaderView&)const;
    ViewDraw selected_section_world(unsigned lod,unsigned section,const SourceModelShaderCollector&,
                              const SourceModelShaderView&,std::span<const Transform>,
                              ModelWorldPoseCache *view_pose=nullptr)const;
    std::shared_ptr<const ViewDraw> retain_section_world(unsigned lod,unsigned section,
        const SourceModelShaderCollector&,const SourceModelShaderView&,std::span<const Transform>,
        ModelWorldPoseCache&,SelectedObjectSections&,std::uint8_t alpha)const;
    // A frame-owned completed skin can serve several selected sections/views.
    // This retains the ordinary part/shader selector and leaves other LODs idle.
    ViewDraw selected_section_pose(unsigned lod,unsigned section,const SourceModelShaderCollector&,
                              const SourceModelShaderView&,std::span<const Vertex>)const;
    std::vector<SourcePrtMaterialBank> selected_prt_banks(unsigned lod,unsigned section,
                              std::shared_ptr<const VertexProgramBank>)const;
    SourceObjectViewSelection select(std::size_t source_object,std::uint32_t handle,
                                    Vec3 sphere_center,float radius,const SourceObjectViewLod &);
    // Same complete selector with caller-retained full-owner history. The
    // returned view is scratch storage; copy it before selecting another owner.
    SourceObjectViewSelection select(std::size_t source_object,std::uint32_t handle,
                                    Vec3 sphere_center,float radius,const SourceObjectViewLod &,
                                    std::array<std::int8_t,4> &owner_previous_lod,
                                    PreviousCpuDraw *previous=nullptr);
    void reset_history() noexcept;
    const RenderModel &model()const{return lods[5].model;}
    const SourcePrtDefinition* prt_definition()const{return prt?&*prt:nullptr;}
    const Lod &at(unsigned lod)const{const auto &g=lods.at(lod);publish_pending(lod);return g;}
    // The resident model alone; never copies a pending LOD publication.
    const RenderModel &lod_model(unsigned lod)const{return lods.at(lod).model;}
    // Collector admission needs only the authored section table. Accessing
    // the whole posed LOD would skin the fallback bank before selection.
    const std::vector<unsigned> &lod_sections(unsigned lod)const{return lods.at(lod).sections;}
    // Copy every postponed cached publication now (before this geometry is
    // copied into an independent owner, for example).
    void publish_pending_publications()const{publish_pending();}
    // Forget postponed publications whose pose storage may no longer exist
    // (a failed or abandoned producer pass, or released pose caches). Their
    // banks keep the previous copy and lose their publication key, so the
    // next cached pose copies again; views rebuild.
    void discard_pending_publications()noexcept {
        for(unsigned lod=0;lod<6;++lod)if(pending_poses[lod].active){pending_poses[lod]={};pose_publications[lod]={};}
        invalidate_views();
    }
    const ViewDraw &view(unsigned index)const{return views.at(index);}
    std::uint64_t view_vertex_revision(unsigned index);
    // Last reader of a transient view only. The selected buffers leave the
    // geometry together, while every resident pose and other view stays live.
    ViewDraw take_view(unsigned index,CpuDrawReceipt *receipt=nullptr);
    bool ordinary_lighting()const;
    void validate_material_rebase(unsigned before,unsigned after)const;
    void rebase_materials(unsigned before,unsigned after);
    unsigned first_material{},material_count{};
private:
    struct PosePublication {
        const void *owner{};std::uint64_t publication{};
        bool cpu_on_demand{};
        friend bool operator==(const PosePublication &,const PosePublication &)=default;
    };
    std::array<PosePublication,6> pose_publications{};
    // pose_world_lod_cached_view records a new cached WORLD publication here
    // instead of copying it into its LOD bank. The first reader of that bank
    // copies it and applies the material remap (publish_pending), so every
    // reader sees exactly the bytes the eager copy produced. Machines
    // republish all six banks each frame while views read only their
    // selected LOD, so most of those copies are never needed. The pose stays
    // valid until its producer next runs, which republishes every bank first.
    struct PendingPose {ModelSkinWorldPoseView pose;bool active{};SourceSceneSkin source{};};
    mutable std::array<PendingPose,6> pending_poses{};
    void publish_pending(unsigned lod)const;
    void publish_pending()const {for(unsigned lod=0;lod<6;++lod)publish_pending(lod);}
    struct LodChoice {SourceObjectLodInput input;SourceGeometryLodChoice choice;unsigned lod{};};
    LodChoice lod_choice(std::size_t,std::uint32_t,Vec3,float,const SourceObjectViewLod &,
                         const std::array<std::int8_t,4> &)const;
    ViewDraw selected_section_vertices(unsigned,unsigned,const SourceModelShaderCollector&,
                              const SourceModelShaderView&,std::span<const Vertex>)const;
    ObjectSectionPlan section_plan(unsigned,unsigned,const SourceModelShaderCollector&,
                                  const SourceModelShaderView&,std::size_t)const;
    void load_impl(const Cache &,const ScenarioObject &,const SourceInitialModelDefinition &,
        const SourceInitialModelSelection *,std::uint32_t,bool);
    std::array<Lod,6> lods;
    std::optional<SourcePrtDefinition> prt;
    struct PrtPublication;
    std::shared_ptr<const PrtPublication> retained_prt;
    SourceGeometryLodDefinition lod_definition;
    std::vector<Slot> slots;
    struct Part {
        unsigned section{},ordinal{},source_material{};
        float lod_scale{};
        std::vector<unsigned> materials;
        std::vector<bool> ordinary;
    };
    std::array<std::vector<Part>,6> parts;
    std::array<std::vector<unsigned>,6> vertex_parts;
    struct PartRun {std::size_t first{},count{};unsigned part{};};
    std::array<std::vector<PartRun>,6> part_runs;
    std::optional<SourceInitialModelDefinition> region_definition;
    std::optional<std::vector<std::uint8_t>> active_permutations;
    std::array<std::vector<unsigned>,6> active_sections;
    std::vector<PartRun> active_runs(unsigned lod)const;
    std::vector<SourceShaderLodDefinition> shader_definitions;
    std::array<ViewDraw,4> views;
    std::array<ViewSelection,4> view_selection;
    void invalidate_views() noexcept {
        for(auto &selection:view_selection)selection.valid=selection.ordinals_valid=false;
    }
    void invalidate_pose(unsigned lod)noexcept;
    bool union_ordinary_lighting{};
    std::array<std::int8_t,4> previous_lod{-1,-1,-1,-1};
};
}
