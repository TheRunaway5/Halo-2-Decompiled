#include "halo2/native_vista_announcer.hpp"
#include "halo2/cache.hpp"
#include "halo2/source_announcer_events_tu15.hpp"
#include <algorithm>
#include <chrono>
#include <nlohmann/json.hpp>
#include <cmath>
#include <cstdlib>
#include <exception>
#include <iostream>
#include <new>
#include <set>
#include <thread>
#include <tuple>
#ifdef _MSC_VER
#include <malloc.h>
#endif

namespace {
thread_local bool watch_publication=false;
thread_local std::size_t allocations=0,releases=0;
void* allocate(std::size_t size){
  if(watch_publication)++allocations;
  if(auto* pointer=std::malloc(size?size:1))return pointer;throw std::bad_alloc();
}
void release(void* pointer)noexcept {
  if(pointer && watch_publication)++releases;std::free(pointer);
}
}
void* operator new(std::size_t size){return allocate(size);}
void* operator new[](std::size_t size){return allocate(size);}
void operator delete(void* pointer)noexcept{release(pointer);}
void operator delete[](void* pointer)noexcept{release(pointer);}
void operator delete(void* pointer,std::size_t)noexcept{release(pointer);}
void operator delete[](void* pointer,std::size_t)noexcept{release(pointer);}
void* operator new(std::size_t size,std::align_val_t align){
  if(watch_publication)++allocations;const auto alignment=std::size_t(align);
  if(size>std::size_t(-1)-(alignment-1))throw std::bad_alloc();
#ifdef _MSC_VER
  if(auto* pointer=_aligned_malloc(size?size:1,alignment))return pointer;
#else
  if(auto* pointer=std::aligned_alloc(alignment,((size?size:1)+alignment-1)/alignment*alignment))return pointer;
#endif
  throw std::bad_alloc();
}
void* operator new[](std::size_t size,std::align_val_t align){return ::operator new(size,align);}
namespace {
void release_aligned(void* pointer)noexcept {
#ifdef _MSC_VER
  if(pointer && watch_publication)++releases;_aligned_free(pointer);
#else
  release(pointer);
#endif
}
}
void operator delete(void* pointer,std::align_val_t)noexcept{release_aligned(pointer);}
void operator delete[](void* pointer,std::align_val_t)noexcept{release_aligned(pointer);}
void operator delete(void* pointer,std::size_t,std::align_val_t)noexcept{release_aligned(pointer);}
void operator delete[](void* pointer,std::size_t,std::align_val_t)noexcept{release_aligned(pointer);}

