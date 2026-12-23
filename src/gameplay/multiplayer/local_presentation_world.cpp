#include "local_presentation_world.hpp"
#include "local_presentation_executor.hpp"
#include "local_display_feedback.hpp"
#include "local_particle_visibility.hpp"
#include "halo2/source_geometry_schedule_tu15.hpp"
#include "halo2/source_lens_retirement_tu15.hpp"
#include "halo2/source_texture_schedule_tu15.hpp"
#include "local_scene_projection.hpp"
#include "rendering/renderer/source_transparent_storage_tu15.hpp"
#include "halo2/multiplayer_object_runtime.hpp"
#include "halo2/source_execution_inputs.hpp"
#include "halo2/source_match_authority.hpp"
#include "halo2/source_multiplayer_render_history_tu15.hpp"
#include <algorithm>
#include <atomic>
#include <bit>
#include <chrono>
#include <cstdlib>
#include <cstring>
#include <iterator>
#include <utility>

namespace halo2 {
LocalRecipientStorage::LocalRecipientStorage(Use use) {
    static std::atomic<std::uint64_t> serial{};
    const auto base=std::filesystem::temp_directory_path();
    const auto prefix=use==Use::first_person?"halo2-fp-assets-":"halo2-display-";
    for(unsigned attempt=0;attempt<32;++attempt) {
        const auto now=std::chrono::steady_clock::now().time_since_epoch().count();
        auto candidate=base/(prefix+std::to_string(now)+"-"+std::to_string(serial.fetch_add(1)));
        if(std::filesystem::create_directory(candidate)){path=std::move(candidate);return;}
    }
    throw FormatError("Native recipient could not allocate private storage");
}
LocalRecipientStorage::~LocalRecipientStorage() {
    std::error_code error;
    if(!path.empty())std::filesystem::remove_all(path,error);
}

namespace {
template<class T> std::vector<T> published_rows(std::span<const T> rows) {
    return {rows.begin(),rows.end()};
}
}

LocalPresentationScene::LocalPresentationScene(std::uint64_t serial,const MultiplayerState& before,
        const MultiplayerState& after,const SourceWorldInterpolation& history,
        const SceneInterpolation& scene,const MultiplayerMatch& match,
        const SourcePortalMaskState& doors,std::uint64_t first_person)
    :generation(serial),first_person_serial(first_person),previous(before),current(after),
     nodes(history),placements(scene),
     objects(match.simulation().scene().presentation_copy()),
     devices(match.simulation().devices().presentation_copy()),
     props(match.simulation().props().region_snapshot()),portals(doors),
     forge_moving(published_rows(match.forge_moving())),forge_broken(published_rows(match.forge_broken())) {
    for(unsigned view=0;view<views_.size();++view) {
        views_[view]=match.first_person_view(view);
        origins_[view]=match.first_person_clock_origin(view);
    }
    // Both the serial and the worker posing lane must see the same authored
    // clip, even if the next command releases the action or replaces the unit.
    for(const auto* endpoint:{&previous,&current})for(const auto& player:endpoint->players) {
        const auto& action=player.grenade_action;
        if(!(player.source_action_word&(1u<<22)) || !action.animation_active)continue;
        const auto key=std::pair{action.graph,action.clip};
        if(!actions_.contains(key))
            if(const auto* clip=match.grenade_clip(action.graph,action.clip))actions_.emplace(key,*clip);
    }
}
const AnimationClip* LocalPresentationScene::grenade_clip(std::uint32_t graph,std::uint32_t clip) const {
    const auto found=actions_.find({graph,clip});
    return found==actions_.end()?nullptr:&found->second;
}
const SourceInitialModelSelection* LocalPresentationScene::prop_regions(std::uint32_t handle) const {
    const auto found=std::ranges::find(props,handle,&PropRegionSnapshot::handle);
    return found==props.end()?nullptr:&found->regions.selection;
}

LocalPresentationWeather::LocalPresentationWeather(MultiplayerMatch& match,double realtime,unsigned views)
    :views(views),listener(match.simulation().weather()) {
    if(!views || views>4)throw FormatError("Local weather lost its submitted views");
    for(unsigned view=0;view<views;++view)match.advance_weather_view(realtime,std::int16_t(view));
    display=match.simulation().weather();
    clock=match.simulation().weather_clock();
}

struct LocalPresentationWorld::Impl {
    using Runtime=MultiplayerObjectRuntime;
    enum class Phase {ready,published,collecting,awaiting_audio,command_audio,retiring,completed};
    // The receipt can be formed without access to the command bank. Native
    // views may release all of their temporary poses before the command
    // owner validates this generation and the actual destination identities.
    struct Feedback {
        SourceLocalDeferredNodesTu15 nodes;
        SourceLocalRenderCacheTu15 render;
        LocalParticleVisibility::CompletedView particles;
        LocalClusterVisits clusters;
        LocalDisplayObservers::Completed observers;
        Feedback(const SourceRuntimeMemory& view,const LocalDisplayObservers& published,
                SourceLocalDeferredNodesTu15 pending)
            :nodes(std::move(pending)),render(view),particles(view),clusters(view),observers(published.seal(view)) {
            nodes.seal(view);
        }
        LocalSceneFields stage(const SourceRuntimeMemory& game) const {
            LocalSceneFields packet;
            const auto changed=[&](std::uint32_t at,std::span<const std::byte> value) {
                if(std::memcmp(game.view(at,value.size()).data(),value.data(),value.size()))
                    packet.add(at,value);
            };
            nodes.collect(game,changed);
            render.collect(game,changed);
            particles.collect(game,changed);
            clusters.collect(game,changed);
            observers.collect(game,changed);
            return packet;
        }
    };
    struct Changes {
        LocalSceneFields fields;
        SourceTextureScheduleTu15::Packet textures;
        SourceLensRetirementTu15::Packet retirements;
    };
    struct Publication {
        std::shared_ptr<const LocalPresentationScene> scene;
        LocalPresentationWeather weather;
        std::optional<Changes> update;
        SourceGeometryScheduleTu15::Packet geometry;
    };
    // Only command-side operations hold this reference. Neither the
    // published packet nor the display's View borrows the match.
    MultiplayerMatch& match;
    Runtime& command;
    SourceMatchAuthority authority;
    LocalRecipientStorage storage{LocalRecipientStorage::Use::scene};
    // Construct even the runtime's continuation, TLS registrations and
    // callback tables on its permanent executor. On failed bootstrap unwind
    // the native owner there after the projection and observers retire.
    struct Recipient {
        LocalPresentationExecutor executor;
        std::unique_ptr<Runtime> runtime;
        Recipient(bool independent,const std::filesystem::path& image,const Cache& cache,
                  std::size_t bsp,const std::filesystem::path& folder):executor(independent) {
            executor.invoke([&]{runtime=std::make_unique<Runtime>(image,cache,bsp,folder);});
        }
        ~Recipient(){executor.invoke([&]{runtime.reset();});}
    } recipient;
    Runtime& display;
    std::optional<SourceLensRetirementTu15> retirements;
    std::shared_ptr<SourceTextureScheduleTu15> textures;
    std::optional<SourceGeometryScheduleTu15> geometry;
    LocalParticleCommands particle_commands;
    LocalDisplayObservers observers;
    std::optional<LocalWeatherRandom> weather_random;
    std::optional<LocalDisplayStamp> stamp;
    std::optional<Publication> publication;
    std::weak_ptr<const LocalPresentationScene> current,staged;
    std::unique_ptr<LocalSceneProjection> projection;
    std::uint64_t command_revision{},display_revision{},generation{},issued{};
    unsigned views{};
    SourceMatchAuthority::ExecutionBoundary boundary{},staged_revision{};
    std::optional<SourceLocalDeferredNodesTu15> deferred_nodes;
    std::optional<Feedback> feedback;
    Phase phase=Phase::ready;
    Stats stats;
    const bool verify=std::getenv("HALO2_VERIFY_LOCAL_PRESENTATION_WORLD")!=nullptr;

