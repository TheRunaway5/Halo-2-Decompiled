#pragma once
#include "halo2/mcc_sound_metadata_publication.hpp"
#include "halo2/multiplayer_network.hpp"
#include "halo2/multiplayer_sound_route_tu15.hpp"
#include "halo2/multiplayer_world.hpp"
#include "../multiplayer_sound_request_fixture.hpp"
#include <nlohmann/json.hpp>

namespace halo2::test {
// Optional real recipient for the existing destruction scenes. Use the
// peer's spawn as the listening position, even if it is far from the blast.
class JoinedDestructionSoundTu15 {
    MultiplayerPreparedWorld &world_;
    LanHost host_;
    LanClient client_;
    MultiplayerSoundCursorTu15 cursor_;
    MultiplayerSoundPairsTu15 pairs_;
    std::vector<MultiplayerAudioSubmission> packets_;
    std::vector<MultiplayerSoundRequestTu15> received_sounds_;
    MultiplayerAudio audio_;
    std::array<Controls,1> input_{};
    std::array<Controls,multiplayer_capacity> received_{};
    nlohmann::json &report_;
    double energy_{};
    static bool destruction(std::string_view name) {
        return name.starts_with("sound\\vehicles\\damage_effects\\") ||
               name.ends_with("\\ghost_initial_destroyed") || name.ends_with("\\fusion_coil_destroyed");
    }
public:
    JoinedDestructionSoundTu15(MultiplayerPreparedWorld &world,nlohmann::json &report)
        :world_(world),host_(world.match,0,789),client_(host_.join_address(),789,1),
         audio_(world.cache,0x715541,{SdlSoundPlatformConfiguration::Delivery::Manual,256,{}},
            [&](const auto &packet){packets_.push_back(packet);}),report_(report) {
        audio_.bind_native_loop_metadata(MccSoundMetadataPublication::create(world.cache));
        for(unsigned i=0;i<32 && !client_.ready();++i) {
            client_.send(input_);host_.receive(received_);host_.broadcast();client_.receive();
        }
        if(!client_.ready() || client_.slots().size()!=1 || !client_.error().empty())
            throw FormatError("Destruction sound recipient did not join");
        cursor_.consume(client_.state().source_sound_events);
        report_={{"slot",client_.slots().front()},{"sounds",nlohmann::json::array()},
            {"same_time_rejections",nlohmann::json::array()}};
    }
    void receive() {
        client_.send(input_);host_.receive(received_);host_.broadcast();client_.receive();
        const auto &state=client_.state();
        if(!client_.error().empty() || state.tick!=world_.match.simulation().ticks() ||
           state.source_sound_events!=world_.match.state().source_sound_events)
            throw FormatError("Destruction sound journal differed on UDP receipt");
        const auto &player=state.players[client_.slots().front()];
        audio_.listeners(std::array{player.position});
        const std::array views{NativeWeaponAudioViewTu15{player.source_unit,player.source_weapon,player.secondary_weapon.datum}};
        pairs_.begin_tick();
        std::vector<MultiplayerSoundRequestTu15> accepted;
        for(const auto &e:cursor_.consume(state.source_sound_events)) {
            const auto *tag=world_.cache->query_tag({.handle=TagHandle{e.sound},.group=TagGroup{"snd!"}});
            if(!tag || tag->name.starts_with("sound_remastered\\"))throw FormatError("Invalid destruction sound");
            if(!destruction(tag->name))continue;
            const MultiplayerSoundRequestTu15 request{e.sound,e.raw};
            received_sounds_.push_back(request);
            const auto before=packets_.size();
            const auto voice=pairs_.deliver(request,*world_.cache,audio_,views,
                [](auto){return std::optional<unsigned>{};},[](auto,auto){return false;},true);
            // TU1.5 12B010 suppresses a second request from the same
            // owner, callback and tag at the same scheduler time. Verify
            // that the second request arrived and consumed its fallback.
            const bool repeat=request.owner()!=0xffffffffu && std::ranges::any_of(accepted,[&](const auto &a){
                return a.sound==request.sound && a.owner()==request.owner() &&
                    Bytes(a.raw).u32(0x58)==Bytes(request.raw).u32(0x58);
            });
            bool fallback{};
            pairs_.play(MultiplayerSoundPairsTu15::Producer::Presentation,e.sound,request.owner(),
                request.position(),[&]{fallback=true;return true;});
            if(fallback)throw FormatError("Joined destruction sound left an unpaired presentation");
            if(repeat) {
                if(voice || packets_.size()!=before)throw FormatError("Replayed same-time owner sound");
                report_["same_time_rejections"].push_back({{"tick",e.tick},{"serial",e.serial},
                    {"sound",tag->name},{"owner",request.owner()},{"callback",Bytes(request.raw).u32(0x58)}});
                continue;
            }
            if(!voice || packets_.size()!=before+1 || packets_.back().voice!=*voice ||
               packets_.back().sound!=e.sound || packets_.back().owner!=request.owner() ||
               !packets_.back().frames || !packets_.back().position)
                throw FormatError("Joined destruction sound did not submit once");
            const auto p=request.position(),actual=*packets_.back().position;
            if(p.x!=actual.x || p.y!=actual.y || p.z!=actual.z)throw FormatError("Joined blast moved");
            accepted.push_back(request);
            report_["sounds"].push_back({{"tick",e.tick},{"serial",e.serial},{"sound",tag->name},
                {"owner",request.owner()},{"position",{p.x,p.y,p.z}},{"frames",packets_.back().frames}});
        }
        if(cursor_.missing_prefix || !cursor_.consume(state.source_sound_events).empty())
            throw FormatError("Joined destruction event was lost or duplicated");
        for(const float s:audio_.render(1600)) {
            if(!std::isfinite(s))throw FormatError("Nonfinite destruction mix");
            energy_+=double(s)*s;
        }
        audio_.update();
        report_["energy"]=energy_;
    }
    void finish(const nlohmann::json &calls) {
        if(report_.at("sounds").empty() || energy_<=0)throw FormatError("No audible joined destruction sounds");
        std::size_t count{};
        for(const auto &call:calls) {
            const auto name=call.at("name").get<std::string>();
            if(!name.starts_with("sound\\") || !destruction(name))continue;
            const auto bytes=sound_request_bytes(call.at("request_hex").get<std::string>());
            if(count>=received_sounds_.size() || received_sounds_[count].sound!=call.at("sound") ||
               received_sounds_[count].raw!=multiplayer_sound_payload_tu15(bytes))
                throw FormatError("Joined blast differs from the original sound request");
            ++count;
        }
        if(count!=received_sounds_.size())throw FormatError("Unexpected joined blast");
        report_["original_requests"]=count;
    }
};
}