namespace {
using namespace halo2;
using Announcer=NativeVistaAnnouncer;
const std::array<float,sound_class_count> gains{};
const VistaAnnouncerLocalPlayer local{0x12340000u,9,0,0};
void need(bool condition,const char* message){if(!condition)throw FormatError(message);}
template<class F>void rejects(F&& call,const char* message){
  bool rejected=false;try{call();}catch(const std::exception&){rejected=true;}need(rejected,message);
}
template<class F>void worker(F&& call){
  std::exception_ptr failure;std::thread thread([&]{try{call();}catch(...){failure=std::current_exception();}});
  thread.join();if(failure)std::rethrow_exception(failure);
}
bool same(const SdlSoundCompletion& a,const SdlSoundCompletion& b){
  return std::tie(a.voice,a.channel_context,a.packet_context,a.submission,a.status,a.pcm_frames)==
      std::tie(b.voice,b.channel_context,b.packet_context,b.submission,b.status,b.pcm_frames);
}
void equal(const NativeVistaAnnouncerSnapshot& a,const NativeVistaAnnouncerSnapshot& b){
  need(a.source.queue==b.source.queue && a.source.recent==b.source.recent &&
      a.game_over_published==b.game_over_published && a.pending_start_boundary==b.pending_start_boundary &&
      a.muted==b.muted && a.next_token==b.next_token && a.published_byte==b.published_byte,
      "Announcer restored incomplete source values, cursor or publication flags");
  need(a.voices.size()==b.voices.size() && a.completions.size()==b.completions.size(),
      "Announcer restored a different voice/report census");
  for(std::size_t i=0;i<a.voices.size();++i)
    need(a.voices[i].queue_token==b.voices[i].queue_token && a.voices[i].native_voice==b.voices[i].native_voice,
        "Announcer changed its queue-token/native-voice mapping");
  for(std::size_t i=0;i<a.completions.size();++i)
    need(a.completions[i].queue_token==b.completions[i].queue_token &&
        same(a.completions[i].packet,b.completions[i].packet),"Announcer changed historical completion reports");
}
double peak(std::span<const float> pcm){
  double result=0;for(const auto sample:pcm){need(std::isfinite(sample),"MCC announcer emitted nonfinite PCM");
    result=std::max(result,std::abs(double(sample)));}return result;
}
void drain_sentinel(Announcer& owner){
  for(unsigned i=0;i<62;++i)owner.pre_world_tick();
  need(owner.snapshot().source.queue.count==0,"Actual source sentinel did not retire by native ticks");
}
void activation(Announcer& owner,std::uint32_t tick){
  auto event=vista_announcer_event_construct(2,0);event.words[2]=local.datum;
  const auto selected=owner.publish_player_activation(event,1,false,tick,{&local,1});
  need(selected.size()==1 && selected[0].announcer && selected[0].requested &&
      selected[0].sound!=vista_announcer_none,"Genuine MCC activation did not queue its authored start cue");
}
void start_activation(Announcer& owner,std::uint32_t tick){
  activation(owner,tick);
  for(unsigned i=0;i<256 && owner.snapshot().voices.empty();++i)owner.pre_world_tick();
  need(owner.snapshot().voices.size()==1,"Actual authored start delay did not reach genuine playback");
}
void end(Announcer& owner,std::uint32_t tick){
  const auto selected=owner.post_world_tick(true,1,true,tick,{&local,1});
  need(selected.size()==1 && selected[0].announcer && selected[0].requested &&
      selected[0].sound!=vista_announcer_none,"Genuine MCC end event did not queue its authored cue");
}
struct Trace {
  std::vector<float> pcm;
  std::vector<NativeVistaAnnouncerSnapshot> states;
};
Trace finish(Announcer& owner){
  Trace trace;
  for(unsigned i=0;i<512;++i){
    auto pcm=owner.render_manual(4096);trace.pcm.insert(trace.pcm.end(),pcm.begin(),pcm.end());
    owner.audio_update(1,gains);owner.pre_world_tick();trace.states.push_back(owner.snapshot());
    const auto& state=trace.states.back();
    if(state.voices.empty() && !state.source.queue.count)return trace;
  }
  throw FormatError("Actual MCC announcer cues did not finish in bounded source/PCM trace");
}
void equal(const Trace& a,const Trace& b){
  need(a.pcm==b.pcm && a.states.size()==b.states.size(),"Restored MCC announcer PCM suffix or native-tick timing differs");
  for(std::size_t i=0;i<a.states.size();++i)equal(a.states[i],b.states[i]);
}
void source_responses(NativeVistaAnnouncerConfiguration config,const std::shared_ptr<const Cache>& cache){
  // Gameplay already has an open mixer when the source announcer opens.
  // Keep both SDL devices alive and service the announcer as the runtime does.
  MultiplayerAudio world(cache,config.native_secondary_seed,config.platform);
  std::vector<MultiplayerAudioSubmission> submissions;
  config.source_tu15=true;
  config.selected_cache_path=cache->path();
  config.audio_observer=[&](const auto& entry){submissions.push_back(entry);};
  auto owner=Announcer::open(config);
  owner->audio_update(1,gains);
  constexpr unsigned slot=3;
  const std::array<unsigned,1> views{slot};
  const auto event=[](unsigned type,unsigned subtype,std::uint32_t tick){
    const auto raw=vista_announcer_event_construct(type,subtype);
    SourceMultiplayerEventTu15 input;
    input.words=raw.words;input.data=raw.data;input.tick=tick;input.mode=1;
    input.players[slot]={0x12340000u|slot,1,0};
    return input;
  };
  std::set<std::uint32_t> heard;
  unsigned spoken{},effects{},silent{};
  const auto verify=[&](std::uint32_t sound,bool queued){
    const auto* tag=cache->find_tag(TagHandle{sound},TagGroup{"snd!"});
    need(tag && plays_in_classic_audio(*cache,sound),"Response did not resolve to a Classic sound");
    const auto trace=finish(*owner);
    const auto state=owner->snapshot();
    need(submissions.size()==1 && submissions.front().sound==sound && submissions.front().frames &&
         !submissions.front().position && state.completions.size()==heard.size()+1 &&
         state.completions.back().packet.voice==submissions.front().voice &&
         state.completions.back().packet.status==SdlSoundCompletionStatus::Success &&
         state.completions.back().packet.pcm_frames && peak(trace.pcm)>0,
         "Source announcement did not play and retire exactly once");
    need(heard.insert(sound).second,"Repeated source announcement in sound inventory");
    if(queued)++spoken;else ++effects;
    submissions.clear();
  };
  auto start=event(2,0,0);
  start.words[2]=start.players[slot].datum;
  need(owner->publish_source_event(start,std::array<unsigned,1>{0}).empty(),
       "Another player's targeted start was audible");
  const auto selected=owner->publish_source_event(start,views);
  need(selected.size()==1 && selected.front().announcer && selected.front().requested &&
       !selected.front().delay_ticks && owner->snapshot().source.queue.count==2,
       "Source activation did not queue behind the initial delay");
  const auto slayer=selected.front().sound;
  const auto* tag=cache->find_tag(TagHandle{slayer},TagGroup{"snd!"});
  need(tag && tag->name==R"(sound\dialog\multiplayer\games\names\slayer)","Incorrect Slayer activation line");
  start.players[0]={0x45670000u,1,1};
  start.words[2]=start.players[0].datum;
  const auto split=owner->publish_source_event(start,std::array<unsigned,2>{slot,0});
  need(split.size()==1 && split.front().sound==slayer && !split.front().requested &&
       owner->snapshot().source.queue.count==2,"Second split-screen activation duplicated the mode line");
  // TU1.5 248390 starts with a 60-tick empty slot. 2482F0 decrements
  // through -1, shifts on tick 62 and submits the first line on tick 63.
  for(unsigned i=0;i<62;++i)owner->pre_world_tick();
  need(submissions.empty() && owner->snapshot().source.queue.count==1,"Start line played too early");
  owner->pre_world_tick();
  need(submissions.size()==1,"Start line missed the first eligible tick");
  verify(slayer,true);

  // Drive a matching local recipient through each distinct authored English
  // cue, covering the other mode names, medals, leads, notices and beeps.
  const auto responses=load_source_announcer_responses_tu15(*cache);
  std::uint32_t tick=300;
  for(unsigned type=0;type<responses.banks.size();++type){
    for(const auto& definition:responses.banks[type].definitions){
      const Bytes row(definition);
      const auto sound=row.u32(0x48);
      if(sound==vista_announcer_none || heard.contains(sound))continue;
      // Use the actual terminal event for game_over instead of its two aliases.
      if(type==0 && (row.u16(4)==3 || row.u16(4)==4))continue;
      auto input=event(type,row.u16(4),tick);tick+=300;
      input.game_over=type==0 && input.words[1]==19;
      const auto audience=row.u16(6);
      if(audience<4)input.words[3+audience]=audience%2?0:input.players[slot].datum;
      const auto choice=owner->publish_source_event(input,views);
      const bool queued=row.u16(0x40)&1u;
      if(type==0 && (input.words[1]==12 || input.words[1]==24)){
        // The secondary message has -64 dB gain with zero variance on
        // Xbox and MCC. It must stay quiet even when its tag resolves.
        const auto* notice=cache->find_tag(TagHandle{sound},TagGroup{"snd!"});
        need(notice && notice->name==R"(sound\game_sfx\multiplayer\secondary_message)" &&
             choice.size()==1 && choice.front().sound==sound && !choice.front().requested &&
             submissions.empty() && owner->snapshot().voices.empty() && !owner->snapshot().source.queue.count,
             "Silent secondary message unexpectedly played");
        ++silent;continue;
      }
      if(choice.size()!=1 || choice.front().sound!=sound || !choice.front().requested ||
         choice.front().announcer!=queued){
        std::cerr<<"Source event "<<type<<"/"<<input.words[1]<<" audience "<<audience
                 <<" expected "<<std::hex<<sound<<std::dec<<" queued "<<queued<<" choices "<<choice.size();
        for(const auto& item:choice)std::cerr<<" sound "<<std::hex<<item.sound<<std::dec
          <<" queued "<<item.announcer<<" requested "<<item.requested;
        std::cerr<<'\n';
        throw FormatError("Source response failed to select its authored cue");
      }
      if(queued){
        const unsigned delay=type==10 && input.words[1]==6 ? 90 : 0;
        need(choice.front().delay_ticks==int(delay),"Source response delay differs");
        for(unsigned i=0;i<delay;++i)owner->pre_world_tick();
        need(submissions.empty(),"Delayed source response played too early");
        owner->pre_world_tick();
      }
      need(submissions.size()==1,"Sound did not play at its source deadline");
      verify(sound,queued);
    }
  }
  need(spoken==60 && effects==7 && silent==2,"Lockout English source audio inventory changed");
  std::cout<<"PASS source events played 60 English lines and 7 distinct immediate sounds with 2 silent notices\n";
}
void source_callbacks(NativeVistaAnnouncerConfiguration config,const std::shared_ptr<const Cache>& cache){
  // Exercise the live SDL callback path while a separate world mixer is
  // playing. Stop observing at the dummy endpoint, before physical output.
  config.platform.delivery=SdlSoundPlatformConfiguration::Delivery::DeviceCallback;
  config.source_tu15=true;
  config.selected_cache_path=cache->path();
  MultiplayerAudio world(cache,config.native_secondary_seed,config.platform);
  auto owner=Announcer::open(config);
  SourceMultiplayerEventTu15 input;
  const auto start=vista_announcer_event_construct(2,0);
  input.words=start.words;input.data=start.data;input.mode=1;
  input.words[2]=local.datum;input.players[0]={local.datum,1,0};
  const std::array<unsigned,1> views{0};
  const auto queued=owner->publish_source_event(input,views);
  need(queued.size()==1 && queued.front().requested && queued.front().announcer,
       "SDL callback test lost its Slayer line");
  for(unsigned n=0;n<63;++n)owner->pre_world_tick();
  input.tick=63;input.words[0]=0;input.words[1]=20;input.words[3]=local.datum;
  const auto beep=owner->publish_source_event(input,views);
  need(beep.size()==1 && beep.front().requested && !beep.front().announcer &&
       owner->snapshot().voices.size()==2,"Respawn beep did not play alongside the announcer");
  const auto voice=world.play_impulse(beep.front().sound,1,MultiplayerAudioKind::Impulse);
  need(bool(voice),"Concurrent world mixer could not start a sound");
  const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(10);
  do {
    std::this_thread::sleep_for(std::chrono::milliseconds(5));
    world.update();owner->audio_update(1,gains);
    if(!world.voices() && owner->snapshot().voices.empty())break;
  }while(std::chrono::steady_clock::now()<deadline);
  owner->pre_world_tick();
  const auto done=owner->snapshot();
  need(!world.voices() && done.voices.empty() && !done.source.queue.count &&
       done.completions.size()==2 && std::ranges::all_of(done.completions,[](const auto& item){
         return item.packet.status==SdlSoundCompletionStatus::Success && item.packet.pcm_frames;
       }),"Native SDL callbacks did not retire concurrent world, announcer and beep playback");
}
void publish(Announcer& owner,Announcer::PreparedReplacement& prepared){
  bool ready=false,committed=false;std::size_t allocated=0,released=0;
  {
    auto held=owner.hold_publication(prepared);
    watch_publication=true;allocations=releases=0;
    ready=owner.ready(prepared,held);committed=owner.commit(prepared,held);
    allocated=allocations;released=releases;watch_publication=false;
    need(!owner.ready(prepared,held) && !owner.commit(prepared,held),"Announcer published one preparation twice");
    rejects([&]{(void)owner.snapshot();},"Ordinary announcer observation entered a held publication");
  }
  need(ready && committed,"Authenticated MCC announcer preparation failed publication");
  need(!allocated && !released,"Announcer publication allocated or retired ownership under exclusion");
}
void active_restore(const NativeVistaAnnouncerConfiguration& config){
  auto owner=Announcer::open(config);owner->enroll_continuation();drain_sentinel(*owner);
  owner->audio_update(1,gains);start_activation(*owner,62);
  (void)owner->render_manual(64);end(*owner,63);
  const auto saved_state=owner->snapshot();
  need(saved_state.source.queue.count==2 && saved_state.source.queue.slots[0].active &&
      saved_state.voices.size()==1 && saved_state.completions.empty() && saved_state.next_token==1 &&
      saved_state.published_byte==1 && !saved_state.pending_start_boundary,
      "Active-plus-queued MCC cue checkpoint premise differs");
  const auto saved=owner->checkpoint();const auto expected=finish(*owner);
  need(peak(expected.pcm)>0,"Actual complete MCC cue suffix contains no nonzero mixed PCM");
  const auto first_retirement=std::find_if(expected.states.begin(),expected.states.end(),
      [](const auto& state){return !state.completions.empty();});
  need(first_retirement!=expected.states.end(),"Actual active MCC cue never retired");
  const auto active_samples=std::size_t(first_retirement-expected.states.begin()+1)*4096*2;
  need(peak(std::span<const float>(expected.pcm).first(active_samples))>0,
      "Captured active MCC cue had no actual nonzero PCM left before its own retirement");
  const auto completed=owner->snapshot();
  need(completed.completions.size()==2 && completed.next_token==2,"Actual source queue failed exact-once completion/cursor progression");
  for(const auto& completion:completed.completions)
    need(completion.packet.status==SdlSoundCompletionStatus::Success && completion.packet.pcm_frames,
        "MCC cue failed genuine successful PCM retirement");
  auto target=owner->prepare_restore(saved);auto sibling=owner->prepare_restore(saved);
  publish(*owner,target);equal(saved_state,owner->snapshot());
  bool stale=false;
  try{auto held=owner->hold_publication(sibling);stale=!owner->ready(sibling,held) && !owner->commit(sibling,held);}
  catch(const std::exception&){stale=true;}
  need(stale,"Sibling announcer preparation remained publishable in a new branch");
  equal(expected,finish(*owner));
  const auto before=owner->snapshot();owner->audio_update(1,gains);owner->pre_world_tick();owner->stop();
  equal(before,owner->snapshot());
  const auto historical=owner->checkpoint();
  start_activation(*owner,1000);(void)finish(*owner);
  need(owner->snapshot().completions.size()==3 && owner->snapshot().next_token==3,
      "Fresh postpublication playback failed exact cursor/report progression");
  auto historical_target=owner->prepare_restore(historical);publish(*owner,historical_target);
  equal(before,owner->snapshot());
  auto again=owner->prepare_restore(saved);publish(*owner,again);equal(expected,finish(*owner));
}
void refusal_and_legacy(const NativeVistaAnnouncerConfiguration& config){
  {
    auto legacy=Announcer::open(config);
    worker([&]{legacy->audio_update(1,gains);legacy->pre_world_tick();});
    rejects([&]{legacy->enroll_continuation();},"Foreign legacy producer history acquired continuation enrollment");
    worker([&]{legacy->audio_update(1,gains);});
  }
  auto owner=Announcer::open(config);owner->enroll_continuation();const auto before=owner->snapshot();
  rejects([&]{worker([&]{owner->audio_update(.1f,gains);});},"Enrolled announcer accepted a foreign audio producer");
  equal(before,owner->snapshot());const auto saved=owner->checkpoint();auto prepared=owner->prepare_restore(saved);
  owner->pre_world_tick();const auto advanced=owner->snapshot();bool refused=false;
  try{auto held=owner->hold_publication(prepared);refused=!owner->ready(prepared,held) && !owner->commit(prepared,held);}
  catch(const std::exception&){refused=true;}
  need(refused,"A changed announcer producer retained its old preparation");equal(advanced,owner->snapshot());
  auto cancelled=owner->prepare_restore(saved);
  {
    auto held=owner->hold_publication(cancelled);
    worker([&]{cancelled=Announcer::PreparedReplacement{};});
    need(!owner->ready(cancelled,held) && !owner->commit(cancelled,held),"Foreign cancelled wrapper published an announcer branch");
  }
  equal(advanced,owner->snapshot());
  auto foreign=Announcer::open(config);foreign->enroll_continuation();
  rejects([&]{(void)foreign->prepare_restore(saved);},"Foreign announcer accepted a numeric-looking owner image");
}
void muted(const NativeVistaAnnouncerConfiguration& original){
  auto config=original;config.mute=true;config.platform.device_name="must-not-open-muted-device";
  auto owner=Announcer::open(config);owner->enroll_continuation();drain_sentinel(*owner);end(*owner,62);
  const auto saved_state=owner->snapshot();const auto saved=owner->checkpoint();const auto expected=finish(*owner);
  need(peak(expected.pcm)==0 && owner->snapshot().completions.empty(),"Muted MCC announcer fabricated playback or reports");
  auto target=owner->prepare_restore(saved);publish(*owner,target);equal(saved_state,owner->snapshot());equal(expected,finish(*owner));
}
void orphan(const NativeVistaAnnouncerConfiguration& config){
  auto owner=Announcer::open(config);owner->enroll_continuation();drain_sentinel(*owner);
  start_activation(*owner,62);const auto saved=owner->checkpoint();
  auto prepared=owner->prepare_restore(saved);owner.reset();
  worker([&]{prepared=Announcer::PreparedReplacement{};});
}
}
int main(int argc,char** argv){try{
  if(argc==6 && std::string_view(argv[1])=="--selected-owner-only") {
    need(std::getenv("HALO2_TEST_SCRATCH"),"Selected-owner component requires owned scratch");
    const std::filesystem::path custom=argv[2],custom_shared=argv[3],stock=argv[4],stock_shared=argv[5];
    need(custom.is_absolute() && custom_shared.is_absolute() && stock.is_absolute() && stock_shared.is_absolute(),
         "Selected-owner component requires exact absolute inputs");
    Cache selected(custom,custom_shared),conventional(stock,stock_shared);
    need(selected.is_mcc() && selected.is_custom_mcc() && conventional.is_mcc() &&
         custom.parent_path()!=custom_shared && stock.parent_path()==stock_shared &&
         custom_shared!=stock_shared,"Selected-owner component lost actual mod/stock ownership");
    const auto responses=load_vista_announcer_responses(selected);
    need(!responses.general.empty() && !responses.slayer.empty(),"Actual selected matg/mulg response banks are empty");
    nlohmann::json cases=nlohmann::json::array();
    const auto pass=[&](const char* name){cases.push_back({{"name",name},{"passed",true}});};
    const auto equal_responses=[](const auto& a,const auto& b){
      return a.general==b.general && a.slayer==b.slayer && a.king==b.king;
    };
    {
      const auto assets=open_vista_announcer_assets(custom_shared,selected.scenario(),selected.original_data(),custom);
      need(assets.path==custom && assets.cache && assets.cache->path()==custom &&
           assets.cache->shared_directory()==custom_shared && assets.cache->is_mcc() &&
           assets.cache->is_custom_mcc() && assets.cache->scenario()==selected.scenario() &&
           equal_responses(assets.responses,responses),"Explicit custom announcer lost its exact Cache/response owners");
      pass("explicit-custom-cache-and-responses");
    }
    {
      NativeVistaAnnouncerConfiguration config{custom_shared,selected.scenario(),selected.original_data(),
        0,30,{0x027f,0x1f80},true,0x5821b36d,{SdlSoundPlatformConfiguration::Delivery::Manual,256,{}}};
      config.source_tu15=true;config.selected_cache_path=custom;
      auto owner=Announcer::open(config);
      need(owner->assets().path==custom && owner->assets().cache->path()==custom &&
           owner->assets().cache->shared_directory()==custom_shared && owner->audio_cache().is_mcc() &&
           &owner->audio_cache()==owner->assets().cache.get() &&
           equal_responses(owner->assets().responses,responses),"Native configuration failed to forward selected Cache owner");
      owner->stop();pass("native-configuration-forwarding-and-sound-namespace");
    }
    const auto explicit_stock=open_vista_announcer_assets(stock_shared,conventional.scenario(),conventional.original_data(),stock);
    const auto legacy_stock=open_vista_announcer_assets(stock_shared,conventional.scenario(),conventional.original_data());
    need(explicit_stock.path==stock && legacy_stock.path==stock &&
         equal_responses(explicit_stock.responses,legacy_stock.responses),"Conventional directory scan changed response owners");
    pass("explicit-stock-cache-and-responses");pass("unchanged-conventional-directory-scan");
    const auto missing=std::filesystem::path(std::getenv("HALO2_TEST_SCRATCH"))/"absent-announcer.map";
    need(!std::filesystem::exists(missing),"Missing-owner negative unexpectedly exists");
    // The legacy stock scenario above is resolvable: these must not select it.
    rejects([&]{(void)open_vista_announcer_assets(stock_shared,conventional.scenario(),{},missing);},
            "Explicit missing map fell back to a stock owner");pass("missing-explicit-owner-no-fallback");
    rejects([&]{(void)open_vista_announcer_assets(stock_shared,conventional.scenario(),{},stock_shared);},
            "Explicit directory fell back to a stock owner");pass("directory-explicit-owner-no-fallback");
    rejects([&]{(void)open_vista_announcer_assets(stock_shared,conventional.scenario(),{},std::filesystem::path{});},
            "Explicit empty path fell back to a stock owner");pass("empty-explicit-owner-no-fallback");
    need(selected.scenario()!=conventional.scenario(),"Scenario mismatch negative lost its distinct actual scenarios");
    rejects([&]{(void)open_vista_announcer_assets(custom_shared,conventional.scenario(),selected.original_data(),custom);},
            "Explicit map admitted a mismatched scenario");pass("actual-scenario-mismatch");
    rejects([&]{(void)open_vista_announcer_assets(stock_shared,selected.scenario(),selected.original_data(),custom);},
            "Explicit custom map admitted an unrelated prepared shared owner");pass("actual-prepared-shared-owner-mismatch");
    std::cout<<nlohmann::json{{"schema","HALO2_ANNOUNCER_SELECTED_CACHE_OWNER_COMPONENT_V1"},{"passed",true},
      {"scope","Actual prepared MCC Cache/matg/mulg and muted manual NativeVistaAnnouncer construction; no GPU or playback parity claim"},
      {"custom_map",custom.string()},{"custom_shared",custom_shared.string()},{"scenario",selected.scenario()},
      {"response_counts",{responses.general.size(),responses.slayer.size(),responses.king.size()}},{"cases",cases}}.dump()<<'\n';
    return 0;
  }
  need(argc==3 && std::string_view(argv[1])=="--mcc","Supply --mcc ABSOLUTE_IMPORTED_LOCKOUT_MAP");
  const std::filesystem::path map=argv[2];
  need(map.is_absolute() && std::filesystem::is_regular_file(map),"Explicit MCC map must exist at its absolute imported path");
  const auto cache=std::make_shared<const Cache>(map);need(cache->is_mcc(),"Announcer runtime assets must come from MCC import");
  NativeVistaAnnouncerConfiguration config{map.parent_path(),cache->scenario(),cache->original_data(),
      0,30,{0x027f,0x1f80},false,0x5821b36d,{SdlSoundPlatformConfiguration::Delivery::Manual,256,{}}};
  {
    auto owner=Announcer::open(config);
    need(owner->assets().cache->is_mcc() && &owner->audio_cache()==owner->assets().cache.get() &&
        owner->audio_cache().scenario()==cache->scenario(),"MCC announcer changed its actual scenario sound namespace");
  }
  source_responses(config,cache);
  source_callbacks(config,cache);
  active_restore(config);refusal_and_legacy(config);muted(config);orphan(config);
  std::cout<<"PASS actual MCC announcer continuation: active and queued source cues, exact PCM suffix, full source/maps/cursor/flags/reports, fresh completion branches, exact-once retirement, no-allocation publication, cancellation/sibling/foreign/legacy/mute/lifetime controls\n";
  return 0;
}catch(const std::exception& error){watch_publication=false;std::cerr<<error.what()<<'\n';return 1;}}