    static Runtime& owner(MultiplayerMatch& match) {
        auto* source=match.source_object_runtime();
        if(!source || !source->owns_physics())
            throw FormatError("Local presentation requires a native match owner");
        return *source;
    }
    Impl(MultiplayerMatch& live,const Cache& cache,std::size_t bsp,const std::filesystem::path& image,bool independent)
        :match(live),command(owner(live)),authority(match,command),
         recipient(independent,image,cache,bsp,storage.path),display(*recipient.runtime) {
        if(source_execution_inputs(command.memory()))
            throw FormatError("Local display cannot adopt a recorded command executor");
        // Bootstrap once from native constructors and a completed multiplayer
        // checkpoint. Never reimport physics, callbacks, file handles or the
        // renderer into the simulation as a consequence of drawing a view.
        // The first command can reserve a transparent record before a single
        // particle has been drawn. Both owners need all three buffers in the
        // activation checkpoint, irrespective of the graphics census.
        // Use the executor directly. Opening a model view here would also
        // run 22830 and reset model and lighting state before the first view.
        auto& world=command.tu15_world();
        const auto& memory=world.memory();
        transparent_storage_tu15::prepare_for_publication(memory,
            [&](auto at){return Bytes(memory.view(at,4)).u32(0);},
            [&](auto site){return world.call_actual(site);});
        const auto checkpoint=command.authority_checkpoint();
        recipient.executor.invoke([&] {
            auto prepared=display.prepare_authority(checkpoint);
            if(!display.commit_authority(std::move(prepared)))
                throw FormatError("Local presentation failed to activate its native recipient");
            display_revision=display.tu15_world().authority_backing_revision();
        });
        retirements.emplace(command.memory(),display.memory(),recipient.executor.display());
        textures=command.tu15_world().open_display_texture_schedule();
        command_revision=command.tu15_world().authority_backing_revision();
        projection=LocalSceneProjection::activate(cache,command.memory(),display.memory(),checkpoint.world.bank);
        geometry.emplace(command.memory());
    }
    bool staged_current() const {
        return !staged.expired() && staged_revision==authority.execution_boundary();
    }
    bool owns(const View& sample) const {
        return sample.serial==stats.displays && &sample.native==&display &&
            sample.scene && sample.scene==current.lock() && sample.weather.views==views;
    }
    void check(Runtime& live) {
        recipient.executor.require_command();
        // Only the recipient may read its executor revision. It validates
        // that revision at both ends of every collection. The projection's
        // topology observer independently rejects either bank being replaced
        // between those checks, even with identical bytes and addresses.
        if(&live!=&command || match.source_object_runtime()!=&command ||
           command.tu15_world().authority_backing_revision()!=command_revision ||
           (!recipient.executor.parallel() && display.tu15_world().authority_backing_revision()!=display_revision) ||
           source_execution_inputs(command.memory()))
            throw FormatError("Local presentation outlived its native activation");
        // A completed independent view already audited its own bank.
        // The renderer may be reading or writing it again on the other
        // executor. Do not inspect that bank or drain its dirty pages here.
        if(phase==Phase::completed && recipient.executor.parallel())
            projection->require_bank(command.memory(),verify);
        else projection->require_bindings(verify && phase==Phase::completed);
    }
};
LocalPresentationWorld::LocalPresentationWorld(MultiplayerMatch& match,const Cache& cache,
        std::size_t bsp,const std::filesystem::path& source_image,bool independent)
    :impl_(std::make_unique<Impl>(match,cache,bsp,source_image,independent)) {}
LocalPresentationWorld::~LocalPresentationWorld()=default;
LocalPresentationExecutor& LocalPresentationWorld::executor(){return impl_->recipient.executor;}

void LocalPresentationWorld::advance_audio(std::vector<SoundEvent>& events,float seconds) {
    executor().require_command();
    auto& i=*impl_;
    if(i.phase!=Impl::Phase::ready)
        throw FormatError("Local audio clock crossed an unfinished display");
    // TakeSounds and AdvanceAudio are the two match calls made even without
    // a step. Only acknowledge these calls if the staged scene was current
    // beforehand. They cannot bless an intervening tick or other mutation.
    const bool current=i.staged_current();
    auto emitted=i.match.take_sounds();
    events.insert(events.end(),std::make_move_iterator(emitted.begin()),std::make_move_iterator(emitted.end()));
    i.match.advance_audio(seconds);
    if(current)i.staged_revision=i.authority.execution_boundary();
}

void LocalPresentationWorld::particle_commands_completed(const SourceRuntimeMemory& memory) {
    executor().require_command();
    auto& i=*impl_;
    if(i.phase!=Impl::Phase::ready || &memory!=&i.command.memory())
        throw FormatError("Local particle commands escaped the simulation owner");
    i.particle_commands.completed(memory);
}

std::shared_ptr<const LocalPresentationScene> LocalPresentationWorld::capture(
        std::uint64_t generation,const MultiplayerState& previous,const MultiplayerState& current,
        const SourceWorldInterpolation& nodes,const SceneInterpolation& placements,
        const SourcePortalMaskState& portals,std::uint64_t first_person) {
    executor().require_command();
    auto& i=*impl_;
    if(i.phase!=Impl::Phase::ready || generation<=i.issued)
        throw FormatError("Local scene replaced command history before its publication");
    if(i.match.source_object_runtime()!=&i.command || current.tick!=std::uint32_t(i.match.simulation().ticks()))
        throw FormatError("Local scene captured a superseded command");
    auto scene=std::make_shared<const LocalPresentationScene>(generation,previous,current,nodes,
        placements,i.match,portals,first_person);
    i.staged_revision=i.authority.execution_boundary();
    i.issued=generation;
    i.staged=scene;
    return scene;
}

void LocalPresentationWorld::publish(MultiplayerObjectRuntime& command,
        std::shared_ptr<const LocalPresentationScene> scene,double realtime,unsigned views) {
    executor().require_joined();
    auto& i=*impl_;
    i.check(command);
    if(i.phase!=Impl::Phase::ready || i.stamp || i.publication || !scene ||
       !scene->generation || scene->generation<i.generation ||
       (scene->generation==i.generation && i.current.lock()!=scene))
        throw FormatError("Local presentation received an out-of-order or replaced command");
    if(i.staged.lock()!=scene || !i.staged_current())
        throw FormatError("Local presentation received a superseded command");
    // A stale or foreign sample cannot advance the weather clock.
    auto requests=i.geometry->publish([&](auto header){return i.projection->admits_geometry(header);});
    auto& packet=i.publication.emplace(Impl::Publication{
        scene,LocalPresentationWeather(i.match,realtime,views),{},std::move(requests)});
    if(scene->generation!=i.generation) {
        // A display can skip commands. Drain the complete union since the
        // last promotion and close each event queue at this same boundary.
        auto fields=i.projection->publish(i.verify);
        i.stats.particle_rows+=i.particle_commands.publish(command.memory(),
            [&](auto at,auto bytes){fields.add(at,bytes);});
        i.stats.published_bytes+=fields.size();
        packet.update.emplace(Impl::Changes{std::move(fields),i.textures->publish(),
            i.retirements->publish(scene->generation)});
        ++i.stats.commands;
        i.stats.forge_moving+=scene->forge_moving.size();
        i.stats.forge_broken+=scene->forge_broken.size();
        i.generation=scene->generation;
        i.current=scene;
    }
    i.stamp.emplace(command.memory());
    i.boundary=i.authority.execution_boundary();
    i.phase=Impl::Phase::published;
}
LocalPresentationWorld::View LocalPresentationWorld::begin() {
    executor().require_display();
    auto& i=*impl_;
    if(i.phase!=Impl::Phase::published || !i.publication ||
       i.display.tu15_world().authority_backing_revision()!=i.display_revision)
        throw FormatError("Local display did not receive its published command");
    auto packet=std::move(*i.publication);
    i.publication.reset();
    if(auto& update=packet.update) {
        i.stats.texture_steps+=update->textures.size();
        update->textures.consume(i.display.memory(),[&]{i.display.tu15_world().call_actual(0x12f110u);});
        update->fields.apply(i.display.memory());
        i.retirements->replay(std::move(update->retirements));
    }
    // 130720 drains at most five queued loads at the start of a model
    // frame. Replay the caller sequence before that drain, including
    // repeated predictions and touches that never occupied a queue row.
    auto& world=i.display.tu15_world();
    for(const auto& action:packet.geometry) {
        if(action.request_flags) {
            (void)world.request_render_geometry(*action.request_flags,action.header);
            ++i.stats.geometry_requests;
        } else {
            auto abi=world.prepare_source_call();
            abi.gp[6]=action.header;
            world.run_actual(0x1307c0u,abi);
            ++i.stats.geometry_predictions;
        }
    }
    i.deferred_nodes.emplace(i.display.memory());
    i.observers={};
    i.views=packet.weather.views;
    ++i.stats.displays;
    i.phase=Impl::Phase::collecting;
    return {std::move(packet.scene),std::move(packet.weather),i.display,i.stats.displays};
}
void LocalPresentationWorld::observer_published(unsigned view) {
    executor().require_display();
    auto& i=*impl_;
    if(i.phase!=Impl::Phase::collecting || view>=i.views)
        throw FormatError("Local observer outside the published viewport set");
    i.observers.published(view);
}
void LocalPresentationWorld::ambient_completed(const View& sample,std::uint32_t auxiliary) {
    executor().require_display();
    auto& i=*impl_;
    if(i.phase!=Impl::Phase::collecting || !i.owns(sample) || i.weather_random)
        throw FormatError("Local ambience escaped the first listener");
    i.weather_random.emplace(i.views,auxiliary);
}
std::uint32_t& LocalPresentationWorld::weather_random(unsigned view) {
    executor().require_display();
    auto& i=*impl_;
    if(i.phase!=Impl::Phase::collecting || !i.weather_random)
        throw FormatError("Local weather visit before ambience");
    return i.weather_random->visit(view);
}
void LocalPresentationWorld::begin_command_audio(const View& sample,std::uint32_t& auxiliary) {
    executor().require_command();
    auto& i=*impl_;
    if((i.phase!=Impl::Phase::collecting && i.phase!=Impl::Phase::awaiting_audio) ||
       !i.owns(sample) || i.authority.execution_boundary()!=i.boundary)
        throw FormatError("Local view collection lost its command boundary");
    if(i.observers.mask()!=((1u<<i.views)-1u) || !i.weather_random)
        throw FormatError("Local presentation did not collect every published viewport");
    i.stats.weather_changes+=i.weather_random->accept(auxiliary);
    i.stats.weather_views+=i.views;
    i.weather_random.reset();
    ++i.stats.checks;
    i.phase=Impl::Phase::command_audio;
}
void LocalPresentationWorld::command_audio_completed() {
    executor().require_command();
    auto& i=*impl_;
    if(i.phase!=Impl::Phase::command_audio || i.stats.checks!=i.stats.displays)
        throw FormatError("Local command audio outside its collection boundary");
    i.boundary=i.authority.execution_boundary();
    i.phase=i.feedback?Impl::Phase::completed:Impl::Phase::retiring;
}
void LocalPresentationWorld::seal(const View& sample,CommandAudio audio) {
    executor().require_display();
    auto& i=*impl_;
    const bool pending=audio==CommandAudio::pending;
    if(pending && (!i.recipient.executor.parallel() || !i.weather_random ||
                   i.observers.mask()!=((1u<<i.views)-1u)))
        throw FormatError("Local presentation released an incomplete listener set");
    if(i.phase!=(pending?Impl::Phase::collecting:Impl::Phase::retiring) || !i.owns(sample) ||
       i.display.tu15_world().authority_backing_revision()!=i.display_revision)
        throw FormatError("Local presentation sealed the wrong command");
    i.feedback.emplace(i.display.memory(),i.observers,std::move(*i.deferred_nodes));
    i.deferred_nodes.reset();
    // A view can complete between two samples of the same command. Check
    // the native bindings on their owner before handing off the receipt.
    if(i.recipient.executor.parallel())i.projection->require_bank(i.display.memory(),i.verify);
    i.phase=pending?Impl::Phase::awaiting_audio:Impl::Phase::completed;
}
unsigned LocalPresentationWorld::accept(MultiplayerObjectRuntime& command,std::uint64_t generation) {
    executor().require_command();
    auto& i=*impl_;
    if(i.phase==Impl::Phase::ready)return 0;
    if(i.phase!=Impl::Phase::completed || !i.feedback || generation!=i.generation ||
       i.authority.execution_boundary()!=i.boundary)
        throw FormatError("Stale local presentation feedback crossed a command");
    i.check(command);
    // check() and seal() admitted the matching pair. Staging the receipt
    // only reads this command and the sealed values. The join in finish()
    // validates both banks again, including writes after the display seal.
    const auto packet=i.feedback->stage(command.memory());
    i.projection->apply_validated(packet);
    // The validated render-cache frame proves that the display advanced
    // once. Its allocator cannot clear the command's queued flags. Let
    // the original frame owner advance that separate queue as well.
    i.geometry->advance([&]{command.tu15_world().call_actual(0x130890u);});
    ++i.stats.geometry_frames;
    i.staged_revision=i.authority.execution_boundary();
    const auto mask=i.feedback->observers.mask();
    i.stats.deferred_nodes+=i.feedback->nodes.size();
    i.stats.feedback_bytes+=packet.size();
    ++i.stats.feedback;
    i.stats.observers+=std::popcount(mask);
    i.feedback.reset();
    i.phase=Impl::Phase::ready;
    return mask;
}
void LocalPresentationWorld::finish(MultiplayerObjectRuntime& command,
        const View& sample,bool lens_submitted) {
    executor().require_joined();
    auto& i=*impl_;
    i.check(command);
    if(i.phase!=Impl::Phase::ready || !i.stamp || !i.owns(sample))
        throw FormatError("Local presentation finished a different submission");
    // Only acknowledge the completed lens stamp after the renderer joins.
    // A command without a replacement capture must stay superseded.
    const bool staged=i.staged_current();
    const auto packet=i.stamp->finish(command.memory(),i.display.memory(),lens_submitted);
    i.projection->accept(packet);
    if(staged)i.staged_revision=i.authority.execution_boundary();
    i.stamp.reset();
    ++i.stats.finished;
    if(lens_submitted)++i.stats.stamps;
}
const LocalPresentationWorld::Stats& LocalPresentationWorld::stats() const {return impl_->stats;}
} // namespace halo2
