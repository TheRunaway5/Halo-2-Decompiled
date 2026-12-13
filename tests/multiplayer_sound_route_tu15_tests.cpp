#include "halo2/multiplayer_sound_route_tu15.hpp"
#include "halo2/multiplayer_sound_journal_tu15.hpp"
#include "halo2/multiplayer_sound_listeners_tu15.hpp"
#include <bit>
#include <iostream>

using namespace halo2;
namespace {
void check(bool ok,const char *why){if(!ok)throw FormatError(why);}
constexpr std::uint32_t none=0xffffffffu;
constexpr std::array<NativeWeaponAudioViewTu15,2> views{{
    {0x80010001,0x80010002,none},{0x80010003,0x80010004,0x80010005}}};
auto vehicle=[](std::uint32_t owner)->std::optional<unsigned>{
    if(owner==0x80010006)return 1;
    return {};
};
auto request(std::uint32_t flags,unsigned location,std::uint32_t owner,
        std::optional<std::uint32_t> zoom={}) {
    std::array<std::byte,160> bytes{};
    const auto put=[&](unsigned at,std::uint32_t value) {
        for(unsigned n=0;n<4;++n)bytes[at+n]=std::byte(value>>(8*n));
    };
    put(0,flags);put(0x50,owner);bytes[15]=std::byte(0x10|location);
    put(0x10,std::bit_cast<unsigned>(1.f));put(0x18,std::bit_cast<unsigned>(3.f));
    put(0x1c,std::bit_cast<unsigned>(-4.f));put(0x20,std::bit_cast<unsigned>(2.f));
    return MultiplayerSoundRequestTu15::capture(0x81230007,bytes,zoom);
}
}
int main()try {
    using Ears=MultiplayerSoundListenersTu15;
    struct Bank final:SourcePhysicsContactMemory {
        void read(std::uint32_t,std::span<std::byte>)const override {throw FormatError("Unexpected read");}
        void write(std::uint32_t,std::span<const std::byte>)override {throw FormatError("Unexpected write");}
    } a,b;
    const std::array<Ears::Point,2> ears{{{12,0,0},{0,3,4}}};
    check(!Ears::impact_in_range({}, {}, 26) && !Ears::impact_in_range(ears,{},25) &&
        Ears::impact_in_range(ears,{},26),"Remote impact radius lost its strict comparison");
    const auto visible=[] {return true;};
    const auto hidden=[] {return false;};
    check(Ears::effect_in_range(ears,{},6,7,hidden) && !Ears::effect_in_range(ears,{},5,7,hidden) &&
        Ears::effect_in_range(ears,{},3,5,visible) && !Ears::effect_in_range(ears,{},3,4,visible),
        "Remote effect near, visibility or far boundary changed");
    const auto read=[](unsigned at) {
        if(at==0x4f3218u)return 0x1000u;
        if(at==0x2174u)return 0x80000000u;
        throw FormatError("Unexpected cluster word");
    };
    check(Ears::visible_to_players(511,read) && !Ears::visible_to_players(510,read) &&
        !Ears::visible_to_players(0xffff,read),"Remote effect used the wrong visibility bit");
    {
        Ears outer(&a,ears);
        check(Ears::remote(a).size()==2 && Ears::remote(b).empty(),"Remote listener crossed banks");
        {Ears nested(&b,{});check(Ears::remote(a).empty(),"Nested world inherited remote listeners");}
        check(Ears::remote(a).size()==2,"Nested world lost the previous listener set");
    }
    check(Ears::remote(a).empty(),"Remote listener survived its authority tick");
    check(request(0x2d,0,views[1].secondary).value().view(views,vehicle,4)==1,"Local offhand lost its view");
    check(request(0x2d,0,0x80010006).value().view(views,vehicle,4)==1,"Seated local sound lost its view");
    check(!request(0x2d,0,0x80020004).value().view(views,vehicle,4),"Remote centered sound used a local slot");
    check(!request(0x2d,0,views[0].unit).value().view(views,vehicle,4),"Unit acquired a weapon-only centered route");
    check(request(0x2d,0,views[1].unit).value().view(views,vehicle,12)==1,"Local grenade throw lost its view");
    check(!request(0x2d,0,views[1].unit^0x10000).value().view(views,vehicle,12),"Wrong generation received a throw");
    check(!request(0x2d,1,views[1].primary,views[1].unit),"Zoom entered ordinary impulse delivery");
    check(!request(0x3d,1,views[1].primary),"Loop entered impulse delivery");
    check(request(0x2d,2,views[1].primary)->view(views,vehicle,4)==1,"Local listener-relative sound lost its view");
    check(!request(0x2d,2,0x80020004)->view(views,vehicle,4),"Remote listener-relative sound played locally");
    check(!request(0x05,2,views[1].primary),"Unowned listener-relative cue acquired a local view");
    check(!request(0x2d,3,views[1].primary),"Unknown location entered impulse delivery");
    // TU1.5 18CEFC calls observed for a fusion coil and an unoccupied Warthog.
    // Offset 50h is scratch when bit 3 is clear, even if it aliases a local object.
    const auto blast=request(0x05,1,views[1].primary);
    check(blast && blast->spatial() && blast->owner()==none && blast->view(views,vehicle,1)==0,
          "Ownerless explosion was discarded or bound to a local weapon");
    const auto vehicle_blast=request(0x2d,1,0xe2b30044);
    check(vehicle_blast && vehicle_blast->owner()==0xe2b30044 && vehicle_blast->view(views,vehicle,1)==0,
          "Detached vehicle sound required a local seat");
    check(blast->position().x==3 && blast->position().y==-4 && blast->position().z==2,
          "World location changed in transit");
    check(request(0x2d,1,views[1].secondary).value().view(views,vehicle,4)==1,"Local impulse lost its existing view");
    check(!request(0x25,0,views[1].secondary),"Centered announcer entered ordinary impulse delivery");
    using Producer=MultiplayerSoundPairsTu15::Producer;
    MultiplayerSoundPairsTu15 pairs;
    unsigned voices{};
    const auto emit=[&](Producer producer,std::uint32_t owner,Vec3 point) {
        pairs.play(producer,blast->sound,owner,point,[&]{++voices;return true;});
    };
    const auto point=blast->position();
    emit(Producer::Source,none,point);
    emit(Producer::Source,none,point);
    emit(Producer::Presentation,5,point);
    emit(Producer::Presentation,7,point);
    check(voices==2,"Repeated calls from one producer merged or played twice");
    emit(Producer::Presentation,8,point);
    emit(Producer::Source,none,point);
    check(voices==3,"Particle frame repeated a presented sound");
    emit(Producer::Source,9,point);
    emit(Producer::Presentation,10,point);
    emit(Producer::Presentation,9,{3,-4,2.1f});
    check(voices==6,"Separate owners or markers merged");
    pairs.begin_tick();
    emit(Producer::Presentation,9,point);
    check(voices==7,"A previous tick suppressed the next bounce");
    pairs.begin_tick();
    pairs.play(Producer::Source,blast->sound,none,point,[]{return false;});
    emit(Producer::Presentation,9,point);
    check(voices==8,"Failed source submission silenced the presentation");
    pairs.begin_tick();
    emit(Producer::Source,7,point);
    pairs.play(Producer::Presentation,blast->sound,7,std::nullopt,[&]{++voices;return true;});
    check(voices==9,"Device event replayed the same attached request");
    pairs.begin_tick();
    emit(Producer::Source,none,point);
    emit(Producer::Source,3,point);
    emit(Producer::Presentation,3,point);
    emit(Producer::Presentation,4,point);
    check(voices==11,"Unowned request consumed the only exact match in a burst");
    pairs.begin_frame();
    pairs.begin_tick();
    emit(Producer::Source,7,point);
    pairs.begin_tick();
    const auto drain=[&]{
        pairs.play(Producer::Presentation,blast->sound,7,point,[&]{++voices;return true;},true);
    };
    drain();
    check(voices==12,"Frame-end prop replayed a source from a previous tick in the batch");
    drain();
    check(voices==13,"A single catch-up source suppressed more than one presentation");
    pairs.begin_tick();
    emit(Producer::Source,7,point);
    pairs.begin_tick();
    pairs.begin_frame();
    drain();
    check(voices==15,"Old catch-up source silenced a later frame");
    pairs.begin_tick();
    emit(Producer::Source,7,point);
    pairs.begin_frame();
    emit(Producer::Source,7,point);
    pairs.begin_tick();
    drain();
    check(voices==17,"Same-tick refresh replayed after advancing the receipt");
    drain();
    check(voices==18,"Old source from a refreshed tick silenced a second presentation");
    pairs.begin_tick();
    emit(Producer::Source,7,point);
    pairs.begin_tick();
    emit(Producer::Source,none,point);
    drain();
    pairs.play(Producer::Presentation,blast->sound,8,point,[&]{++voices;return true;},true);
    check(voices==20,"Deferred catch-up stole an unowned source before its exact match");

    auto raw=vehicle_blast->raw;
    raw[8]=raw[0x54]=raw[0x90]=std::byte{0xca};
    raw[0x58]=std::byte{0xdd};
    raw[0xe]=std::byte{3};
    raw[0x3f]=std::byte{0x40};
    const auto payload=multiplayer_sound_payload_tu15(raw);
    check(payload && (*payload)[8]==std::byte{} && (*payload)[0x54]==std::byte{} &&
        (*payload)[0x90]==std::byte{} && (*payload)[0x58]==std::byte{0xdd} &&
        (*payload)[0xe]==std::byte{1} && Bytes(*payload).f32(0x3c)==2.f &&
        multiplayer_sound_payload_tu15(*payload)==payload,"Unsafe or lossy world-sound serialization");
    raw[0x3f]=std::byte{0x7f};raw[0x3e]=std::byte{0x80};
    check(!multiplayer_sound_payload_tu15(raw),"Infinite extended height accepted");
    check(!multiplayer_sound_payload_tu15(request(0x2d,2,views[1].primary)->raw),
        "Local listener-relative request crossed the network");
    MultiplayerSoundCursorTu15 cursor;
    std::array<MultiplayerSoundEventTu15,2> events{{
        {20,3,vehicle_blast->sound,*payload},{21,3,vehicle_blast->sound,*payload}}};
    validate_multiplayer_sound_events_tu15(events,3);
    check(cursor.consume(std::span(events).first(1)).empty() && cursor.serial==20,
        "Initial receipt replayed pre-join events");
    check(cursor.consume(events).size()==1 && cursor.consume(events).empty() &&
        cursor.serial==21 && !cursor.missing_prefix,"Same-tick append was dropped or replayed");
    events[0].serial=24;events[1].serial=25;
    check(cursor.consume(events).size()==2 && cursor.missing_prefix==2 &&
        cursor.consume(events).empty() && cursor.missing_prefix==2,"Lost journal prefix miscounted");
    constexpr std::array<Vec3,2> listeners{{{0,0,0},{50,0,0}}};
    check(multiplayer_footstep_audible({50,0,0},listeners),"Second view lost its own footsteps");
    check(multiplayer_footstep_audible({50,6,8},listeners),"Footstep at the cull distance was dropped");
    check(!multiplayer_footstep_audible({50,6,8.1f},listeners),"Distant footstep evaded the cull");
    check(!multiplayer_footstep_audible({},{}),"Footstep played without a connected listener");
    std::cout<<"PASS TU1.5 multiplayer world and local sound routing\n";
}catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
