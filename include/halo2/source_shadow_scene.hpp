#pragma once
#include "halo2/source_shadow_raw_plan.hpp"
#include "halo2/source_live_shadow_selection_tu15.hpp"
#include "halo2/renderer_targets.hpp"
#include <functional>
#include <memory>

namespace halo2 {
class SourceLiveShadowPhaseInputsTu15;
class SourceLiveShadowPassTu15;
// Completed caller facts, in Generate/Apply order. The source GPU target,
// viewport/AA/clip lifecycle owns these values; neither the Mesh nor the
// Vulkan extent supplies them. constants retains the actual main c0..11.
struct SourceShadowScenePhaseInput {
    MenuWorldSourceConstants constants;
    SourceShadowRawRasterInput controls;
    MenuWorldRasterPacket raster;
    std::array<float,4> clip_range;
    std::array<float,2> fog_parameters;
    std::array<float,2> surface_size;
};
// Owns completed opacity bindings and every current c50 palette until GPU
// recording is finished. Moving the root preserves its material addresses.
class SourceShadowSceneRoot {
public:
    SourceShadowSceneRoot()=default;
    SourceShadowSceneRoot(SourceShadowSceneRoot&&) noexcept=default;
    SourceShadowSceneRoot& operator=(SourceShadowSceneRoot&&) noexcept=default;
    SourceShadowSceneRoot(const SourceShadowSceneRoot&)=delete;
    SourceShadowSceneRoot& operator=(const SourceShadowSceneRoot&)=delete;
    SourceShadowRawPlanRoot view() const;
    std::size_t empty_descriptors() const {return empty_descriptors_;}
private:
    friend class SourceShadowScene;
    std::uint32_t owner_=0xffffffffu;
    SourceShadowUniforms uniforms_;
    std::array<std::uint32_t,2> command_masks_{};
    // Immutable passes can be shared with the scene. Retain them here too,
    // so a completed root keeps its own lifetime and stable draw addresses.
    std::vector<std::shared_ptr<const SourceShadowMaterial>> materials_;
    std::vector<SourceShadowRawDraw> casters_,receivers_;
    std::vector<SourceShadowModelPartCommand> model_commands_;
    std::size_t empty_descriptors_{};
};
// Captured at the native root callback, before the next root can overwrite
// the geometry arena. This packet never borrows the World or a target lease.
// Consume it once on the producing display lane, using the same Scene.
class SourceShadowSealedRoot {
public:
    SourceShadowSealedRoot(SourceShadowSealedRoot&&) noexcept;
    SourceShadowSealedRoot& operator=(SourceShadowSealedRoot&&) noexcept;
    SourceShadowSealedRoot(const SourceShadowSealedRoot&)=delete;
    SourceShadowSealedRoot& operator=(const SourceShadowSealedRoot&)=delete;
    ~SourceShadowSealedRoot();
    bool has_receiver_draws() const;
private:
    friend class SourceShadowScene;
    struct Impl;
    explicit SourceShadowSealedRoot(std::shared_ptr<Impl>);
    void require_producer() const;
    // Only the move-only root can commit. A worker draft pins the exact
    // input it read, even if the display abandons that root.
    std::shared_ptr<Impl> impl_;
};
// Immutable raw resources and fixed Generate0/Apply4 pass residency are loaded
// before Renderer construction. This owner never selects roots, runs source
// GPU calls, activates shadow storage or supplies a successful1CAA0 return.
class SourceShadowScene {
public:
    SourceShadowScene(const Cache&,Mesh&,std::size_t bsp,
        std::span<const std::uint32_t> render_models={});
    ~SourceShadowScene();
    SourceShadowScene(const SourceShadowScene&)=delete;
    SourceShadowScene& operator=(const SourceShadowScene&)=delete;
    std::span<const SourceShadowRawPlanMaterial> resident() const;
    const SourceShadowModelPartBank& model_parts() const;
    // Complete this Scene's immutable selected bitmap bank from the actual
    // salted model owner's native BCB70 function/override/clock context.
    // The completed material must retain its stable address through drawing.
    SourceShadowBitmapFrameOwnerTu15 complete_bitmap_frames(PhysicsLiveWorldTu15&,
        const MenuWorldSourcePass&,const MenuWorldSourceOwner&,SourceShadowMaterial&) const;
    // Consume synchronously while this completed root still owns the live
    // model contexts and geometry arena. Subsequent roots/secondary queries
    // may reuse them. Returned bindings copy the current pose and source bytes.
    // uniforms must use actual BEFORE40E80 feature state, not a post-bank guess.
    SourceShadowSceneRoot draw(PhysicsLiveWorldTu15&,const SourceLiveShadowRootTu15&,
        const SourceShadowUniforms&,
        const std::array<SourceShadowScenePhaseInput,2>&) const;
    // Production phase facts are private to their native memory/lease owner.
    // Every actual selected descriptor's pass/class/completed material must
    // pass that owner before its phase bank can reach raw draw construction.
    SourceShadowSceneRoot draw(PhysicsLiveWorldTu15&,const SourceLiveShadowRootTu15&,
        const SourceShadowUniforms&,const SourceLiveShadowPhaseInputsTu15&,
        const RendererTargets::Use&) const;
    // Complete all live reads and bitmap callbacks synchronously. Only host
    // packet construction and validation may follow gameplay publication.
    [[nodiscard]] SourceShadowSealedRoot seal(PhysicsLiveWorldTu15&,
        const SourceLiveShadowRootTu15&,const SourceShadowUniforms&,
        const SourceLiveShadowPhaseInputsTu15&,const RendererTargets::Use&) const;
    // Issue work on the display lane after gameplay release. A worker can
    // build only the two private raw draw lists. The display still consumes
    // the returned root with finish(), in the original query order.
    class PacketJob {
        friend class SourceShadowScene;
        SourceShadowSealedRoot root_;
        explicit PacketJob(SourceShadowSealedRoot&&);
    public:
        [[nodiscard]] SourceShadowSealedRoot build() &&;
        // Speculative builds leave the source intact for a context retry.
        // Only the issuing display may accept the retained attempt.
        class Draft;
        [[nodiscard]] Draft draft() const &;
        [[nodiscard]] SourceShadowSealedRoot adopt(Draft) &&;
    };
    [[nodiscard]] PacketJob packet_job(SourceShadowSealedRoot) const;
    [[nodiscard]] SourceShadowSceneRoot finish(SourceShadowSealedRoot) const;
private:
    friend struct SourceShadowSealedRoot::Impl;
    using PhaseProvider=std::function<const SourceShadowScenePhaseInput&(
        SourceShadowPhase,const SourceLiveShadowPassTu15&,unsigned,const SourceShadowMaterial&)>;
    using CameraProvider=std::function<std::array<ShaderVector,12>()>;
    SourceShadowSceneRoot draw_live(PhysicsLiveWorldTu15&,const SourceLiveShadowRootTu15&,
        const SourceShadowUniforms&,const SourceLiveShadowPhaseInputsTu15&,
        const RendererTargets::Use&,SourceShadowSealedRoot::Impl*) const;
    SourceShadowSceneRoot draw_with_phase(PhysicsLiveWorldTu15&,const SourceLiveShadowRootTu15&,
        const SourceShadowUniforms&,const PhaseProvider&,const CameraProvider&,
        const std::array<SourceShadowScenePhaseInput,2>* diagnostic_inputs,
        SourceShadowSealedRoot::Impl* pending=nullptr) const;
    void validate_root(const SourceShadowSceneRoot&,const std::array<ShaderVector,12>&,
        bool fresh) const;
    struct Impl;
    std::shared_ptr<Impl> impl_;
};
} // namespace halo2
