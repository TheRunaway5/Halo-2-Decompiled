#include "../src/gameplay/multiplayer/local_presentation_world.hpp"
#include "../src/gameplay/multiplayer/local_presentation_executor.hpp"
#include "halo2/multiplayer_object_runtime.hpp"
#include "halo2/multiplayer_presentation.hpp"
#include "halo2/multiplayer_world.hpp"
#include "halo2/source_match_authority.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include <array>
#include <bit>
#include <cstdlib>
#include <iostream>
#include <future>
#include <string_view>
#include <utility>

namespace {
using namespace halo2;
void check(bool valid,const char* message) {
    if(!valid)throw FormatError(message);
}
void refuses(auto operation,std::string_view expected) {
    try{operation();}
    catch(const FormatError& error) {
        if(std::string_view(error.what()).find(expected)!=std::string_view::npos)return;
        throw;
    }
    throw FormatError("Publication accepted an invalid transition: "+std::string(expected));
}
std::uint32_t camera_x(MultiplayerObjectRuntime& owner,unsigned view) {
    return Bytes(owner.memory().view(0x4f655cu+view*0x358u,4)).u32(0);
}
void exercise(const std::filesystem::path& path,const std::filesystem::path& scratch,bool independent=false) {
    MultiplayerOptions options;
    options.map=path;options.shared_maps=path.parent_path();options.local_players=2;
    options.source_object_savegame_directory=scratch/"command";
    options.session_random_seed=0x12345678u;options.starting_weapon=5;options.mute=true;
    MultiplayerPreparedWorld world(options);
    check(world.cache->is_mcc() && world.source_objects && world.source_objects->owns_physics() &&
          world.local_slots.size()==2,"Missing two-player native MCC authority");
    world.bind_source_local_views(world.local_slots);
    auto& command=*world.source_objects;
    auto& match=world.match;
    LocalPresentationWorld presentation(match,*world.cache,options.bsp,options.gameplay_xbe,independent);
    auto state=match.state();
    auto previous=state;
    SourceWorldInterpolation nodes;
    SceneInterpolation placements;
    capture_multiplayer_body_poses(nodes,state,state,true);
    placements.capture(state.tick,match.simulation().scene().objects());
    std::array<Controls,multiplayer_capacity> neutral{};
    const auto step=[&] {
        match.step(neutral);
        previous=std::move(state);
        state=match.state();
        capture_multiplayer_body_poses(nodes,previous,state);
        placements.capture(state.tick,match.simulation().scene().objects());
    };
    const auto scene=[&](std::uint64_t generation) {
        return presentation.capture(generation,previous,state,nodes,placements,SourcePortalMaskState{},state.tick);
    };
    const auto publish=[&](const auto& endpoint) {
        presentation.publish(command,endpoint,0.,2);
    };
    std::uint32_t auxiliary=17;
    if(independent) {
        auto& executor=presentation.executor();
        check(executor.parallel() && command.authority_executor_thread(),"Missing independent display owner");
        step();
        auto endpoint=scene(1);
        for(unsigned index=0;index<6;++index) {
            const bool test_retirement=index==5;
            const bool advance=index%2!=0 && !test_retirement;
            const auto generation=endpoint->generation;
            std::optional<LocalPresentationWorld::View> sample;
            const auto tick=state.tick;
            std::promise<void> promoted;
            auto ready=promoted.get_future();
            publish(endpoint);
            try {
                (void)presentation.begin();
                throw FormatError("Admitted a display call on the command thread");
            }catch(const std::logic_error&) {}
            executor.run([&] {
                auto& view=sample.emplace(presentation.begin());
                check(view.native.authority_executor_thread() && !command.authority_executor_thread(),
                      "Local native worlds have a shared executor");
                view.native.begin_model_frame();
                for(unsigned i=0;i<2;++i) {
                    view.native.tu15_world().publish_native_observer_position(i,{40.f+i,2.f,3.f});
                    presentation.observer_published(i);
                    if(!i)presentation.ambient_completed(view,auxiliary);
                    (void)presentation.weather_random(i);
                }
                if(!advance)executor.command([&] {
                    presentation.begin_command_audio(view,auxiliary);
                    presentation.command_audio_completed();
                });
                using Audio=LocalPresentationWorld::CommandAudio;
                presentation.seal(view,advance?Audio::pending:Audio::completed);
                RenderSceneInputs inputs(view);
                // A private binding changed after the seal. Hold that change
                // through command acceptance, with no further native calls.
                // The command may only read the completed receipt. The next
                // join must independently detect any surviving change.
                const std::uint32_t marker=1;
                check(!Bytes(view.native.memory().view(0x50ebbcu,4)).u32(0),"Unexpected checkpoint owner");
                view.native.memory().write(0x50ebbcu,std::as_bytes(std::span(&marker,1)));
                executor.release();
                check(ready.wait_for(std::chrono::seconds(10))==std::future_status::ready,
                      "Command stalled behind CPU preparation");
                ready.get();
                if(test_retirement)return;
                const std::uint32_t none=0;
                view.native.memory().write(0x50ebbcu,std::as_bytes(std::span(&none,1)));
                check(inputs.isolated() && inputs.state.tick==tick && view.scene->generation==generation &&
                      camera_x(view.native,0)==std::bit_cast<std::uint32_t>(40.f),
                      "Promotion invalidated the preceding display");
                // Run the native query on the old owner after the successor is
                // already staged, with no alias back to the new command.
                for(unsigned id:world.local_slots) {
                    const auto unit=inputs.state.players[id].source_unit;
                    if(unit!=null_datum)
                        check(view.native.object_shader_input(unit,0)==1.f,"Lost native material input");
                }
            },[&] {
                try {
                    check(command.authority_executor_thread() && !sample->native.authority_executor_thread(),
                          "Simulation lost its original command executor");
                    if(advance) {
                        refuses([&]{(void)presentation.accept(command,generation);},"Stale local presentation");
                        presentation.begin_command_audio(*sample,auxiliary);
                        refuses([&]{(void)presentation.accept(command,generation);},"Stale local presentation");
                        presentation.command_audio_completed();
                        refuses([&]{presentation.command_audio_completed();},"Local command audio outside");
                    }
                    check(presentation.accept(command,generation)==3,"Lost split-screen feedback");
                    check(!presentation.accept(command,generation),"Applied the sealed view twice");
                    // The receipt was consumed, but this executor still
                    // holds the display. A successor can only be staged.
                    const auto requires_join=[&](auto call) {
                        try{call();}catch(const std::logic_error&){return;}
                        throw FormatError("Entered a two-bank operation during display");
                    };
                    requires_join([&]{presentation.finish(command,*sample,false);});
                    requires_join([&]{publish(endpoint);});
                    if(advance) {step();endpoint=scene(generation+1);}
                    promoted.set_value();
                }catch(...) {promoted.set_exception(std::current_exception());throw;}
            });
            if(test_retirement) {
                refuses([&]{presentation.finish(command,*sample,false);},"display binding changed");
                executor.invoke([&] {
                    const std::uint32_t none=0;
                    sample->native.memory().write(0x50ebbcu,std::as_bytes(std::span(&none,1)));
                });
                refuses([&]{presentation.finish(command,*sample,false);},"storage was replaced");
            } else presentation.finish(command,*sample,false);
        }
        const auto& stats=presentation.stats();
        check(stats.commands==3 && stats.displays==6 && stats.feedback==6 && stats.observers==12 &&
              stats.finished==5,"Lost or repeated independent view");
        return;
    }
    const auto observers=[&](const LocalPresentationWorld::View& view) {
        const auto before=command.execution_mutations();
        // Advance the real per-display cache and visibility epoch, as the
        // renderer does once before the first observer, never once per view.
        view.native.begin_model_frame();
        for(unsigned i=0;i<2;++i) {
            view.native.tu15_world().publish_native_observer_position(i,{100.f+i,2.f,3.f});
            presentation.observer_published(i);
            if(!i) {
                refuses([&]{presentation.observer_published(i);},"published twice");
                presentation.ambient_completed(view,auxiliary);
                if(view.serial==1)
                    refuses([&]{presentation.begin_command_audio(view,auxiliary);},"every published viewport");
            }
            (void)presentation.weather_random(i);
        }
        check(command.execution_mutations()==before,"Private cameras touched the command owner");
    };
    const auto seal=[&](const LocalPresentationWorld::View& view) {
        observers(view);
        presentation.begin_command_audio(view,auxiliary);
        presentation.command_audio_completed();
        presentation.seal(view);
    };

    refuses([&]{(void)presentation.begin();},"published command");
    step();
    const auto first=scene(1);
    SourceMatchAuthority authority(match,command);
    const auto revision=[&]{return authority.execution_boundary();};
    const auto before_publish=revision();
    auto detached=std::make_shared<const LocalPresentationScene>(2,previous,state,nodes,placements,
        match,SourcePortalMaskState{},state.tick);
    refuses([&]{publish(detached);},"superseded command");
    check(revision()==before_publish,"Foreign publication advanced weather");
    publish(first);
    auto sample=presentation.begin();
    std::vector<SoundEvent> events;
    refuses([&]{presentation.advance_audio(events,0.f);},"unfinished display");
    RenderSceneInputs inputs(sample);
    check(inputs.isolated() && inputs.native!=&command && &inputs.state==&first->current &&
          &inputs.objects()!=&match.simulation().scene() && &inputs.devices()!=&match.simulation().devices(),
          "Render inputs still alias the live scene");
    const auto x=camera_x(command,0);
    seal(sample);
    refuses([&]{(void)presentation.accept(command,2);},"Stale local presentation");
    check(camera_x(command,0)==x,"Stale feedback wrote an observer");
    check(presentation.accept(command,1)==3 && !presentation.accept(command,1),
          "Two-view feedback was lost or consumed twice");
    for(unsigned i=0;i<2;++i)
        check(camera_x(command,i)==std::bit_cast<std::uint32_t>(100.f+i),"Observer failed to return");
    refuses([&]{publish(first);},"out-of-order");
    refuses([&]{presentation.finish(command,sample,true);},"stamp escaped");
    presentation.finish(command,sample,false);
    refuses([&]{presentation.finish(command,sample,false);},"different submission");
    refuses([&]{publish(scene(1));},"replaced command");

    presentation.advance_audio(events,1.f/60.f);
    publish(first);
    auto repeat=presentation.begin();
    check(repeat.scene==first && repeat.serial!=sample.serial && &repeat.native==&sample.native,
          "Repeated view changed scene, serial or recipient ownership");
    refuses([&]{presentation.ambient_completed(sample,auxiliary);},"first listener");
    seal(repeat);
    (void)presentation.accept(command,1);
    // A step may overlap submission. Keep the old scene pinned while command
    // history advances, then retire only the matching display serial.
    step();
    check(inputs.state.tick==first->current.tick && state.tick>inputs.state.tick,"Overwritten display history");
    refuses([&]{presentation.finish(command,sample,false);},"different submission");
    presentation.finish(command,repeat,false);
    presentation.advance_audio(events,1.f/60.f);
    const auto advanced=revision();
    refuses([&]{publish(first);},"superseded command");
    check(advanced==revision(),"Stale publication advanced weather");
    const auto skipped=scene(2);
    step(); // Skip presentation of the intermediate command.
    refuses([&]{publish(skipped);},"superseded command");
    const auto next=scene(3);
    publish(next);
    auto third=presentation.begin();
    seal(third);
    (void)presentation.accept(command,3);
    presentation.finish(command,third,false);
    const auto& stats=presentation.stats();
    check(stats.commands==2 && stats.texture_steps==3 && stats.displays==3 && stats.feedback==3 &&
          stats.geometry_frames==3 && stats.observers==6 && stats.finished==3 && !stats.stamps,
          "Skipped or repeated display changed command work or advanced an unsubmitted stamp");
    refuses([&]{publish(first);},"out-of-order");

    // Replacing a scene at the same tick needs a new generation. A command
    // mutation after publication must be detected before accepting feedback.
    const auto changed=scene(4);
    match.advance_audio(0.f);
    presentation.advance_audio(events,0.f);
    refuses([&]{publish(changed);},"superseded command");
    const auto replacement=scene(5);
    publish(replacement);
    const auto before=camera_x(command,0);
    command.tu15_world().publish_native_observer_position(0,{200.f,0.f,0.f});
    auto late=presentation.begin();
    check(camera_x(late.native,0)==before && camera_x(late.native,0)!=camera_x(command,0),
          "View read a camera change after the publication boundary");
    observers(late);
    refuses([&]{presentation.begin_command_audio(late,auxiliary);},"command boundary");
    check(stats.feedback==3 && camera_x(command,0)==std::bit_cast<std::uint32_t>(200.f),
          "Stale collection overwrote the newer camera");
}
}
int main(int argc,char** argv)try {
    if(argc!=2 || !*argv[1] || !std::filesystem::is_regular_file(argv[1]))return 77;
    const auto* scratch=std::getenv("HALO2_TEST_SCRATCH");
    if(!scratch || !*scratch)throw halo2::FormatError("Local presentation test requires owned scratch");
    exercise(argv[1],scratch);
    if(halo2::native_parallel_workers())exercise(argv[1],std::filesystem::path(scratch)/"independent",true);
    std::cout<<"PASS native scene publication, split feedback, repeated samples, skipped commands and stale rejection\n";
    return 0;
} catch(const std::exception& error) {
    std::cerr<<"error: "<<error.what()<<'\n';
    return 1;
}
