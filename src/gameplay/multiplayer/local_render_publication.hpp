#pragma once
#include "frame_object_index.hpp"
#include "halo2/detail/render_visibility_stats.hpp"
#include "halo2/multiplayer.hpp"
#include "halo2/presented_model_node_bank.hpp"
#include "halo2/render_interpolation.hpp"
#include "halo2/source_presented_model_pose_tu15.hpp"
#include "halo2/source_scene_physics.hpp"
#include <array>
#include <bitset>
#include <memory>
#include <optional>
#include <utility>

namespace halo2 {
namespace detail {class RenderVisibilityProof;}
struct LocalPresentationScene;
// The rows belong to a completed simulation publication. Destroy the indices
// before replacing that publication, including same-tick replacements.
struct RenderObjectIndices {
    FrameObjectIndex<SourceWorldPose> bodies;
    FrameObjectIndex<SourceSceneRoot> scenery;
    FrameObjectIndex<SourceDynamicObject> dynamic;
    FrameObjectIndex<WorldWeaponPresentation> weapons;

    explicit RenderObjectIndices(const MultiplayerState& state)
        : bodies(state.source_body_poses),scenery(state.source_scene_roots),
          dynamic(state.source_dynamic_objects),weapons(state.world_weapons,&WorldWeaponPresentation::handle) {}
};

// Only the player fallback lane consumes the collector's copied section
// list. Other WORLD consumers can use the already published poses directly.
// These masks reject work only. A slot collision retains the ordinary lookup
// by full salted handle. They never grant geometry, a pose or a parent.
class LocalModelConsumers {
    static constexpr std::size_t slots=source_presented_model_owner_capacity_tu15;
    std::bitset<slots> sections_,nodes_;
public:
    LocalModelConsumers(const MultiplayerState& current,const MultiplayerState& shown) {
        for(const auto& player:shown.players) {
            if(!player.connected)continue;
            for(const auto owner:{player.dead?player.source_previous_unit:player.source_unit,
                                   player.source_weapon,player.secondary_weapon.datum})
                if(owner!=null_datum)sections_.set(owner%slots);
        }
        nodes_=sections_;
        // An attached, interpolated model also reads its shown parent.
        for(const auto& player:current.players)
            if(player.source_unit!=null_datum)nodes_.set(player.source_unit%slots);
        for(const auto& corpse:current.corpses)nodes_.set(corpse.object%slots);
        for(const auto& weapon:current.world_weapons)nodes_.set(weapon.handle%slots);
    }
    bool sections(std::uint32_t owner) const {return sections_[owner%slots];}
    // A missing presented pose still has an interpolation history to update.
    bool nodes(std::uint32_t owner,bool presented) const {return !presented || nodes_[owner%slots];}
};

// The publisher supplies models only during admission. Once sealed, the
// frame owns its endpoint leases, parent indices and floating-point context.
// Node consumers on separate posing lanes see the same sample exactly once.
class LocalRenderWorldFrame final:public PresentedModelNodeBank {
    friend class LocalRenderPublication;
    struct Layout;
    struct Impl;
    std::unique_ptr<Impl> impl_;
    explicit LocalRenderWorldFrame(std::shared_ptr<Layout>,float fraction);
    static bool supports(const SourceWorldInterpolation&,std::uint64_t tick);
public:
    struct Input {Transform first;unsigned count;};
    // Diagnostic only. The same full datum can be consumed by several
    // independent passes, including on different posing workers.
    enum class Consumer : unsigned {
        other,models,commands,shadows,forced,collector,retained,vehicle,body,weapon,corpse,secondary,count
    };
    static constexpr std::array consumer_names{"other","models","commands","shadows","forced","collector",
        "retained","vehicle","body","weapon","corpse","secondary"};
    static_assert(consumer_names.size()==unsigned(Consumer::count) && consumer_names.size()<=16);
    enum class SpatialGroup : unsigned { admitted,rejected,untested,unknown };
    static constexpr std::array spatial_names{"admitted","rejected","untested","unknown"};
    struct Request {
        static inline thread_local Consumer current=Consumer::other;
        Consumer previous;
        explicit Request(Consumer next) noexcept:previous(std::exchange(current,next)) {}
        Request(const Request&)=delete;
        Request& operator=(const Request&)=delete;
        ~Request(){current=previous;}
    };
    struct Stats {
        unsigned rows{},resolved{},borrowed{},deferred{},interpolated{};
        // A single-node placement is already a complete sample. Distinguish
        // it from a fallback that had to evaluate a whole hierarchy early.
        unsigned placements{},eager_singles{},eager_hierarchies{};
        // A higher attachment node can need a deferred hierarchy before
        // any consumer requests it, even for a parent outside the draw.
        unsigned anchor_materializations{};
        // Non-root bones sampled specifically for attachment placement.
        unsigned anchor_nodes{};
        unsigned deferred_attachments{},borrowed_attachments{};
        unsigned tested{},rejected_only{},rejected_requested{},rejected_prior{},rejected_interpolated{};
        unsigned fallback_draws{},fallback_interpolated{};
        unsigned prior{},untested_requests{},rejected_eager{},rejected_anchored{};
        std::array<unsigned,consumer_names.size()> rejected_by{},built_by{};
        unsigned untested_builds{},untested_attachments{},untested_parent_visible{},untested_submitted{};
        std::array<unsigned,consumer_names.size()> prior_by{},untested_by{},untested_built_by{};
        std::array<detail::RenderVisibilityStats::Spatial,spatial_names.size()> spatial{};
    };
    ~LocalRenderWorldFrame() override;
    // A child can prepare its parent first. Only explicit admissions
    // publish a row to the sealed draw, independently of traversal order.
    Input admit(std::uint32_t owner,const SourceWorldInterpolation::ModelProvider&);
    void seal();
    std::span<const Transform> nodes(std::uint32_t owner) const override;
    const Transform& first(std::uint32_t owner) const override;
    unsigned count(std::uint32_t owner) const override;
    // Chassis and mounted weapons can both extend past their tag spheres.
    // A failed proof leaves the original fallback draw in place.
    struct VehicleBound {float radius;bool moving;};
    std::optional<VehicleBound> vehicle_bound(std::uint32_t owner,Vec3 center,
        std::span<const double> bone_radii) const;
    Stats stats() const;
    void trace_visibility(std::shared_ptr<detail::RenderVisibilityProof>,std::uint64_t display);
    void visibility(std::uint32_t owner,unsigned decision) const noexcept;
    void vehicle_draw(std::uint32_t owner) const noexcept;
    void placement(std::uint32_t owner,detail::RenderVisibilityStats::Spatial) const noexcept;
};

// The isolated path retains the two endpoints with their scene. The serial
// path borrows them until the next publication. Only present() touches the
// displayed state while interpolation writes to private staging.
class LocalRenderPublication {
public:
    struct Placement {
        Transform root;
        ShadowCasterSphere sphere;
        static Placement build(const SourceWorldPose&,const Transform& sample,const Transform& placement);
    };
private:
    struct Root {
        std::size_t row;
        Transform previous,current,sampled;
    };
    struct Grenade {
        std::size_t row;
        Vec3 previous,current,sampled;
    };
    // Keep the owner alive until every index and interpolation reference
    // has retired, even when a command replaces a scene at the same tick.
    std::shared_ptr<const LocalPresentationScene> scene_;
    const MultiplayerState& previous_;
    const MultiplayerState& current_;
    std::vector<Root> weapons_,projectiles_;
    std::vector<Grenade> grenades_;
    struct WorldRow {
        // Hierarchies are immutable, stable nodes of the match's model map.
        const RenderModel* model{};
        std::optional<std::size_t> parent;
        std::size_t current_index{},previous_index{};
        std::vector<Transform> nodes;
        std::uint32_t definition=null_datum,render_model=null_datum;
        struct Sample {
            Transform node,live;
            Placement result;
        };
        std::optional<Sample> placement;
        SourceScenePhysicsView::RootCache root;
    };
    std::vector<WorldRow> world_;
    std::vector<std::size_t> sample_order_;
    MultiplayerState* displayed_{};
    std::optional<float> fraction_;
    const SourceWorldInterpolation* staged_history_{};
    std::shared_ptr<LocalRenderWorldFrame::Layout> world_layout_;
    const SceneObjects* bound_scene_{};
    // Each HUD owns distinct material slots per local screen. Only their
    // tick-sampled constants survive here. Geometry and prompts remain live.
    struct HudSample {const void* owner;unsigned player,screen;};
    std::vector<HudSample> hud_samples_;
    void pair_endpoints();
public:
    const RenderObjectIndices indices;
    LocalRenderPublication(const MultiplayerState& previous,const MultiplayerState& current);
    explicit LocalRenderPublication(std::shared_ptr<const LocalPresentationScene>);
    const auto& scene() const {return scene_;}
    // A command camera and its attached effects use the same sampled eye,
    // position and cuts as a display, without copying the world state.
    static MultiplayerState::Player command_player(const MultiplayerState& previous,
        const MultiplayerState& current,unsigned index,float fraction);
    void prepare(float fraction);
    void present(MultiplayerState& displayed);
    // Replaced along with the publication, including a same-tick correction.
    // Keep no handles into the mutable model or geometry banks.
    bool bound(const SceneObjects& scene) const {return bound_scene_==&scene;}
    void bind_scene(const SceneObjects& scene) {bound_scene_=&scene;}
    void invalidate_scene() {bound_scene_=nullptr;hud_samples_.clear();}
    template<class Hud>
    bool animate_hud(Hud& hud,unsigned player,unsigned screen) {
        const auto sample=[&] {
            hud.animate(current_,player,screen,current_.score_limit,current_.time_ticks,
                float(current_.tick)*tick_seconds);
        };
        for(auto& prior:hud_samples_)if(prior.owner==&hud && prior.screen==screen) {
            if(prior.player==player)return false;
            sample();
            prior.player=player;
            return true;
        }
        sample();
        hud_samples_.push_back({&hud,player,screen});
        return true;
    }
    struct WorldReuse {std::size_t completed{},recycled{};};
    std::shared_ptr<LocalRenderWorldFrame> begin_world_frame(
        const SourceWorldInterpolation& history,float fraction);
    // A fixed-phase command can precede publication. It owns an independent
    // lease and never observes subsequent display prediction or sampling.
    static std::shared_ptr<LocalRenderWorldFrame> begin_command_frame(
        const SourceWorldInterpolation& history,std::uint64_t tick,float fraction);
    std::size_t prepare_world(const SourceWorldInterpolation& history,
        std::shared_ptr<SourcePresentedModelFrameTu15> retired={},WorldReuse* reuse=nullptr);
    // The authored sphere and reference node belong to this immutable
    // publication. The sampled first node and live placement may change
    // independently, even on another view of the same simulation tick.
    Placement place(std::size_t index,const Transform& sample,const Transform& live);
    std::size_t placement_hits() const {return placement_hits_;}
    Transform placement_transform(std::size_t index,const SourceScenePhysicsView& live) {
        auto& cache=world_.at(index).root;
        const auto before=cache.hits();
        const auto result=live.transform(cache);
        transform_hits_+=cache.hits()-before;
        return result;
    }
    std::size_t transform_hits() const {return transform_hits_;}
    // Keep immutable map lookups for this publication only. The caller
    // resolves the actual live full-salt object on every visit, including
    // rows that have no render model.
    template<class Resolve>
    std::uint32_t render_model(std::size_t index,std::uint32_t definition,Resolve&& resolve) {
        if(world_.empty())world_.resize(current_.source_body_poses.size());
        auto& row=world_.at(index);
        if(row.definition!=definition || definition==null_datum) {
            const auto model=resolve(definition);
            row.placement.reset();
            row.root={};
            row.definition=definition;row.render_model=model;
        }
        return row.render_model;
    }
    std::vector<Transform> world_sample(const SourceWorldInterpolation& history,std::size_t index,
        float fraction,const SourceWorldInterpolation::ModelProvider& models);
private:
    std::size_t placement_hits_{},transform_hits_{};
};
}
