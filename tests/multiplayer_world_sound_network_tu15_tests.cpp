#include "halo2/multiplayer_world.hpp"
#include "halo2/multiplayer_network.hpp"
#include "halo2/multiplayer_sound_route_tu15.hpp"
#include "halo2/mcc_sound_metadata_publication.hpp"
#include "halo2/physics_live_world_tu15.hpp"
#include <bit>
#include <cmath>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

using namespace halo2;
namespace {
using Json=nlohmann::json;
void check(bool ok,const char *reason){if(!ok)throw FormatError(reason);}

Json run(const std::filesystem::path &maps,const std::filesystem::path &scratch,unsigned views,bool host_throw=false,
         UiVariant variant={"Slayer",0,{}},bool teams=false) {
    MultiplayerOptions options;
    options.variant=variant;
    if(teams)options.selected_teams={0};
    options.map=maps/"lockout.map";options.shared_maps=maps;options.source_object_world=true;
    options.mute=true;options.session_random_seed=0x105240;
    options.dedicated=views==1;options.local_players=options.dedicated?0:1;
    options.source_object_savegame_directory=scratch/variant.name/(std::to_string(views)+(host_throw?"-host":"-client"));
    MultiplayerPreparedWorld world(options);
    LanHost host(world.match,0,789,variant);
    const std::vector<std::int8_t> selected(teams?views:0,1);
    LanClient client(host.join_address(),789,views,selected);
    std::array<Controls,multiplayer_capacity> controls{};
    std::vector<Controls> local(views);
    for(unsigned n=0;n<32 && !client.ready();++n) {
        client.send(local);host.receive(controls);host.broadcast();client.receive();
    }
    check(client.ready() && client.error().empty() && client.slots().size()==views,"Audio recipient did not join");
    MultiplayerSoundCursorTu15 cursor;
    check(cursor.consume(client.state().source_sound_events).empty(),"Replayed sound history on join");
    std::vector<MultiplayerAudioSubmission> packets;
    MultiplayerAudio audio(world.cache,0x715541,{SdlSoundPlatformConfiguration::Delivery::Manual,256,{}},
        [&](const auto &p){packets.push_back(p);});
    audio.bind_native_loop_metadata(MccSoundMetadataPublication::create(world.cache));
    MultiplayerSoundPairsTu15 pairs;
    auto &native=world.source_objects->tu15_world();
    const auto name=[&](std::uint32_t sound) {
        const auto *tag=world.cache->query_tag({.handle=TagHandle{sound},.group=TagGroup{"snd!"}});
        return tag?std::string(tag->name):std::string{};
    };
    const auto grenade=[&](std::uint32_t sound) {
        return name(sound).starts_with("sound\\weapons\\frag_grenade\\frag_");
    };
    std::vector<MultiplayerSoundRequestTu15> requests;
    struct Clear {PhysicsLiveWorldTu15 &world;~Clear(){world.observe_sound_requests_with_context({});}} clear{native};
    native.observe_sound_requests_with_context([&](auto sound,auto raw,auto zoom) {
        if(std::getenv("HALO2_SOUND_TEST_TRACE"))std::cerr<<"call "<<name(sound)<<" zoom="<<bool(zoom)
            <<" location="<<(std::to_integer<unsigned>(raw[15])&15u)<<" flags="<<Bytes(raw).u32(0)
            <<" owner="<<Bytes(raw).u32(0x50)<<" callback="<<Bytes(raw).u32(0x58)<<'\n';
        if(grenade(sound))if(auto event=MultiplayerSoundRequestTu15::capture(sound,raw,zoom))
            requests.push_back(*event);
    });
    Json sounds=Json::array();
    std::size_t consumed{};bool delayed{};double energy{};
    unsigned bounces{},detonations{},throws{};
    for(unsigned step=0;step<84;++step) {
        local.back().pitch=-1.2f;local.back().grenade=!host_throw && step==8;
        client.send(local);host.receive(controls);
        if(host_throw){controls[0].pitch=-1.2f;controls[0].grenade=step==8;}
        world.match.step(controls);
        world.source_objects->advance_effect_frame(tick_seconds);
        if(std::getenv("HALO2_SOUND_TEST_TRACE") && (step%10==0 || (step>=7 && step<=12))) {
            const auto state=world.match.state();
            const auto id=host_throw?0:client.slots().back();
            const auto &p=state.players[id];
            const auto word=[&](auto at){return Bytes(native.memory().view(at,4)).u32(0);};
            auto game=word(0x4f3218u);
            unsigned all{},local_count{};
            for(unsigned i=0;i<16;++i) {
                all+=std::popcount(word(game+0x1138u+i*4));
                local_count+=std::popcount(word(game+0x1178u+i*4));
            }
            std::cerr<<"step "<<step<<" slot="<<id<<" unit="<<p.source_unit<<" dead="<<p.dead
                <<" clusters="<<all<<','<<local_count
                <<" press="<<controls[id].grenade<<" inventory="<<unsigned(p.grenades[0])<<','<<unsigned(p.grenades[1])
                <<" phase="<<unsigned(p.grenade_action.phase())<<" active="<<state.grenade_projectiles.size()
                <<" impacts="<<state.grenade_detonations.size()<<" sounds="<<state.source_sound_events.size()<<'\n';
        }
        // Skip one real publication with a new bounce. Its successor must
        // recover that exact material request without replaying older ones.
        if(!delayed && std::ranges::any_of(requests,[&](const auto &e){
            return name(e.sound).find("frag_bnc")!=std::string::npos;
        })) {delayed=true;continue;}
        host.broadcast();client.receive();
        const auto &state=client.state();
        check(client.error().empty() && state.tick==world.match.simulation().ticks(),"UDP receipt lost its simulation tick");
        check(state.source_sound_events==world.match.state().source_sound_events,"UDP changed the sound journal");
        std::vector<NativeWeaponAudioViewTu15> locals;
        std::vector<Vec3> listeners;
        for(auto slot:client.slots()) {
            const auto &p=state.players[slot];
            locals.push_back({p.source_unit,p.source_weapon,p.secondary_weapon.datum});
            listeners.push_back(p.position);
        }
        audio.listeners(listeners);
        pairs.begin_tick();
        for(const auto &e:cursor.consume(state.source_sound_events)) {
            if(!grenade(e.sound))continue;
            check(consumed<requests.size(),"UDP invented a Classic grenade cue");
            const auto &source=requests[consumed++];
            const auto path=name(e.sound);
            const bool animation=path.ends_with("frag_throw");
            if(animation)check(source.owner()==state.players[host_throw?0:client.slots().back()].source_unit &&
                source.spatial()!=host_throw,"Throw origin lost its native unit or perspective");
            check(source.sound==e.sound && multiplayer_sound_payload_tu15(source.raw,animation && host_throw)==e.raw,
                "Recipient lost the actual source-selected grenade cue");
            const MultiplayerSoundRequestTu15 request{e.sound,e.raw};
            const auto before=packets.size();
            const auto voice=pairs.deliver(request,*world.cache,audio,locals,
                [](auto){return std::optional<unsigned>{};},[](auto,auto){return false;},true);
            check(voice && packets.size()==before+1 && packets.back().voice==*voice &&
                packets.back().sound==e.sound && packets.back().frames && packets.back().owner==source.owner(),
                "Joined grenade request did not submit exactly once");
            const auto &packet=packets.back();
            throws+=animation;
            if(!animation || host_throw) {
                const auto point=source.position();
                check(packet.position && packet.position->x==point.x && packet.position->y==point.y &&
                    packet.position->z==point.z,"Grenade request moved in transit");
                bounces+=path.find("frag_bnc")!=std::string::npos;
                detonations+=path.ends_with("frag_expl");
            }else {
                check(packet.view==views-1 && !packet.position && packet.kind==MultiplayerAudioKind::FirstPerson,
                    "Centered grenade throw crossed recipient views");
            }
            sounds.push_back({{"name",path},{"serial",e.serial},{"tick",e.tick},{"receipt",state.tick},
                {"view",packet.view},{"spatial",bool(packet.position)},{"frames",packet.frames}});
        }
        check(cursor.consume(state.source_sound_events).empty(),"Repeated receipt duplicated audio");
        for(float sample:audio.render(1600)) {
            check(std::isfinite(sample),"Joined grenade mix is nonfinite");
            energy+=double(sample)*sample;
        }
        audio.update();
    }
    Json result{{"mode",variant.name},{"dedicated",options.dedicated},{"views",views},{"host_throw",host_throw},{"requests",requests.size()},
        {"delivered",sounds},{"throws",throws},{"bounces",bounces},{"detonations",detonations},
        {"missed_publication",delayed},{"lost",cursor.missing_prefix},{"energy",energy}};
    std::cout<<result.dump()<<std::endl;
    check(consumed==requests.size() && delayed && !cursor.missing_prefix && energy>0 && bounces &&
        detonations==1 && throws==1,"Missing source, UDP or mixer grenade coverage");
    return result;
}
}
int main(int argc,char **argv)try {
    check(argc==3 || argc==4,"Supply prepared MCC maps, report and optional variant fixture");
    if(!std::filesystem::exists(std::filesystem::path(argv[1])/"lockout.map"))return 77;
    const auto scratch=std::getenv("HALO2_TEST_SCRATCH");check(scratch,"Use owned scratch storage");
    Json rows=Json::array();
    if(argc==3) {
        for(unsigned views:{1u,2u,4u})rows.push_back(run(argv[1],scratch,views));
        rows.push_back(run(argv[1],scratch,2,true));
    }else {
        const auto presets=Json::parse(std::ifstream(argv[3])).at("variants");
        for(const auto *name:{"Team Slayer","Oddball","King","Multi Flag CTF","Multi Bomb","3 Plots","2 on 1"}) {
            const auto found=std::ranges::find_if(presets,[&](const auto &v){return v.at("name")==name;});
            check(found!=presets.end(),"Missing TU1.5 variant preset");
            UiVariant preset{name,found->at("frontend_engine").get<unsigned>(),{}};
            for(const auto &write:found->at("writes"))preset.values.append(write[0].get<unsigned>(),write[1].get<int>());
            const auto type=found->at("source_type").get<unsigned>();
            std::cout<<"Testing "<<name<<std::endl;
            rows.push_back(run(argv[1],scratch,2,false,preset,type==1 || type==2 || type==8 || type==9));
        }
    }
    std::ofstream(argv[2])<<Json{{"passed",true},{"transport","UDP loopback"},{"output","manual SDL"},
        {"host_muted",true},{"cases",rows}}.dump(2)<<'\n';
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
