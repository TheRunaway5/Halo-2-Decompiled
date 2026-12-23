#include "halo2/multiplayer_network.hpp"
#include "halo2/multiplayer_world.hpp"
#include "halo2/native_vista_announcer.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

using namespace halo2;
namespace {
void check(bool value,const char* reason) {if(!value)throw FormatError(reason);}
}

int main(int argc,char** argv)try {
    check(argc==4,"Supply prepared MCC Lockout, original variant presets and the selected preset name");
    const auto scratch=std::getenv("HALO2_TEST_SCRATCH");
    check(scratch,"Use owned test storage");
    MultiplayerOptions options;
    options.map=argv[1];options.shared_maps=options.map.parent_path();
    const auto presets=nlohmann::json::parse(std::ifstream(argv[2])).at("variants");
    const auto preset=std::ranges::find_if(presets,[&](const auto& p){return p.at("name")==argv[3];});
    check(preset!=presets.end(),"Unknown TU1.5 variant preset");
    options.variant={argv[3],preset->at("frontend_engine").get<unsigned>(),{}};
    for(const auto& w:preset->at("writes"))options.variant.values.append(w[0].get<unsigned>(),w[1].get<int>());
    options.variant.values.set(17,5); // five-second respawn for every family
    const bool teams=source_game_variant_get(source_game_variant(options.variant),91)!=0;
    options.dedicated=true;options.mute=true;options.local_players=0;
    options.source_object_world=true;options.session_random_seed=0x12345678u;
    options.source_object_savegame_directory=std::filesystem::path(scratch)/"respawn-host";
    MultiplayerPreparedWorld world(options);
    auto& match=world.match;
    check(match.source_engine_owned() && world.local_slots.empty(),"Expected a TU1.5 authority without local views");
    LanHost host(match,0,789,options.variant);
    LanClient split(host.join_address(),789,2,std::vector<std::int8_t>(teams?2:0,0));
    LanClient other(host.join_address(),789,1,std::vector<std::int8_t>(teams?1:0,1));
    std::array<Controls,multiplayer_capacity> controls{};
    const auto receive=[&] {
        split.send(std::array<Controls,2>{});other.send(std::array<Controls,1>{});host.receive(controls);
    };
    const auto publish=[&] {
        host.broadcast();split.receive();other.receive();
        check(split.error().empty() && other.error().empty(),"Failed to receive the dedicated host snapshot");
    };
    for(unsigned n=0;n<32 && (!split.ready() || !other.ready());++n){receive();publish();}
    check(split.ready() && split.slots().size()==2 && other.ready() && other.slots().size()==1,
        "Both countdown listeners must complete a UDP join");
    for(unsigned n=0;n<6;++n){receive();match.step(controls);publish();}
    const auto victim=split.slots().back(),killer=other.slots().front();
    const auto player=match.player(victim).source_datum,unit=match.player(victim).source_current_object;
    check(unit!=null_datum && match.player(killer).source_current_object!=null_datum,
        "Source factory did not create the dedicated players");

    // The journal contains an activation for each player. The two local
    // recipients share one mode line. Keep it queued through the countdown.
    constexpr std::array<std::string_view,10> names{"","capture_the_flag","slayer","oddball",
        "king_of_the_hill","","","juggernaut","territories","assault"};
    const auto mode=names.at(match.source_engine());
    check(!mode.empty(),"Missing mode cue identity");
    const auto mode_path=std::string(R"(sound\dialog\multiplayer\games\names\)")+std::string(mode);
    unsigned starts{};
    std::vector<MultiplayerAudioSubmission> packets;
    NativeVistaAnnouncerConfiguration config{options.shared_maps,world.cache->scenario(),world.cache->original_data(),
        0,30,{0x027f,0x1f80},false,0x5821b36d,{SdlSoundPlatformConfiguration::Delivery::Manual,256,{}}};
    config.source_tu15=true;config.selected_cache_path=options.map;
    config.audio_observer=[&](const auto& packet){
        const auto* tag=world.cache->find_tag(TagHandle{packet.sound},TagGroup{"snd!"});
        check(tag && packet.frames,"Invalid announcement packet");
        if(tag->name==mode_path)++starts;
        else packets.push_back(packet);
    };
    auto audio=NativeVistaAnnouncer::open(std::move(config));
    std::uint32_t cursor{},last_tick{};
    for(const auto& event:split.state().source_engine_events) {
        cursor=event.serial;
        if(event.words[0] && event.words[1]==0)audio->publish_source_event(event,split.slots());
    }
    const auto advance_audio=[&] {
        double energy{};
        for(float sample:audio->render_manual(1600)) {
            check(std::isfinite(sample),"Countdown audio contained a nonfinite sample");
            energy+=double(sample)*sample;
        }
        audio->audio_update(1.f,match.simulation().sound_classes().gains());
        return energy;
    };
    // The same declared death inputs as multiplayer_event_messages_tu15_tests.
    // Actual 15F8B0, ownership release and ordinary world steps produce the
    // countdown and event packets. No caller supplies a timer or announcement.
    auto& objects=*world.source_objects;
    objects.tu15_world().call_actual(0x15f8b0u,
        std::array{match.player(killer).source_datum,player,0u,63u});
    objects.kill_biped(unit);
    constexpr std::array<int,4> expected{90,60,30,1};
    bool withheld{},respawned{};
    for(unsigned n=0;n<320;++n) {
        const auto before=match.state();
        const auto remaining=before.players[victim].source_respawn_countdown;
        receive();match.step(controls);audio->pre_world_tick();
        const auto after=match.state();
        const auto& journal=after.source_engine_events;
        // 1607EA..160845 compares player+164 before the decrement, independently
        // of the floored seconds that control the automatic scoreboard.
        if(!withheld && remaining==90) {withheld=true;last_tick=before.tick;continue;}
        publish();
        check(split.state().tick==after.tick && other.state().tick==after.tick &&
            split.state().source_engine_events==journal && other.state().source_engine_events==journal,
            "UDP receipt changed the original respawn journal");
        const auto count=packets.size();
        for(const auto& event:split.state().source_engine_events) {
            if(event.serial<=cursor)continue;
            cursor=event.serial;
            if(event.words[0]!=0 || (event.words[1]!=20 && event.words[1]!=21))continue;
            check(count<expected.size() && (count?remaining==expected[count]:withheld && remaining==89) &&
                event.tick==(count?before.tick:last_tick) && event.words[1]==(count==3?21u:20u),
                "Respawn notice did not come from the original pre-decrement tick");
            check(event.words[2]==player && event.words[3]==player && event.players[victim].datum==player,
                "Respawn notice lost its target or full player identity");
            check(audio->publish_source_event(event,other.slots()).empty() &&
                audio->publish_source_event(event,split.slots().first(1)).empty() && packets.size()==count,
                "Countdown leaked to a different peer or a non-targeted local player");
            const auto selected=audio->publish_source_event(event,split.slots());
            check(selected.size()==1 && selected.front().requested && !selected.front().announcer &&
                packets.size()==count+1 && packets.back().frames && !packets.back().position &&
                packets.back().sound==selected.front().sound,"Expected one immediate centered respawn cue");
            const auto* tag=world.cache->find_tag(TagHandle{packets.back().sound},TagGroup{"snd!"});
            check(tag && tag->name==(count==3?R"(sound\game_sfx\multiplayer\player_respawn)":
                R"(sound\game_sfx\multiplayer\countdown_for_respawn)"),"Wrong authored respawn sound");
            std::cout<<"source tick "<<event.tick<<" receipt "<<after.tick<<" "<<tag->name<<'\n';
        }
        const auto energy=advance_audio();
        if(packets.size()!=count)check(energy>0,"Respawn cue produced silent PCM");
        const auto current=after.players[victim].source_unit;
        if(current!=null_datum && current!=unit){respawned=true;break;}
    }
    check(withheld && respawned && packets.size()==expected.size(),"Dedicated countdown sequence incomplete");
    check(starts==1,"Joined mode announcement was missing, duplicated or incorrect");
    for(unsigned n=0;n<60 && audio->snapshot().completions.size()!=packets.size()+starts;++n)advance_audio();
    const auto done=audio->snapshot();
    check(done.completions.size()==packets.size()+starts && std::ranges::all_of(done.completions,[](const auto& c){
        return c.packet.status==SdlSoundCompletionStatus::Success && c.packet.pcm_frames;
    }),"Respawn PCM did not retire successfully");
    std::cout<<"PASS "<<argv[3]<<" announcement "<<mode_path<<", TU1.5 respawn timing, UDP recovery, split-view targeting and PCM\n";
    return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
