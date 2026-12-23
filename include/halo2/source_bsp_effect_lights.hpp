#pragma once
#include "halo2/effect_light_draw.hpp"
#include "halo2/world_effects.hpp"
#include "halo2/source_view_projection.hpp"
#include "halo2/bsp_atmosphere.hpp"
#include "halo2/source_live_model_draws_tu15.hpp"
#include "halo2/physics_world_runtime.hpp"
#include "halo2/pstencil/point_caster.hpp"
#include <cstddef>

namespace halo2 {
namespace pstencil {class SharedLightMaterials;}
struct SourcePortalVisibilitySet;
struct SourceEffectLightGeometryFrameContext;
struct SourceCampaignViewFrameTu15;
class SourceModelLightBatch;
enum class SourceEffectLightCommandPhaseTu15 {before_seed,before_collection,collected,culled};
struct SourceEffectLightCommandObservationTu15 {
    SourceEffectLightCommandPhaseTu15 phase;
    PhysicsLiveWorldTu15& world;
    std::uint32_t light;
    const SourceDrawUnitState& state;
    const SourceBspAdmission& bsp;
    const SourceObjectAdmission& objects;
    const SourceEffectLightGeometryFrameContext& context;
    std::uint32_t main_arena_token,light_arena_token,instance_token;
    std::span<const Transform> instance_transforms;
    bool diagnostic_native_seed;
    bool native_command_join_enabled;
};
struct SourceEffectLightModelViewTu15 {
    PhysicsLiveWorldTu15& world;
    SourceObjectAdmission main;
    SourceLiveModelDrawContextTu15 context;
    std::span<const std::uint8_t> containing_fog;
    // Consume the completed main prefix before a light query can mutate its
    // shared contexts/arena. The caller copies all retained draw inputs here.
    std::function<void(const SourceDrawUnitState&)> main_draws;
    // Native renderer availability, after genuine source collection. Rejected
    // model units keep their original ordinals but submit no light pass.
    std::function<bool(const SourceCullDrawUnit&)> model_available;
    // Actual completed BSP/object queues after ordinary draw preparation,
    // PRT ordering/fade flags, with the exact main context before light queries.
    std::function<void(const SourceBspAdmission&,const SourceObjectAdmission&,const SourceLiveModelDrawContextTu15&)> main_collected;
    // The view's actual portal visibility, borrowed for this draw.
    const SourcePortalVisibilitySet* visibility=nullptr;
    // Set by draw only while main_collected runs. Performs the main44710 cull
    // in original unit/association order: each accelerated BSP entry publishes
    // its native44E80 result before genuine model/unavailable44E80 services.
    // HALO2_REFERENCE_MAIN_CULL keeps the complete translated parent alone.
    std::function<void(const std::function<void()>&)> main_cull;
    // Ordered native40E80/44AB0/460C0 around genuine retained services.
    // The caller ABI receives final FP state; its GP fields remain diagnostic
    // input to the typed call. Census/containment select the literal parent.
    std::function<void(SourcePhysicsWorldRuntimeAbi&,const std::function<void()>&)> main_commands;
    // Same typed parent for opted-in secondary shadow-root calls.
    std::function<void(SourcePhysicsWorldRuntimeAbi&,const std::function<void()>&)> secondary_commands;
    // The actual main view/C35D0 must finish before sampling native attached
    // light fades and selecting the shared light budget. The view owner keeps
    // these banks alive through draw, including all secondary queries.
    struct CurrentLights {
        const SourceEffectLightView& lights;
        std::span<const WorldEffectLightReceiver> receivers;
    };
    std::function<CurrentLights()> current_lights;
    // Diagnostic label only. Live model views always seed the actual retained
    // native state before their genuine query reset and run complete40E80.
    bool diagnostic_native_light_seed=false;
    // Actual per-light40E80 before/after ABI, with owner=the full light datum.
    std::function<void(bool,std::uint32_t,const SourcePhysicsWorldRuntimeAbi&,
        const SourceRuntimeMemory&)> light_commands;
    // Actual ordinary view calls, retaining their genuine entry and ABI.
    std::function<void(bool,std::uint32_t,const SourcePhysicsWorldRuntimeAbi&,
        const SourceRuntimeMemory&)> view_calls;
    // Synchronous borrowed inputs, before attachment/command-bank writes.
    // Copy retained state during the call; do not retain these references.
    std::function<void(const SourceEffectLightCommandObservationTu15&)> light_command_observer;
    // Borrowed for this draw only. A completed campaign frame already owns
    // main collection, environment, queues, cull and command completion.
    const SourceCampaignViewFrameTu15* completed_campaign_main=nullptr;
    // Actual native render request's optional object override. Ordinary
    // native views configure NONE;3D2B0 retains its director/unit decisions.
    std::uint32_t first_person_object_override=0xffffffffu;
    pstencil::PresentedModelPalette presented_palette;
    SourceModelLightBatch* deferred_lights{};
};
// Shared BSP/model part of31C80. Immutable cache resources are loaded before
// renderer creation; tick state, selection and receiver queries come from the
// live NativeWorldEffects owner. Optional model views supply the actual live
// object world and main-view queue; both families use one command/range sort.
class SourceBspEffectLights {
public:
    SourceBspEffectLights(const Cache&,Mesh&,std::size_t bsp,
        std::span<const std::uint32_t> light_definitions,
        std::span<const std::uint32_t> render_models={});
    SourceBspEffectLights(const Cache&,Mesh&,std::size_t bsp,
        std::span<const std::uint32_t> light_definitions,
        std::span<const std::uint32_t> render_models,std::shared_ptr<pstencil::SharedLightMaterials>,
        bool preload_raster_materials=true);
    ~SourceBspEffectLights();
    void switch_bsp(Mesh&,std::size_t bsp,std::span<const std::uint32_t> light_definitions,
        bool preload_raster_materials=true);
    void ensure_raster_materials(Mesh&);
    bool raster_materials_preloaded()const noexcept;
    SourceBspEffectLights(const SourceBspEffectLights&)=delete;
    SourceBspEffectLights& operator=(const SourceBspEffectLights&)=delete;
    std::vector<EffectLightRawDraw> draw(const SourceEffectLightView&,
        std::span<const WorldEffectLightReceiver>,const SourceBspAdmission& main,
        const SourceViewProjectionBank&,const BspFogSample&,
        Vec3 eye,std::array<std::int16_t,4> viewport,
        std::array<std::uint32_t,2> surface,unsigned local_players,
        SourceEffectLightModelViewTu15* models=nullptr,
        std::vector<pstencil::PointCaster>* point_casters=nullptr,std::uint32_t light_domain=0,
        const std::array<ShaderVector,12>* submitting_constants=nullptr,
        // Native secondary queries retain model LOD/cache history even when
        // another lighting backend does not consume their raster packets.
        bool materialize_draws=true);
    const std::vector<std::string>& unavailable() const;
    // Actual immutable model sections admitted before renderer construction.
    std::size_t resident_model_sections()const noexcept;
    bool resident_model_section(std::uint32_t render_model,unsigned section)const noexcept;
    const Cache &resident_cache()const noexcept;
    const Mesh &resident_mesh()const noexcept;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};
}
