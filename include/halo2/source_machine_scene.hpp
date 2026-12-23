#pragma once
#include "halo2/cache.hpp"
#include "halo2/source_object_view.hpp"
#include "halo2/source_portal_mask.hpp"
#include "halo2/source_scene_effect_owner.hpp"
#include "halo2/material_presentation_continuity.hpp"
#include "halo2/transform.hpp"
#include <memory>
#include <vector>

namespace halo2 {
namespace detail { class LocalPresentationAdapters; }
class SourceSceneVertexStream;
class CollisionWorld;
class SceneObjects;
class SourceDeviceWorld;
struct ObjectLightingBinding;
struct ModelObjectDraw;
struct SourceLiveModelBaseDrawTu15;
class PhysicsLiveWorldTu15;
class SourceCampaignMachineViewPacket;
struct SourceCampaignMachineDrawInputs;
struct ReferenceDeviceState;
struct SourceControlMaterialOwner {
    std::uint32_t object{},definition{};
};
// Prepared-resource census; synchronize separately owns live draw admission.
struct SourceMachineSceneStats {
    unsigned placements{},render_models{},position_overlays{};
    unsigned dynamic_materials{},prt_materials{},initial_state_only{};
    unsigned union_dynamic_materials{},union_prt_materials{},union_section_banks{};
    unsigned deferred_resources{}; // Retained failures, rejected on visible draw submission.
};
struct SourceMachineResourceBoundary {
    std::size_t source_object{};
    std::string error;
};
struct SourceMachinePortalState {
    std::size_t source_object{};
    std::uint64_t created_tick{};
    // first/count are the constructor NONE/0. The mask caller preserves
    // assigned ranges across snapshots and calls step(def,owner,door).
    // owner.position_group staysNONE: this typed bridge fabricates no datum.
    SourcePortalOwnerState owner;
    SourcePortalDoorInput door;
    bool initialized_group_state_only{};
};
// Authored type7 machines and type8 controls share the live device pose/PRT
// path. Controls retain their own constructor, placement and lighting type;
// only machines participate in door portals. Campaign resources remain type7.
// The cache and collision service must outlive this scene. Construction
// allocates all material slots before Renderer creates its resident resources.
class SourceMachineScene {
public:
    SourceMachineScene(const Cache &,std::span<const ScenarioObject>,std::size_t bsp,
                       Mesh &,const CollisionWorld &,bool source_resource_defer=false);
    // Renderer-owned definition resources. Native extraction below never
    // borrows collision, steps a device controller or synthesizes a pose.
    static std::unique_ptr<SourceMachineScene> campaign_resources(const Cache &,
        std::span<const ScenarioObject>,std::size_t bsp,Mesh &);
    bool owns_definition(std::uint32_t)const;
    void begin_campaign_frame(std::uint64_t actual_frame);
    // Maps a machine's completed rendered WORLD nodes to the nodes this view
    // presents, called once per machine per collection. The caller owns any
    // render-interpolation history. Without one the completed nodes are drawn.
    using CampaignNodePresenter=std::function<std::vector<Transform>(std::uint32_t object,
        const RenderModel &,std::vector<Transform> completed)>;
    std::shared_ptr<const SourceCampaignMachineViewPacket> collect_campaign_view(
        const SceneObjects &,std::span<const SourceLiveModelBaseDrawTu15>,
        const SourceModelShaderView &,PhysicsLiveWorldTu15 &,
        const std::function<SourceCampaignMachineDrawInputs(const SourceLiveModelBaseDrawTu15&)> &,
        const CampaignNodePresenter &present_nodes={});
    // The caller transfers the same resident common-material block when its
    // BSP geometry prefix changes. No images or coefficient results reload.
    void rebase_campaign_materials(unsigned previous_geometry_count,unsigned next_geometry_count);
    ~SourceMachineScene();
    // Independent effects-only presentation over the exact prepared material IDs.
    // No resource reload, Mesh/pass writes, callback aliases or checkpoint sharing.
    std::unique_ptr<SourceMachineScene> fork()const;
    SourceMachineScene(SourceMachineScene &&) noexcept;
    SourceMachineScene &operator=(SourceMachineScene &&) noexcept;
    SourceMachineScene(const SourceMachineScene &)=delete;
    SourceMachineScene &operator=(const SourceMachineScene &)=delete;
    class Checkpoint {
    public:
        bool valid()const noexcept;
        std::uint64_t tick()const;
    private:
        friend class SourceMachineScene;
        struct Data;std::shared_ptr<const Data> data_;
    };
    // Exact completed local presentation values, including posed geometry,
    // view/LOD and lighting caches and the existing material PRT bank links.
    // No controller runs or lifetime reset/reconstruction occurs. Snapshots
    // stay eligible after later frames on this same resident scene/executor.
    Checkpoint checkpoint()const;
    // Identity ownership survives later frames; external material graph
    // admission is checked separately by prepare_restore/restore_ready.
    bool owns_checkpoint(const Checkpoint &)const noexcept;
    class PreparedRestore {
    public:
        ~PreparedRestore();
        PreparedRestore(PreparedRestore &&)noexcept;
        PreparedRestore &operator=(PreparedRestore &&)noexcept;
    private:
        friend class SourceMachineScene;
        PreparedRestore();struct Data;std::unique_ptr<Data> data_;
    };
    PreparedRestore prepare_restore(const Checkpoint &)const;
    PreparedRestore prepare_restore(const Checkpoint &,const MaterialPresentationContinuity::TargetGraph &)const;
    bool restore_ready(const PreparedRestore &)const noexcept;
    // Keep the scene, resident Cache/CollisionWorld/Mesh and all borrowers
    // quiescent through commit. This subowner does not restore material
    // animation: a detached/replaced captured pass graph rejects preparation.
    // Normal animation copy-on-write remains independent; only checkpoint/
    // prepared tokens pin the captured graph. The token retains containers and
    // coefficient-bank owners for retirement after the enclosing publication.
    bool commit_restore(PreparedRestore &)noexcept;
    // Consume the caller's actual full handles and creation ticks. Placement
    // indices are global LevelContent::objects indices. Destroyed instances
    // stop submitting; a new generation resets private device state/cache.
    // Pass the simulation owner for current groups, transforms and lifetimes.
    // A replicated owner is authoritative even when the client scene's local
    // allocator has different handles. No replica clock runs in this renderer.
    // Prepared resources remain inactive until actual source lifetimes bind.
    void synchronize(const SceneObjects &,const SourceDeviceWorld * = nullptr);
    // At a completed frame, retire presentation lifetimes before binding an
    // imported world. Full salted handles may be unchanged while time rolls
    // back. Resident geometry/material slots and authored definitions remain.
    // synchronize/update_pose must run before drawing the new world.
    void reset_lifetimes() noexcept;
    // Finite diagnostic image inputs only. Bind once before advancing the
    // scene. Full definition/placement/render-model identity must match an
    // admitted source machine; unmatched/duplicate entries are rejected.
    // Only these explicit devices freeze phase/root; normal gameplay keeps
    // the source discrete gear controller when no reference bank is bound.
    void set_reference_devices(std::span<const ReferenceDeviceState>,Mesh &);
    // A bound simulation owner supplies position/power/target/device flags.
    // Unbound diagnostic scenes retain the discrete private gear controller.
    void update(std::uint64_t tick,std::int32_t render_frame,Vec3 first_submitting_eye,
                float source_lighting_distance_scale,Mesh &);
    void update_pose(std::uint64_t tick,std::int32_t render_frame,Mesh &,bool defer_unused_skins=false);
    std::vector<SourceSceneEffectOwner> effect_owners() const;
    // Render-only channels; portal/collision snapshots retain the current state.
    void interpolate(const struct SourceDeviceWorldSnapshot &previous,float fraction);
    // Retained source WORLD endpoints; no second machine controller is run.
    void interpolate(const SceneObjects &,const class SceneInterpolation &,float fraction);
    void append(std::vector<Vertex> &,std::vector<ObjectLightingBinding> &) const;
    void append_view(std::vector<Vertex> &,std::vector<ObjectLightingBinding> &,
                     const SourceObjectViewLod &,std::vector<SourceObjectViewSelection> * = nullptr,
                     SourceSceneVertexStream * = nullptr);
    std::vector<std::uint32_t> source_render_models()const;
    void begin_source_frame();
    bool retain_source_view(unsigned,std::span<const SourceLiveModelBaseDrawTu15>,
        std::span<const Transform>,const SourceModelShaderView&,PhysicsLiveWorldTu15&);
    void append_source_models(std::vector<ModelObjectDraw>&,const SourceObjectViewLod&);
    // Actual synchronized lifetimes, including hidden owners. A bound
    // simulation supplies current group/channel/device state. Unbound finite
    // diagnostics retain explicit initialization/private gear state. This
    // snapshot does not bind/step a mask or run HS scripts.
    std::vector<SourceMachinePortalState> portal_owners() const;
    // Sample the completed device bank before any view interpolation.
    std::vector<SourceMachinePortalState> command_portal_owners(const SourceDeviceWorld&) const;
    const SourceMachineSceneStats &stats() const;
    std::span<const SourceMachineResourceBoundary> deferred_resource_owners() const;
    // Live controls keep independent slots for their native screen functions.
    std::optional<SourceControlMaterialOwner> control_material_owner(unsigned material)const;
private:
    friend class detail::LocalPresentationAdapters;
    void attach_presentation(detail::LocalPresentationAdapters&);
    struct Impl;
    explicit SourceMachineScene(std::unique_ptr<Impl>);
    std::shared_ptr<Impl> impl_;
};
} // namespace halo2
