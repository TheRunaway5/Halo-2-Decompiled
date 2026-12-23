#include "halo2/muzzle_effects.hpp"
#include "halo2/content.hpp"
#include "halo2/model.hpp"
#include "halo2/model_markers.hpp"
#include "halo2/simulation.hpp"
#include "halo2/effect_sound.hpp"
#include "halo2/original_data.hpp"
#include <iostream>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <cstring>
#include <future>
#include <set>
#include <type_traits>
#include "halo2/fixed_effect_event.hpp"

using namespace halo2;
namespace {
void check(bool value,const char *why){if(!value)throw FormatError(why);}
using PresentationInput=NativeMuzzleEffects::PresentationInput;
static_assert(std::is_nothrow_move_constructible_v<PresentationInput> &&
    std::is_nothrow_move_assignable_v<PresentationInput> &&
    !std::is_copy_constructible_v<PresentationInput> && !std::is_copy_assignable_v<PresentationInput>);
void equal_particles(const std::vector<ParticleDraw>& expected,const std::vector<ParticleDraw>& actual) {
  static_assert(sizeof(ParticleVertexState)==210*sizeof(ShaderVector) &&
      sizeof(ParticleDepthState)==2*sizeof(ShaderVector));
  check(expected.size()==actual.size(),"Published particle count changed");
  for(std::size_t i=0;i<expected.size();++i) {
    const auto& a=expected[i];const auto& b=actual[i];
    check(a.effect_owner==b.effect_owner && a.effect_definition==b.effect_definition && a.material==b.material &&
        !std::memcmp(&a.vertex,&b.vertex,sizeof(a.vertex)) && !std::memcmp(&a.depth,&b.depth,sizeof(a.depth)),
        "Published particle order, source identity, material or exact GPU inputs changed");
  }
}
}
int main(int argc,char **argv) {
  try {
    if(argc!=2 && argc!=3)throw FormatError("Supply original Lockout map and optional TU1.5 XBE");
    if(!std::filesystem::exists(argv[1]))return 77;
    const auto original_data=argc==3?OriginalData::load_xbe(argv[2]):nullptr;
    if(original_data)check(original_data->image==OriginalData::Image::TitleUpdate15,"Handoff requires TU1.5");
    Cache cache(argv[1],std::filesystem::path(argv[1]).parent_path(),original_data);
    const auto cues=fixed_effect_sound_cues(cache,0xe70a0595u);
    check(cues.size()==1 && cues[0].sound==0xe70f059au && cues[0].gain==1 &&
        cues[0].elapsed==std::bit_cast<float>(0x3d088889u),"Actual fusion-coil sound event/timing changed");
    NativeEffectSounds sounds(cache);sounds.spawn(0xe70a0595u,0x10001,{1,2,3});unsigned played{};
    sounds.advance(0,[&](const EffectSoundCue &cue,std::uint32_t owner,Vec3 position){
      check(cue.sound==0xe70f059au && owner==0x10001 && position.x==1 && position.y==2 && position.z==3,
          "Actual destruction sound lost its retained event owner");++played;
    });
    check(played==0,"Fusion-coil flags1C incorrectly consumed a one-second initial interval");
    sounds.advance(tick_seconds,[&](const EffectSoundCue &cue,std::uint32_t owner,Vec3 position){
      check(cue.sound==0xe70f059au && owner==0x10001 && position.x==1 && position.y==2 && position.z==3,
          "Actual destruction sound lost its retained event owner");++played;
    });
    sounds.advance(2,[&](const auto&,auto,auto){++played;});
    check(played==1,"Actual destruction sound duplicated or never submitted");
    sounds.spawn(0xe70a0595u,0x20001,{4,5,6});
    sounds.retire_pending();sounds.retire_pending();
    sounds.advance(100,[&](const auto&,auto,auto){++played;});
    check(played==1,"Discarded future effect cue survived presentation retirement");
    sounds.spawn(0xe70a0595u,0x30001,{7,8,9});
    sounds.advance(2,[&](const EffectSoundCue &cue,std::uint32_t owner,Vec3 position){
      check(cue.sound==0xe70f059au&&owner==0x30001&&position.x==7&&position.y==8&&position.z==9,
        "Retiring pending cues changed the next authored sound or owner");++played;
    });
    check(played==2,"Presentation sound retirement lost subsequent authored cues");
    std::ifstream original(std::filesystem::path(__FILE__).parent_path()/"fixtures/sword_ready_sequence_original.tsv");
    check(bool(original),"Missing independent Sword ready fixture");
    SourceWeaponShaderState ready_shader{13,0,0};
    auto countdown=source_weapon_ready_begin(ready_shader,.7f,30);
    FixedEffectEventState fixed{0,.5f,false,false};unsigned starts{};
    for(std::string line;std::getline(original,line);) {
      if(line.empty() || line[0]=='#')continue;
      std::istringstream row(line);char kind;row>>kind;row>>std::hex;
      if(kind=='R') {
        std::uint32_t item,flags,power,ticks;row>>item>>flags>>power>>ticks;
        check(ready_shader.item_flags==item && ready_shader.weapon_flags==flags &&
            std::bit_cast<std::uint32_t>(ready_shader.power_fraction)==power &&
            std::uint16_t(countdown)==ticks,"Sword ready countdown differs from complete original1021D0");
        source_weapon_ready_tick(ready_shader,countdown);
      }else {
        std::uint32_t tick,elapsed,target,active,finished,begins;row>>tick>>elapsed>>target>>active>>finished>>begins;
        const auto before=starts;
        advance_fixed_effect_event(fixed,.5f,tick?tick_seconds:0,[&]{++starts;},[](float,float){});
        check(std::bit_cast<std::uint32_t>(fixed.elapsed)==elapsed &&
            std::bit_cast<std::uint32_t>(fixed.target)==target && fixed.active==bool(active) &&
            fixed.finished==bool(finished) && starts-before==begins,"Fixed activation event differs from original17AD20");
      }
    }
    const auto content=cache.load_content(0,true);
    const auto needler=std::find_if(content.weapons.begin(),content.weapons.end(),[](const auto &p){return p.second.name.ends_with("\\needler");});
    check(needler!=content.weapons.end(),"Actual Needler definition absent");
    const auto needler_firing=needler->second.firing_effects.at(0).effects[0];
    const auto needler_effect=cache.load_muzzle_effect(needler_firing);
    check(!needler_effect.systems.empty(),"Actual Needler firing effect lost its particle systems");
    // Compare complete deterministic event state and every emitted slice to
    //independent executions of the original17AD20/17AC00/179D10 bodies.
    std::ifstream sequence(std::filesystem::path(__FILE__).parent_path()/"fixtures/weapon_fixed_events_original.tsv");
    check(bool(sequence),"Missing independent weapon event fixture");
    FixedEffectSequenceState sequence_state;std::uint32_t previous_case=0xffffffffu;unsigned sequence_rows{},camera_rows{};
    std::vector<FixedEffectEventDefinition> sequence_events;
    for(std::string line;std::getline(sequence,line);) {
      if(line.empty() || line[0]=='#')continue;
      std::istringstream row(line);char kind;row>>kind>>std::hex;
      if(kind=='T') {
        std::uint32_t case_id,t,datum,dt,index,elapsed,target,active,finished,n;
        row>>case_id>>t>>datum>>dt>>index>>elapsed>>target>>active>>finished>>n;
        std::vector<unsigned> expected_begin(n);for(auto &v:expected_begin)row>>v;
        row>>n;std::vector<std::array<std::uint32_t,3>> expected_slices(n);
        for(auto &slice:expected_slices)row>>slice[0]>>slice[1]>>slice[2];
        if(previous_case!=case_id) {
          sequence_events=cache.load_muzzle_effect(datum).events;
          sequence_state={{0,sequence_events.front().delay,false,false},0};previous_case=case_id;
        }
        std::vector<unsigned> begins;std::vector<std::array<std::uint32_t,3>> slices;
        advance_fixed_effect_sequence(sequence_state,sequence_events,std::bit_cast<float>(dt),
            [&](unsigned event){begins.push_back(event);},[&](unsigned event,float before,float seconds){
              slices.push_back({event,std::bit_cast<std::uint32_t>(before),std::bit_cast<std::uint32_t>(seconds)});
            });
        check(sequence_state.event==index && sequence_state.clock.active==bool(active) &&
            sequence_state.clock.finished==bool(finished) && std::bit_cast<std::uint32_t>(sequence_state.clock.elapsed)==elapsed &&
            std::bit_cast<std::uint32_t>(sequence_state.clock.target)==target && begins==expected_begin && slices==expected_slices,
            "Native weapon event sequence differs from unchanged original instructions");++sequence_rows;
      }else if(kind=='C') {
        std::uint32_t event,users,mode,underwater,n;row>>event>>users>>mode>>underwater>>n;
        std::vector<unsigned> expected(n);for(auto &v:expected)row>>v;
        std::vector<unsigned> selected;
        // Literal Needler systems: four shared-camera muzzle systems in0;
        //paired first/third-person world-coordinate smoke systems in1.
        for(unsigned j=0;j<(event?2u:4u);++j)
          if(source_effect_system_admitted(0,event?j+1:3,underwater,users,mode==0))selected.push_back(j);
        check(selected==expected,"Needler camera admission differs from original17AA90");++camera_rows;
      }else throw FormatError("Invalid weapon event fixture row");
      check(bool(row),"Truncated independent weapon event fixture");
    }
    check(sequence_rows==372 && camera_rows==36,"Independent sequence/camera cases omitted");
    const auto &weapon=content.weapons.at(cache.slayer_starting_weapon(5));
    const auto effect=weapon.firing_effects.at(0).effects[0];
    // Real flags0x18 content exercises deferred color ownership, allocation
    // refusal and refresh. Source light/gameplay services are explicit model
    // owners here; this test does not claim a live world effect was submitted.
    const auto*lit_tag=cache.query_tag({.group=tag_groups::effect,
        .name="effects\\objects\\weapons\\rifle\\battle_rifle\\fire_bullet"});
    check(lit_tag&&(cache.load_muzzle_effect(lit_tag->datum).flags&0x18u),"Missing authored colored BR effect");
    {
      std::uint32_t lit_primary=0x78a8u,lit_auxiliary=0x12345678u;
      auto control_primary=lit_primary,control_auxiliary=lit_auxiliary;
      NativeMuzzleEffects lit(cache,SourceEffectRandom{lit_primary,lit_auxiliary});
      NativeMuzzleEffects explicit_colors(cache,SourceEffectRandom{control_primary,control_auxiliary});
      unsigned produced{};const SourceEffectColors expected{0x01234567u,0xfedcba98u};
      const WeaponEffectInput request{lit_tag->datum,0x420001u,0xffffffffu,0x3f800000u,0x3f800000u};
      const std::array initial_random{lit_primary,lit_auxiliary};
      const auto handle=lit.request_with_lighting(request,0,[&] {
        check(std::array{lit_primary,lit_auxiliary}==initial_random,"Color selection ran after event RNG");++produced;return expected;
      },{},true,true);
      const auto control=explicit_colors.request(request,0,expected,{},true,true);
      check(handle==control&&lit_primary==control_primary&&lit_auxiliary==control_auxiliary&&
          lit.lighting_colors(handle)&&lit.lighting_colors(handle)->a==expected.a&&lit.lighting_colors(handle)->b==expected.b&&produced==1,
          "Lazy colors changed packed words, allocation or event RNG");
      auto refresh=request;refresh.previous_handle=handle;
      check(lit.request_with_lighting(refresh,1,{}, {},true,true)==handle&&produced==1&&lit.lighting_colors(handle)->a==expected.a,
          "Refresh re-queried lighting or rewrote retained colors");
      check(!lit.lighting_colors(handle^0x10000u),"Color lookup admitted a stale full datum");
      NativeMuzzleEffects full(cache,0x12345678);unsigned full_queries{};
      for(unsigned i=0;i<256;++i)
        check(full.request_with_lighting(request,0,[&]{++full_queries;return expected;},{},true,true)!=0xffffffffu,
            "Declared effect capacity could not be filled");
      check(full.request_with_lighting(request,0,[]{throw FormatError("Full effect pool called color producer");return SourceEffectColors{};},{},true,true)==0xffffffffu&&full_queries==256,
          "Allocation NONE queried colors or fabricated an instance");
      NativeMuzzleEffects refused(cache,0x12345678);bool missing_owner{};
      try{refused.request_with_lighting(request,0,{}, {},true,true);}catch(const FormatError&){missing_owner=true;}
      check(missing_owner,"Missing color owner was admitted");
      for(unsigned i=0;i<256;++i)
        check(refused.request_with_lighting(request,0,[&]{return expected;},{},true,true)!=0xffffffffu,
            "Failed color production leaked an effect slot");
      NativeMuzzleEffects uncolored(cache,0x12345678);
      check(!(cache.load_muzzle_effect(effect).flags&0x18u),"SMG control unexpectedly requires lighting");
      check(uncolored.request_with_lighting({effect,0x420002u,0xffffffffu,0x3f800000u,0x3f800000u},0,
          []()->SourceEffectColors{throw FormatError("Uncolored effect called lighting producer");})!=0xffffffffu,
          "Uncolored creator did not retain its original default colors");
    }
    NativeMuzzleEffects owner(cache,0x12345678);
    std::uint32_t primary=0x78a8,auxiliary=0x12345678;
    NativeMuzzleEffects shared_owner(cache,SourceEffectRandom{primary,auxiliary});
    const auto model=cache.load_model(weapon.first_person_model,false);
    const auto nodes=pose_model_nodes_world(model,Transform{},nullptr,0);
    const auto markers=pose_model_markers(source_model_markers(cache.load_source_tag_metadata(weapon.first_person_model),
        owner.marker_name(effect)),nodes);
    check(markers.size()==1,"Actual stock muzzle marker was not resolved");
    MuzzleEffectView view{};view.forward={1,0,0};view.up={0,0,1};view.width=640;view.height=480;
    view.orientation={1,0,0,0,1,0,0,0,1};
    std::uint32_t tick{},previous=0xffffffff;
    // More replaced weapon lifetimes than every original pool's capacity.
    // A flash that looks correct once must still release all its owners.
    for(unsigned shot=0;shot<600;++shot) {
      owner.advance(tick,tick_seconds);
      const auto handle=owner.request({effect,0x10000u+shot,previous,0x3f800000,0x3f800000},tick);
      check(handle!=0xffffffff,"Retired muzzle owners exhausted their original pools");
      const auto emitted_sounds=owner.take_sounds();
      check(emitted_sounds.size()==1 && emitted_sounds[0].owner==0x10000u+shot &&
          emitted_sounds[0].cue.sound==weapon.sound && emitted_sounds[0].cue.gain==1,
          "SMG normal effect lost its one authored sound part");
      owner.pose(0x10000u+shot,[&](auto){return markers[0].world;},view,tick,tick_seconds);
      const auto draws=owner.draw(0x10000u+shot,markers[0].world,view,tick,0,tick_seconds);
      check(!draws.empty() && owner.particle_count()>0,"Actual muzzle event failed to birth particles");
      if(shot==0) {
        // No active owner, Cache, collision closure or caller view survives
        // the acquisition. The packet alone retains the resident material.
        std::weak_ptr<const ParticleMaterial> pinned;
        {
          std::vector<ParticleDraw> direct;
          auto input=[&] {
            Cache transient(argv[1],std::filesystem::path(argv[1]).parent_path(),original_data);
            NativeMuzzleEffects local(transient,0x12345678);
            auto camera=view;camera.camera[1]={1,2,3,4};camera.fog[0]={.5f,.25f,.125f,1};
            local.advance(tick,tick_seconds);
            local.request({effect,0x10000u,previous,0x3f800000,0x3f800000},tick);
            local.pose(0x10000u,[&](auto){return markers[0].world;},camera,tick,tick_seconds);
            direct=local.draw(0x10000u,camera,tick,.5f,tick_seconds);
            check(!direct.empty(),"No authored muzzle particles available to publish");
            pinned=direct.front().material;
            return local.acquire_presentation(0x10000u,camera,tick,.5f,tick_seconds);
          }();
          equal_particles(direct,input.draw());
          direct.clear();
          const auto replay=input.draw();
          check(!replay.empty() && !pinned.expired() && replay.front().material==pinned.lock(),
              "Published particle lost its authored material after owner teardown");
        }
        check(pinned.expired(),"Released muzzle presentation retained an obsolete material");
        shared_owner.advance(tick,tick_seconds);
        shared_owner.request({effect,0x10000u+shot,previous,0x3f800000,0x3f800000},tick);
        shared_owner.pose(0x10000u+shot,[&](auto){return markers[0].world;},view,tick,tick_seconds);
        const auto borrowed=shared_owner.draw(0x10000u+shot,markers[0].world,view,tick,0,tick_seconds);
        check(borrowed.size()==draws.size() && auxiliary!=0x12345678 && primary==0x78a8,
            "Muzzle birth did not retain its shared auxiliary stream");
        for(std::size_t i=0;i<draws.size();++i)
          check(borrowed[i].vertex.attributes==draws[i].vertex.attributes &&
              borrowed[i].vertex.constants==draws[i].vertex.constants,
              "Borrowed muzzle stream changed the authored particle birth");
        auto obsolete=std::make_shared<int>(0);std::weak_ptr<int> retired=obsolete;
        shared_owner.collision_query([obsolete](auto,auto,auto)->std::optional<ParticleCollisionHit>{return {};});
        const auto cut=shared_owner.checkpoint();const auto random=cut.random();
        shared_owner.collision_query({});obsolete.reset();
        check(retired.expired(),"Muzzle checkpoint retained a predecessor collision closure");
        check(cut.tick()==tick,"Muzzle checkpoint lost its completed tick");
        for(unsigned cycle=0;cycle<2;++cycle) {
          const auto future_weapon=0x90000u+cycle;
          for(unsigned n=1;n<=4;++n)shared_owner.advance(tick+n,tick_seconds);
          shared_owner.request({effect,future_weapon,0xffffffffu,0x3f800000,0x3f800000},tick+4);
          shared_owner.pose(future_weapon,[&](auto){return markers[0].world;},view,tick+4,tick_seconds);
          check(!shared_owner.draw(future_weapon,view,tick+4,0,tick_seconds).empty(),"Missing discarded-future muzzle control");
          const std::array future_random{primary,auxiliary};
          bool refused=false;try{(void)owner.prepare_restore(cut,{primary,auxiliary},{});}catch(const FormatError&){refused=true;}
          check(refused,"Foreign muzzle checkpoint was admitted");
          refused=false;try{(void)shared_owner.prepare_restore(cut,{primary,primary},{});}catch(const FormatError&){refused=true;}
          check(refused && primary==future_random[0] && auxiliary==future_random[1],"Changed muzzle RNG aliasing was admitted or wrote live words");
          {
            auto prepared=shared_owner.prepare_restore(cut,{primary,auxiliary},{});
            check(primary==future_random[0] && auxiliary==future_random[1],"Muzzle preparation wrote shared RNG");
            check(!owner.commit_restore(std::move(prepared)),"Foreign muzzle restore token was published");
            check(shared_owner.commit_restore(std::move(prepared)) && !shared_owner.commit_restore(std::move(prepared)),
                "Muzzle restoration lost or reused its publication token");
            check(primary==future_random[0] && auxiliary==future_random[1],"Muzzle commit wrote shared RNG");
          } // Destroy the discarded Impl before using its independent copied graph.
          check(cut.random()==random,"Muzzle checkpoint borrowed the changing live RNG words");
          primary=random[0];auxiliary=random[1];
          check(shared_owner.draw(future_weapon,view,tick,0,tick_seconds).empty(),"Discarded muzzle lifetime survived restore");
          const auto restored=shared_owner.draw(0x10000u+shot,view,tick,0,tick_seconds);
          check(restored.size()==draws.size() && shared_owner.particle_count()==owner.particle_count() &&
              shared_owner.location_count()==owner.location_count(),"Active muzzle allocations were cleared during restore");
          for(unsigned i=0;i<restored.size();++i)check(restored[i].vertex.attributes==draws[i].vertex.attributes &&
              restored[i].vertex.constants==draws[i].vertex.constants && restored[i].material==borrowed[i].material,
              "Restored muzzle differs from untouched control or replaced resident materials");
        }
        const auto retained_sounds=shared_owner.take_sounds();
        check(retained_sounds.size()==1 && retained_sounds[0].cue.sound==weapon.sound && shared_owner.take_sounds().empty(),
            "Muzzle restoration lost or replayed its unsubmitted accepted sound");
        for(unsigned n=0;n<12;++n) {
          owner.advance(++tick,tick_seconds);shared_owner.advance(tick,tick_seconds);
          if(n==2) {
            const WeaponEffectInput next{effect,0xa0000u,0xffffffffu,0x3f800000,0x3f800000};
            check(owner.request(next,tick)==shared_owner.request(next,tick),"Restored muzzle lost its next allocation generation");
            owner.pose(next.weapon,[&](auto){return markers[0].world;},view,tick,tick_seconds);
            shared_owner.pose(next.weapon,[&](auto){return markers[0].world;},view,tick,tick_seconds);
          }
          for(const auto weapon_id:{0x10000u+shot,0xa0000u}) {
            const auto expected=owner.draw(weapon_id,view,tick,.5f,tick_seconds);
            const auto resumed=shared_owner.draw(weapon_id,view,tick,.5f,tick_seconds);
            check(expected.size()==resumed.size() && owner.particle_count()==shared_owner.particle_count(),
                "Restored muzzle continuation lost particle retirement");
            for(unsigned i=0;i<expected.size();++i)check(expected[i].vertex.attributes==resumed[i].vertex.attributes &&
                expected[i].vertex.constants==resumed[i].vertex.constants,"Muzzle continuation differs from untouched control");
          }
          const auto expected_sounds=owner.take_sounds(),resumed_sounds=shared_owner.take_sounds();
          check(expected_sounds.size()==resumed_sounds.size(),"Restored muzzle continuation lost sound requests");
          for(unsigned i=0;i<expected_sounds.size();++i)check(expected_sounds[i].cue.sound==resumed_sounds[i].cue.sound &&
              expected_sounds[i].owner==resumed_sounds[i].owner,"Restored muzzle changed its next sound owner");
        }
        std::cout<<"PASS two staged active-muzzle restores, 12 continuation ticks, frozen RNG, pending sound and collision-closure retirement\n";
      }
      // Bound only the regression's wait; each particle's authored lifetime,
      // rather than this bound, controls the production removal decision.
      unsigned elapsed{};
      do {owner.advance(++tick,tick_seconds);++elapsed;}while(owner.particle_count() && elapsed<300);
      check(!owner.particle_count(),"Actual muzzle particles did not expire");
      previous=handle; // Exercises validation of a now stale full handle.
    }
    // Drawing is optional: a switched weapon or occluded view must still
    // emit and release every native owner on the simulation clock.
    NativeMuzzleEffects unseen(cache,0x12345678);
    unsigned unseen_tick{};
    for(unsigned shot=0;shot<600;++shot) {
      const auto handle=unseen.request({effect,0x50000u+shot,0xffffffffu,0x3f800000,0x3f800000},unseen_tick);
      check(handle!=0xffffffffu,"Undrawn effects leaked their original effect pool");
      unseen.pose(0x50000u+shot,[&](auto){return markers[0].world;},view,unseen_tick,tick_seconds);
      for(unsigned n=0;n<90;++n)unseen.advance(++unseen_tick,tick_seconds);
      check(!unseen.particle_count(),"Undrawn effects retained expired particles");
    }
    check(needler_effect.events.size()==2 && needler_effect.systems.size()==5,
        "Needler omitted its original shared-camera muzzle or FP smoke system");
    NativeMuzzleEffects firing(cache,0x12345678);
    const auto needler_model=cache.load_model(needler->second.first_person_model,false);
    const auto needler_nodes=pose_model_nodes_world(needler_model,Transform{},nullptr,0);
    const auto needler_marker=[&](std::uint32_t name) {
      const auto selected=pose_model_markers(source_model_markers(cache.load_source_tag_metadata(needler->second.first_person_model),name),needler_nodes);
      check(selected.size()==1,"Needler firing marker has no actual singleton pose");return selected[0].world;
    };
    std::set<std::uint32_t> expected_bitmaps,observed_bitmaps;
    for(const auto &system:needler_effect.systems)for(const auto &bitmap:system.material->bitmaps)if(bitmap)expected_bitmaps.insert(bitmap->datum);
    unsigned firing_sounds{},firing_draws{};std::uint32_t firing_previous=0xffffffffu;
    //Repeated live refreshes exercise the real multi-event owner with old
    //particles retained; subsequent detached lifetimes exceed all pools.
    unsigned firing_tick{};
    for(unsigned shot=0;shot<600;++shot) {
      firing.advance(firing_tick,tick_seconds);
      const auto handle=firing.request({needler_firing,0x40000u+(shot<30?0:shot),shot<30?firing_previous:0xffffffffu,0,0},firing_tick);
      check(handle!=0xffffffffu,"Needler firing owners leaked their source pools");firing_previous=handle;
      const auto owner=0x40000u+(shot<30?0:shot);
      const unsigned wait=shot<29?4:80;
      for(unsigned n=0;n<wait;++n) {
        firing.pose(owner,needler_marker,view,firing_tick,tick_seconds);
        firing.advance(firing_tick,tick_seconds);
        for(const auto &sound:firing.take_sounds()) {
          check(sound.owner==owner && sound.cue.sound==needler->second.sound && sound.cue.gain==1,
              "Needler firing sound lost its authored identity, gain or owner");++firing_sounds;
        }
        const auto particles=firing.draw(owner,needler_marker,view,firing_tick,0,tick_seconds);
        firing_draws+=unsigned(particles.size());
        for(const auto &draw:particles)for(const auto &bitmap:draw.material->bitmaps)if(bitmap)observed_bitmaps.insert(bitmap->datum);
        ++firing_tick;
      }
    }
    check(firing_sounds==600 && firing_draws>600 && !firing.particle_count() && observed_bitmaps==expected_bitmaps,
        "Needler firing lost sound, authored textures, smoke, emission or retirement");
    std::cout<<"Needler firing: "<<firing_draws<<" particle draws, "<<firing_sounds
        <<" sounds, "<<observed_bitmaps.size()<<" exact authored bitmap identities; "
        <<sequence_rows<<" event states and "<<camera_rows<<" camera controls match original\n";
    const auto magnum=std::find_if(content.weapons.begin(),content.weapons.end(),[](const auto &p){return p.second.name.ends_with("\\magnum");});
    check(magnum!=content.weapons.end(),"Original Magnum is absent");
    NativeMuzzleEffects magnum_effects(cache,0x12345678);
    const auto magnum_model=cache.load_model(magnum->second.first_person_model,false);
    const auto magnum_nodes=pose_model_nodes_world(magnum_model,Transform{},nullptr,0);
    unsigned missing_groups{};
    const NativeMuzzleEffects::Markers magnum_markers=[&](std::uint32_t name) {
      const auto markers=pose_model_markers(source_model_markers(cache.load_source_tag_metadata(magnum->second.first_person_model),name),magnum_nodes);
      if(markers.empty())++missing_groups;
      std::vector<Transform> result;for(const auto &marker:markers)result.push_back(marker.world);return result;
    };
    const auto magnum_firing=magnum->second.firing_effects.at(0).effects[0];
    magnum_effects.request({magnum_firing,0x70000,null_datum,0x3f800000,0},0,SourceEffectColors{});
    magnum_effects.pose(0x70000,magnum_markers,view,0,tick_seconds);
    check(missing_groups && !magnum_effects.draw(0x70000,view,0,0,tick_seconds).empty(),
        "An absent optional Magnum marker discarded its actual other particle systems");
    const auto sword=std::find_if(content.weapons.begin(),content.weapons.end(),[](const auto &p){return p.second.name.ends_with("\\energy_blade");});
    check(sword!=content.weapons.end() && sword->second.ready_seconds==.7f && sword->second.ready_effect==0xe2fb0186u,
        "Sword ready authored fields changed");
    NativeMuzzleEffects activation(cache,0x12345678);
    const auto sword_model=cache.load_model(sword->second.first_person_model,false);
    const auto sword_nodes=pose_model_nodes_world(sword_model,Transform{},nullptr,0);
    const auto placement=[&](std::uint32_t name) {
      const auto selected=pose_model_markers(source_model_markers(cache.load_source_tag_metadata(sword->second.first_person_model),name),sword_nodes);
      check(selected.size()==1,"Sword activation marker does not resolve to one authored pose");
      return selected[0].world;
    };
    activation.advance(0,tick_seconds);activation.request({sword->second.ready_effect,0x30000,0xffffffffu,0,0},0);
    unsigned activation_sounds{},activation_draws{};
    for(unsigned t=0;t<120;++t) {
      activation.pose(0x30000,placement,view,t,tick_seconds);
      activation.advance(t,tick_seconds);
      for(const auto &sound:activation.take_sounds()) {
        check(t==15 && sound.owner==0x30000 && sound.cue.sound==0xe2fc0187u && sound.cue.gain==1,
            "Authored Sword ready sound duplicated or changed timing/owner");++activation_sounds;
      }
      const auto draws=activation.draw(0x30000,placement,view,t,0,tick_seconds);
      if(t<15)check(draws.empty(),"Sword activation emitted before its authored delay");
      if(!activation_draws && !draws.empty())std::cout<<"First standalone Sword particles: tick="<<t<<'\n';
      activation_draws+=unsigned(draws.size());
    }
    check(activation_sounds==1 && activation_draws>0 && activation.particle_count()==0,
        "Sword activation lost sound, particles or retirement");
    const auto *blade=cache.query_tag({.group=tag_groups::effect,
        .name="effects\\objects\\weapons\\melee\\energy_blade\\blade_on"});
    check(blade,"Original persistent blade attachment is absent");
    const auto weapon_tag=cache.load_source_tag_metadata(sword->first);
    const Bytes weapon_root(weapon_tag.bytes_at(weapon_tag.source_address(),0x9c));
    const Bytes attachment(weapon_tag.bytes_at(weapon_root.u32(0x98),0x18));
    check(weapon_root.u32(0x94)>0 && attachment.u32(4)==blade->datum &&
        cache.string_id(attachment.u32(8))=="glow_1","Sword lost the authored blade_on attachment");
    const auto blade_alias=attachment.u32(8);
    const NativeMuzzleEffects::Markers blade_placement=[&](std::uint32_t name) {
      const auto selected=pose_model_markers(source_model_markers(cache.load_source_tag_metadata(sword->second.first_person_model),name),sword_nodes);
      check(!selected.empty(),"Blade location has no actual authored marker bank");
      std::vector<Transform> result;for(const auto &marker:selected)result.push_back(marker.world);return result;
    };
    NativeMuzzleEffects attached(cache,0x12345678);std::uint32_t retained=null_datum;
    unsigned blade_draws{};std::size_t blade_locations{};
    for(unsigned t=0;t<600;++t) {
      const auto handle=attached.attachment(blade->datum,0x60000,t,{1,1},true,blade_alias);
      check(handle!=null_datum && (retained==null_datum || handle==retained),"Blade attachment lost its retained lifetime");
      retained=handle;attached.pose(0x60000,blade_placement,view,t,tick_seconds);
      attached.advance(t,tick_seconds);
      const auto draws=attached.draw(0x60000,placement,view,t,0,tick_seconds);
      blade_draws+=unsigned(draws.size());blade_locations=std::max(blade_locations,attached.location_count());
      const auto second=attached.draw(0x60000,placement,view,t,0,tick_seconds);
      check(second.size()==draws.size(),"Drawing another view changed the blade population");
    }
    std::cout<<"Blade locations with weapon attachment marker: "<<blade_locations<<'\n';
    check(blade_locations==17,"Blade attachment omitted authored glow/flare marker locations");
    check(blade_draws>600 && attached.particle_count()>0,"Blade attachment stopped at its first event");
    for(unsigned t=600;t<900;++t) {
      attached.attachment(blade->datum,0x60000,t,{0,1},false,blade_alias);
      attached.pose(0x60000,blade_placement,view,t,tick_seconds);attached.advance(t,tick_seconds);
    }
    check(!attached.particle_count(),"Disabled source blade function continued emission");
    check(attached.attachment(blade->datum,0x60000,900,{1,1},true,blade_alias)==retained,
        "Blade reactivation allocated a second attachment owner");
    for(unsigned t=900;t<930;++t) {
      attached.pose(0x60000,blade_placement,view,t,tick_seconds);attached.advance(t,tick_seconds);
    }
    check(attached.particle_count()>0,"Blade function did not restart the original event");
    const auto random_before=attached.checkpoint().random();
    Transform camera{},moved{};moved.position.z=.25f;
    const std::array poses{
        FirstPersonParticlePose::sample(0x70000,blade->datum,camera,camera,camera),
        FirstPersonParticlePose::sample(0x60000,blade->datum,camera,camera,moved)};
    const auto stationary=attached.draw(0x60000,view,929,.5f,tick_seconds);
    const auto shifted=attached.draw(0x60000,view,929,.5f,tick_seconds,poses);
    check(!stationary.empty() && shifted.size()==stationary.size() &&
        !std::equal(stationary.begin(),stationary.end(),shifted.begin(),
            [](const auto& a,const auto& b){return a.vertex.attributes==b.vertex.attributes;}),
        "The authored local emitter did not exercise first-person pose correction");
    auto active=attached.acquire_presentation(0x60000,view,929,.5f,tick_seconds);
    check(attached.acquire_presentation(0x70000,view,929,.5f,tick_seconds).draw(poses).empty(),
        "A different salt claimed an existing emitter chain");
    check(attached.checkpoint().random()==random_before,"Presentation acquisition advanced effect RNG");
    attached.retire_attachments_except({});
    const auto detached=attached.acquire_presentation(0x60000,view,929,.5f,tick_seconds);
    equal_particles(stationary,attached.draw(0x60000,view,929,.5f,tick_seconds,poses));
    auto display=std::async(std::launch::async,[&,packet=std::move(active)] {
      for(unsigned n=0;n<4;++n) {
        equal_particles(shifted,packet.draw(poses));
        equal_particles(stationary,packet.draw());
        equal_particles(stationary,detached.draw(poses));
      }
    });
    for(unsigned t=930;t<1230;++t)attached.advance(t,tick_seconds);
    display.get();
    equal_particles(stationary,detached.draw(poses));
    std::cout<<"PASS independent muzzle publication, retained material, repeated poses and detached owner retirement\n";
    check(!attached.particle_count(),"Retired blade attachment retained expired particles");
    std::cout<<"Persistent blade: "<<blade_draws<<" draws across 600 ticks, retained handle and complete retirement\n";
    const auto *charge=cache.query_tag({.group=tag_groups::effect,
        .name="effects\\objects\\weapons\\pistol\\plasma_pistol\\charging_bolt"});
    check(charge,"Original charging attachment is absent");
    constexpr std::uint32_t charging_marker=0x110000dcu;
    const NativeMuzzleEffects::Markers alias_only=[&](std::uint32_t name) {
      check(name==charging_marker,"Attachment ignored its authored marker alias");
      return std::vector<Transform>{Transform{}};
    };
    NativeMuzzleEffects charging(cache,0x12345678);unsigned charging_draws{};
    for(unsigned t=0;t<360;++t) {
      charging.attachment(charge->datum,0x70000,t,{t<40?1.f:0.f,1.f},t<40,charging_marker,true);
      charging.pose(0x70000,alias_only,view,t,tick_seconds);charging.advance(t,tick_seconds);
      charging_draws+=charging.draw(0x70000,view,t,0,tick_seconds).size();
    }
    check(charging_draws>0 && !charging.particle_count(),
        "Aliased charging attachment lost births or continued after function stop");
    const auto *mortar=cache.query_tag({.group=tag_groups::effect,
        .name="effects\\objects\\vehicles\\wraith\\turrets\\mortar\\wraith_fire"});
    check(mortar,"Original Wraith firing graph is absent");
    const auto mortar_effect=cache.load_muzzle_effect(mortar->datum);
    check(mortar_effect.acceleration_parts && mortar_effect.events.size()==4 && !mortar_effect.systems.empty(),
        "Wraith acceleration admission discarded its authored particle event bank");
    NativeMuzzleEffects mortar_particles(cache,0x12345678);bool refused_unowned{};
    try {mortar_particles.request({mortar->datum,0x80000,0xffffffffu,0,0},0,{}, {},true,false);}
    catch(const FormatError &){refused_unowned=true;}
    check(refused_unowned,"Wraith particles admitted acceleration without its gameplay owner");
    check(mortar_particles.request({mortar->datum,0x80000,0xffffffffu,0,0},0,{}, {},true,true)!=0xffffffffu,
        "Original-owned Wraith firing graph lost its particle presenter");
    std::cout<<"PASS 600 actual SMG births/expiry, original Sword countdown/event timeline, "
        <<activation_draws<<" Sword particle draws and one delayed ready sound\n";
  }catch(const std::exception &error){std::cerr<<error.what()<<'\n';return 1;}
}
