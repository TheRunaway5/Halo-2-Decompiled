#pragma once

#include "halo2/forge_variant.hpp"
#include "halo2/multiplayer.hpp"
#include "halo2/render_interpolation.hpp"
#include "halo2/simulation.hpp"
#include "halo2/source_portal_mask.hpp"
#include <array>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <vector>

namespace halo2 {
class MultiplayerObjectRuntime;
class LocalPresentationExecutor;
class SourceRuntimeMemory;

// Independent writable storage for native recipient constructors. Files
// must outlive the runtime and any background work released by its teardown.
class LocalRecipientStorage {
public:
    enum class Use {first_person,scene};
    explicit LocalRecipientStorage(Use=Use::first_person);
    ~LocalRecipientStorage();
    LocalRecipientStorage(const LocalRecipientStorage&)=delete;
    LocalRecipientStorage& operator=(const LocalRecipientStorage&)=delete;
    std::filesystem::path path;
};

// One completed command, including same-tick replacements. No gameplay
// callbacks or mutable source memory are borrowed by interpolation. A
// retained WORLD node frame can share the immutable interpolation endpoints.
struct LocalPresentationScene final {
    const std::uint64_t generation,first_person_serial;
    const MultiplayerState previous,current;
    const SourceWorldInterpolation nodes;
    const SceneInterpolation placements;
    const SceneObjects objects;
    const SourceDeviceWorld devices;
    const std::vector<PropRegionSnapshot> props;
    const SourcePortalMaskState portals;
    const std::vector<ForgeObject> forge_moving;
    const std::vector<unsigned> forge_broken;
    const FirstPersonViewBinding& first_person_view(unsigned view) const {return views_.at(view);}
    const FirstPersonViewBinding& first_person_clock_origin(unsigned view) const {return origins_.at(view);}
    const AnimationClip* grenade_clip(std::uint32_t graph,std::uint32_t clip) const;
    const SourceInitialModelSelection* prop_regions(std::uint32_t handle) const;
    LocalPresentationScene(std::uint64_t generation,const MultiplayerState& previous,
        const MultiplayerState& current,const SourceWorldInterpolation&,const SceneInterpolation&,
        const MultiplayerMatch&,const SourcePortalMaskState&,std::uint64_t first_person_serial);
private:
    std::array<FirstPersonViewBinding,4> views_,origins_;
    std::map<std::pair<std::uint32_t,std::uint32_t>,AnimationClip> actions_;
};

// 36B50 belongs to view zero once per display, including repeated samples.
// The first listener uses the input intensity. Every weather view uses the
// completed intensity and the same elapsed time.
struct LocalPresentationWeather {
    const unsigned views;
    SourceWeatherState listener,display;
    SourceWeatherClock clock;
private:
    friend class LocalPresentationWorld;
    LocalPresentationWeather(MultiplayerMatch&,double realtime,unsigned views);
};

// Command owner -> native presentation owner -> completed view feedback.
// Construction, collection and teardown of the private world stay on the
// display executor. Gameplay and receipt admission keep the command executor.
class LocalPresentationWorld final {
public:
    LocalPresentationWorld(MultiplayerMatch&,const Cache&,std::size_t bsp,
        const std::filesystem::path& source_image,bool independent_executor=false);
    ~LocalPresentationWorld();
    LocalPresentationExecutor& executor();
    // One sample owns its scene throughout collection and submission. The
    // following tick can replace the publication while Vulkan is drawing it.
    struct View {
        std::shared_ptr<const LocalPresentationScene> scene;
        LocalPresentationWeather weather;
        MultiplayerObjectRuntime& native;
        std::uint64_t serial;
    };
    // Capture binds the scene to this command owner without exposing a
    // live match to its consumers. It can replace a skipped generation or
    // stage a successor while the last accepted view is on the GPU.
    [[nodiscard]] std::shared_ptr<const LocalPresentationScene> capture(
        std::uint64_t generation,const MultiplayerState& previous,const MultiplayerState& current,
        const SourceWorldInterpolation&,const SceneInterpolation&,const SourcePortalMaskState&,
        std::uint64_t first_person_serial);
    // publish reads command bytes. begin consumes only sealed scene data,
    // completed command events and per-display weather. Repeated samples
    // of one scene advance the display without republishing command fields.
    // The wall clock advances sound classes and drains events even when
    // no game tick is due. A display can still resample this generation.
    void advance_audio(std::vector<SoundEvent>& events,float seconds);
    void particle_commands_completed(const SourceRuntimeMemory&);
    void publish(MultiplayerObjectRuntime&,std::shared_ptr<const LocalPresentationScene>,
        double realtime,unsigned views);
    [[nodiscard]] View begin();
    void observer_published(unsigned view);
    void ambient_completed(const View&,std::uint32_t auxiliary);
    std::uint32_t& weather_random(unsigned view);
    void begin_command_audio(const View&,std::uint32_t& auxiliary);
    void command_audio_completed();
    // Native listeners and display feedback can cross together. Pending
    // audio must complete on the command executor before feedback admission.
    enum class CommandAudio { completed,pending };
    void seal(const View&,CommandAudio=CommandAudio::completed);
    unsigned accept(MultiplayerObjectRuntime&,std::uint64_t generation);
    void finish(MultiplayerObjectRuntime&,const View&,bool lens_submitted);
    struct Stats {
        std::uint64_t commands{},displays{},feedback{},published_bytes{},feedback_bytes{},checks{};
        std::uint64_t finished{},stamps{},observers{},texture_steps{},deferred_nodes{},particle_rows{};
        std::uint64_t geometry_frames{},geometry_predictions{},geometry_requests{};
        std::uint64_t weather_views{},weather_changes{},forge_moving{},forge_broken{};
    };
    const Stats& stats() const;
private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
};

// Bind all scene adapters together. A local view cannot name a live
// Simulation. Network and serial callers supply their existing simulation
// and state as a pair. Setup and command callbacks run with no binding.
class RenderSceneInputs final {
    std::shared_ptr<const LocalPresentationScene> local_;
    const Simulation* simulation_{};
public:
    MultiplayerObjectRuntime* const native;
    const MultiplayerState& state;
    explicit RenderSceneInputs(const LocalPresentationWorld::View& view)
        :local_(view.scene),native(&view.native),state(local_->current) {}
    RenderSceneInputs(const Simulation& source,MultiplayerObjectRuntime* world,const MultiplayerState& snapshot)
        :simulation_(&source),native(world),state(snapshot) {}
    bool isolated() const {return bool(local_);}
    const SceneObjects& objects() const {return local_?local_->objects:simulation_->scene();}
    const SourceDeviceWorld& devices() const {return local_?local_->devices:simulation_->devices();}
    const SourceInitialModelSelection* prop_regions(std::uint32_t handle) const {
        return local_?local_->prop_regions(handle):simulation_->props().region_selection(handle);
    }
};
} // namespace halo2
