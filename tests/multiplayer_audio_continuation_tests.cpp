#include "halo2/multiplayer_audio.hpp"
#include "halo2/mcc_sound_effect_definitions.hpp"
#include "halo2/mcc_sound_metadata_publication.hpp"
#include "halo2/source_sound_voice_priority_tu15.hpp"
#include "halo2/sound_variation.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdlib>
#include <new>
#ifdef _MSC_VER
#include <malloc.h>
#endif
#include <exception>
#include <iostream>
#include <limits>
#include <sstream>
#include <thread>

namespace {
thread_local bool watch_commit=false;
thread_local std::size_t allocations=0,releases=0;
void* allocate(std::size_t n){if(watch_commit)++allocations;if(auto*p=std::malloc(n?n:1))return p;throw std::bad_alloc();}
void release(void*p)noexcept{if(p&&watch_commit)++releases;std::free(p);}
}
void* operator new(std::size_t n){return allocate(n);}
void* operator new[](std::size_t n){return allocate(n);}
void operator delete(void*p)noexcept{release(p);}
void operator delete[](void*p)noexcept{release(p);}
void operator delete(void*p,std::size_t)noexcept{release(p);}
void operator delete[](void*p,std::size_t)noexcept{release(p);}
void* operator new(std::size_t n,std::align_val_t a){
  if(watch_commit)++allocations;const auto alignment=std::size_t(a);
  if(n>std::size_t(-1)-(alignment-1))throw std::bad_alloc();
#ifdef _MSC_VER
  if(auto*p=_aligned_malloc(n?n:1,alignment))return p;
#else
  if(auto*p=std::aligned_alloc(alignment,((n?n:1)+alignment-1)/alignment*alignment))return p;
#endif
  throw std::bad_alloc();
}
void* operator new[](std::size_t n,std::align_val_t a){return ::operator new(n,a);}
namespace {
void release_aligned(void*p)noexcept{
#ifdef _MSC_VER
  if(p&&watch_commit)++releases;_aligned_free(p);
#else
  release(p);
#endif
}
}
void operator delete(void*p,std::align_val_t)noexcept{release_aligned(p);}
void operator delete[](void*p,std::align_val_t)noexcept{release_aligned(p);}
void operator delete(void*p,std::size_t,std::align_val_t)noexcept{release_aligned(p);}
void operator delete[](void*p,std::size_t,std::align_val_t)noexcept{release_aligned(p);}


namespace {
using namespace halo2;
constexpr std::uint32_t none=0xffffffffu;
const SdlSoundPlatformConfiguration manual{SdlSoundPlatformConfiguration::Delivery::Manual,256,{}};
const SoundDriverFloatingPointContext fp{0x027f,0x1f80};
void need(bool value,const char*message){if(!value)throw FormatError(message);}
template<class F>void rejects(F&&call,std::string_view reason,const char*message){
  bool rejected=false;
  try{call();}catch(const std::exception&error){rejected=std::string_view(error.what()).find(reason)!=std::string_view::npos;}
  need(rejected,message);
}
template<class F>decltype(auto) stage(std::string_view name,F&&call){
  try{return call();}catch(const std::exception&error){throw FormatError(std::string(name)+": "+error.what());}
}
template<class F>void worker(F&&call){
  std::exception_ptr failure;std::thread thread([&]{try{call();}catch(...){failure=std::current_exception();}});
  thread.join();if(failure)std::rethrow_exception(failure);
}
void source_priority_rules(){
  // Controlled 12B210 replay cases in voice-priority.json. Deliberately
  // distinguish the incoming source creation time from the scheduler clock.
  using namespace tu15_voice_priority;
  Source request{.sound=1,.owner=42,.start_ms=490,.priority=4,.location=1,.distance=1.f};
  std::array<Source,2> slots{request,Source{}};
  const auto expect=[&](std::uint32_t now,Limits limits,int slot,unsigned reason){
    const auto result=choose(request,limits,slots,now);
    need(result.slot==slot && result.reason==reason,"TU1.5 static slot or retirement reason differs");
  };
  slots[0].start_ms=500;expect(500,{6,4,100},-1,5);
  slots[0].start_ms=401;expect(500,{6,1,100},-1,5);
  slots[0].start_ms=400;expect(500,{6,1,100},0,5);
  request.owner=none;slots.fill(request);
  slots[0].start_ms=2u-110u;slots[1].start_ms=2u-99u;
  expect(2,{2,4,100},0,6);
  request.promotion=0;slots[0].start_ms=300;slots[1].start_ms=500;
  expect(500,{2,4,100},1,6);
  request.promotion=-1;slots[0].sound=2;slots[1].encoding=1;
  expect(500,{6,4,100},-1,0);
  slots[0].distance=world_distance(2,0,0,{});
  request.distance=head_distance(3,0,0);expect(500,{6,4,100},0,9);
  request.exclusive=slots[0].exclusive=true;request.owner=slots[0].owner=23;
  expect(500,{6,4,100},0,13);
}
void preflight(){
  source_priority_rules();
  const auto before=SDL_WasInit(SDL_INIT_AUDIO);
  const SdlSoundPlatformConfiguration unavailable{SdlSoundPlatformConfiguration::Delivery::DeviceCallback,256,"invalid-owner-must-not-open-this-device"};
  rejects([&]{MultiplayerAudio audio(std::shared_ptr<const Cache>{},1,unavailable);},
      "retaining Cache owner","Null Cache owner reached SDL construction");
  need(SDL_WasInit(SDL_INIT_AUDIO)==before,"Rejected Cache owner changed SDL initialization");
}
std::uint32_t impulse(const Cache&cache){
  const auto tag=cache.query_tag({.handle=TagHandle{0xe268435bu},.group=TagGroup{"snd!"},.require_address=true});
  need(tag && tag->name.ends_with("mc_warthog_p_exit"),"Explicit MCC Lockout sound fixture differs");
  return tag->datum;
}
double peak(std::span<const float>pcm){
  double value=0;for(const float sample:pcm){need(std::isfinite(sample),"Actual PCM produced a nonfinite sample");value=std::max(value,std::abs(double(sample)));}return value;
}
constexpr std::uint32_t lockout_effect_collection=0xf3e054d3u;
constexpr auto global_effect(unsigned row){return 0x40000000u|row;}

std::array<std::byte,160> effect_request(std::uint32_t flags,std::uint32_t reference,
    std::optional<Vec3> position={},float gain_db=0){
  std::array<std::byte,160> request{};
  const auto put=[&](unsigned offset,std::uint32_t value){
    for(unsigned i=0;i<4;++i)request[offset+i]=std::byte(value>>(i*8));
  };
  put(0,flags);
  put(4,position?3u:1u);
  put(0x10,std::bit_cast<std::uint32_t>(1.f));
  put(0x14,std::bit_cast<std::uint32_t>(gain_db));
  put(0x98,reference);
  if(position){
    put(0xc,0x0100000cu);
    put(0x18,std::bit_cast<std::uint32_t>(position->x));
    put(0x1c,std::bit_cast<std::uint32_t>(position->y));
    put(0x20,std::bit_cast<std::uint32_t>(position->z));
    put(0x40,std::bit_cast<std::uint32_t>(2.f));
    put(0x44,std::bit_cast<std::uint32_t>(8.f));
  }else put(0xc,0x400u);
  return request;
}

void stationary_device_priority(MultiplayerAudio& audio,std::uint32_t sound,unsigned owner_limit){
  auto request=effect_request(0xdu,none,Vec3{1,0,0});
  request[0x50]=std::byte{1};
  bool rejected=false;
  const auto send=[&]{return audio.source_impulse(sound,request,MultiplayerAudioKind::Impulse,0,&rejected);};
  const auto first=send();
  need(first && !send() && rejected,"Device lost same-time suppression");
  (void)audio.render(48);
  if(owner_limit==2){
    need(send() && !rejected,"DLC device lost its second owner slot");
    (void)audio.render(48);
  }
  need(!send() && rejected && audio.voices()==owner_limit && audio.voice_active(*first),
      "Device evicted a protected instance or exceeded its map's owner limit");
  audio.stop();
}
void turf_device_priority(const std::filesystem::path& map){
  auto cache=std::make_shared<const Cache>(map);
  constexpr auto sound=0xe4cc008cu;
  const auto* tag=cache->find_tag(TagHandle{sound},TagGroup{"snd!"});
  need(tag && tag->name.ends_with("scarab\\piston_stop"),"Turf device fixture changed");
  MultiplayerAudio audio(cache,0x5821b36du,manual);
  const auto metadata=MccSoundMetadataPublication::create(cache);
  const auto definition=metadata.load(*cache,TagHandle{sound});
  need(definition.sound[2]==std::byte{29} && Bytes(definition.sound_class).u16(2)==1,
      "The stock MCC conversion no longer projects the retail device limit");
  audio.enroll_continuation();audio.bind_native_loop_metadata(metadata);
  audio.listeners(std::array<Vec3,1>{{{0,0,0}}});
  stationary_device_priority(audio,sound,2);
}
void source_priority(const std::shared_ptr<const Cache>& cache,std::uint32_t sound){
  // Lockout mc_warthog_p_exit is class 20. TU1.5 permits eight instances
  // of this tag, two per owner, and protects each for 500 milliseconds.
  const auto definition=cache->load_sound_variation(sound);
  const Bytes cls(definition.sound_class);
  need(cls.u16(0)==8 && cls.u16(2)==2 && cls.u32(4)==500,"Lockout priority fixture changed");
  for(const bool projected:{false,true}){
    unsigned packets=0;bool fail=false;
    MultiplayerAudio audio(cache,0x5821b36du,manual,[&](const auto&){
      if(fail)throw FormatError("packet observer failed");
      ++packets;
    });
    if(projected){
      audio.enroll_continuation();
      audio.bind_native_loop_metadata(MccSoundMetadataPublication::create(cache));
    }
    auto attached=effect_request(0x2du,none);
    attached[0x50]=std::byte{1};attached[0x58]=std::byte{8};
    bool rejected=true;
    const auto send=[&]{return audio.source_impulse(sound,attached,MultiplayerAudioKind::FirstPerson,0,&rejected);};
    const auto first=send();
    need(first && !rejected && !send() && rejected && packets==1 && audio.voices()==1,
        "Same-frame owner repeat reached PCM submission");
    auto silent=effect_request(0x2du,none,{},-80.f);
    silent[0x50]=attached[0x50];silent[0x58]=attached[0x58];
    need(!audio.source_impulse(sound,silent,MultiplayerAudioKind::FirstPerson,0,&rejected) && !rejected,
        "Gain rejection reported a scheduling decision");
    attached[0x58]=std::byte{9};
    need(send().has_value(),"Different callback identity shared the first owner's limit");
    attached[0x58]=std::byte{8};
    (void)audio.render(48);
    need(send() && !send() && packets==3,"Owner count or same-frame guard rejected the wrong request");
    (void)audio.render(48);
    need(!send() && packets==3 && audio.voice_active(*first),"Owner cap evicted a protected source");
    attached[0x50]=std::byte{2};
    need(send().has_value(),"A different object inherited the prior owner's guard");
    audio.stop();
    // Unowned sources do not share an owner. They still share a tag cap.
    attached=effect_request(5u,none);
    for(unsigned i=0;i<8;++i)need(send().has_value(),"Unowned source acquired an owner guard");
    need(!send() && audio.voices()==8 && packets==12,"Per-tag cap admitted a ninth overlapping voice");
    audio.stop();

    // A real mono partition at startup has 36 slots. Fill it with class 20
    // requests spread across five distinct tags. Only the last one is far.
    audio.listeners(std::array<Vec3,1>{{{0,0,0}}});
    constexpr std::array<std::uint32_t,5> animations{
        0xe268435bu,0xe26a435du,0xe26c435fu,0xe26e4361u,0xe2704363u};
    const auto world=[&](std::uint32_t tag,float x){
      return audio.source_impulse(tag,effect_request(5u,none,Vec3{x,0,0}),
          MultiplayerAudioKind::Impulse,0,&rejected);
    };
    std::array<MultiplayerAudio::Voice,36> slots{};
    for(unsigned i=0;i<slots.size();++i){
      const auto id=world(animations[i/8],i==35?6.f:1.f);
      need(id && !rejected,"The mono partition lost a free slot");
      slots[i]=*id;
    }
    constexpr auto impact=0xe5f446e7u,explosion=0xe5ea46ddu;
    const auto count_before=packets;
    need(audio.present_world_impulse(impact,{0,0,0},1,MultiplayerAudioKind::Impulse,none) &&
         audio.voices()==36 && packets==count_before && audio.voice_active(slots.back()),
         "A presentation fallback bypassed the occupied static partition");
    need(!world(impact,0.f) && rejected && audio.voices()==36,
        "Closer class 13 impact displaced a higher-priority animation");
    fail=true;
    rejects([&]{(void)world(explosion,7.f);},"packet observer failed","Failed displacement was published");
    fail=false;
    need(audio.voice_active(slots.back()) && audio.voices()==36,
        "A failed submission evicted the existing source");
    const auto replacement=world(explosion,7.f);
    need(replacement && !rejected && audio.voices()==36 && !audio.voice_active(slots.back()) &&
        audio.voice_active(slots.front()),"Warthog explosion failed to replace the farthest eligible source");
    need(audio.present_world_impulse(explosion,{2,0,0},1,MultiplayerAudioKind::Impulse,none) &&
        packets==count_before+2 && audio.voices()==36 && audio.voice_active(*replacement),
        "Presentation and source requests did not share the same static slots");
    audio.stop();
    if(projected)stationary_device_priority(audio,0xf3ff54f2u,1);
  }
}
void source_effect_request(const std::shared_ptr<const Cache>& cache,std::uint32_t sound){
  constexpr std::uint32_t row=11;
  constexpr auto scenario_reference=0x80000000u|row;
  const MccSoundEffectDefinitions definitions(cache);
  const auto& effect=definitions.collection(TagHandle{lockout_effect_collection}).effects.at(row);
  need(effect.name.text=="radio_default_in" && effect.instances.size()==1,
      "Owned global radio effect fixture differs");

  constexpr std::uint32_t seed=0x5821b36du;
  constexpr auto kind=MultiplayerAudioKind::FirstPerson;
  struct RenderedEffect {
    std::optional<tu15_sound_mono_distortion::Parameters> parent_send;
    std::vector<float> pcm;
  };
  const auto observe_parent=[](MultiplayerAudio& audio,MultiplayerAudio::Voice parent){
    const auto send=audio.voice_parameters(parent).effect;
    return RenderedEffect{send?std::optional(send->parameters):std::nullopt,audio.render(4096)};
  };
  const auto render_effect=[&](std::optional<MultiplayerAudioEffect> effect){
    MultiplayerAudio audio(cache,seed,manual);
    const auto parent=audio.schedule_impulse(sound,0,1,kind,none,0,{},effect);
    need(parent.has_value(),"Explicit audio effect control did not create a voice");
    return observe_parent(audio,*parent);
  };
  const auto render_request=[&](std::uint32_t flags,std::uint32_t reference){
    MultiplayerAudio audio(cache,seed,manual);
    const auto request=effect_request(flags,reference);
    const auto before=request;
    const auto parent=audio.source_impulse(sound,request,kind,0);
    need(parent.has_value() && request==before,
        "Raw DSP request did not play or changed its caller backing");
    return observe_parent(audio,*parent);
  };
  const auto dry=render_effect({});
  const auto wet=render_effect(MultiplayerAudioEffect{lockout_effect_collection,row});
  const auto raw_wet=render_request(0x105u,global_effect(row));
  need(!dry.parent_send && wet.parent_send && wet.parent_send==raw_wet.parent_send,
      "Raw playback reference did not install the same authored DSP send on the parent");
  need(peak(dry.pcm)>0 && peak(wet.pcm)>0 && wet.pcm==raw_wet.pcm && wet.pcm!=dry.pcm,
      "Raw and explicit radio references did not produce the same wet mix");
  // The active Lockout scenario has no collection. None of these cases
  // should reuse the globals effect that the positive control selected.
  for(const auto& [flags,reference]:std::array{
      std::pair{5u,global_effect(row)},std::pair{0x105u,scenario_reference},
      std::pair{0x105u,0xc0000000u},std::pair{0x105u,global_effect(1)}}){
    const auto output=render_request(flags,reference);
    need(!output.parent_send && output.pcm==dry.pcm,
        "Ungated or absent collection reference changed dry playback");
  }
  std::cout<<"PASS raw playback reference uses actual global radio DSP PCM and honors the effect flag and selectors\n";
}
double consume(MultiplayerAudio&audio){
  double mixed_peak=0;
  for(unsigned i=0;i<512 && audio.voices();++i){mixed_peak=std::max(mixed_peak,peak(audio.render(4096)));audio.update();}
  need(audio.voices()==0,"Actual PCM did not complete within the bounded manual witness");
  return mixed_peak;
}
void owners(const std::filesystem::path&map,const std::shared_ptr<const Cache>&cache){
  const auto before=SDL_WasInit(SDL_INIT_AUDIO);
  const SdlSoundPlatformConfiguration unavailable{SdlSoundPlatformConfiguration::Delivery::DeviceCallback,256,"invalid-owner-must-not-open-this-device"};
  const std::shared_ptr<const Cache> nonowning(std::shared_ptr<const Cache>{},cache.get());
  const std::shared_ptr<const Cache> null_alias(cache,nullptr);
  need(nonowning && !nonowning.use_count() && !null_alias && null_alias.use_count(),"Invalid owner controls lost their premises");
  for(const auto&invalid:{nonowning,null_alias})rejects([&]{MultiplayerAudio audio(invalid,1,unavailable);},
      "retaining Cache owner","Invalid Cache control block reached SDL construction");
  need(SDL_WasInit(SDL_INIT_AUDIO)==before,"Invalid alias changed SDL initialization");
  std::weak_ptr<const Cache> weak;
  {
    auto actual=std::make_shared<const Cache>(map);weak=actual;
    auto audio=std::make_unique<MultiplayerAudio>(actual,17,manual);
    const auto sound=impulse(*actual);actual.reset();
    need(!weak.expired(),"Audio did not retain its actual Cache");
    audio->enroll_continuation();audio->prepare(sound);
    need(audio->play_impulse(sound).has_value(),"Retained actual Cache failed playback");consume(*audio);
    audio.reset();
  }
  need(weak.expired(),"Audio retained Cache after owner retirement");
  MultiplayerAudio borrowed(*cache,19,manual);
  rejects([&]{borrowed.enroll_continuation();},"retaining Cache owner","Borrowed Cache acquired continuation ownership");
}
void legacy_and_enrollment(const std::shared_ptr<const Cache>&cache,std::uint32_t sound){
  for(const bool owning:{false,true}){
    auto audio=owning?std::make_unique<MultiplayerAudio>(cache,23,manual):
        std::make_unique<MultiplayerAudio>(*cache,23,manual);
    worker([&]{need(audio->play_impulse(sound).has_value(),"Legacy foreign producer failed real playback");(void)audio->render(64);});
    audio->stop();
    if(owning)rejects([&]{audio->enroll_continuation();},"exclusive creating producer","Foreign producer history acquired enrollment");
    worker([&]{need(audio->play_impulse(sound).has_value(),"Rejected enrollment changed legacy producer behavior");});
    audio->stop();
  }
  MultiplayerAudio active(cache,29,manual);
  rejects([&]{worker([&]{active.enroll_continuation();});},"foreign thread","Foreign caller enrolled Audio");
  need(active.play_impulse(sound).has_value(),"Live enrollment guard control failed");
  rejects([&]{active.enroll_continuation();},"quiescent","Live playback acquired enrollment");active.stop();
  active.enroll_continuation();active.enroll_continuation();
  rejects([&]{worker([&]{active.prepare(sound);});},"foreign thread","Enrolled producer accepted foreign mutation");
  need(active.play_impulse(sound).has_value(),"Enrolled producer failed after foreign refusal");consume(active);
}
struct Result {
  std::vector<float> prefix;
  std::vector<SdlSoundCompletion> completed;
  std::vector<MultiplayerAudioSubmission> submitted;
  double mixed_peak{};
  std::uint64_t physical{},presentation{};
};
Result ordinary(const std::shared_ptr<const Cache>&cache,std::uint32_t sound,bool enrolled){
  Result result;MultiplayerAudio*current=nullptr;bool reject_observer=false,reject_completion=false;
  MultiplayerAudio audio(cache,0x5821b36d,manual,[&](const auto&packet){
    // This runs after actual SDL submit but before the Core voice map entry.
    const auto position=current->playback_position(packet.voice);
    need(!position.first_device_frame && position.source_frames==0,"Submission observer lost the real pre-emplace stream");
    rejects([&]{current->enroll_continuation();},"quiescent","Packet observer reentered enrollment");reject_observer=true;
    result.submitted.push_back(packet);
  });current=&audio;
  if(enrolled)audio.enroll_continuation();
  const std::array<Vec3,1> listener{{{0,0,0}}};audio.listeners(listener);
  unsigned callbacks=0;
  std::function<void(const SdlSoundCompletion&)> completed=[&](const auto&packet){
    result.completed.push_back(packet);++callbacks;
    rejects([&]{audio.enroll_continuation();},"quiescent","Completion callback reentered enrollment");reject_completion=true;
    if(callbacks==1)need(audio.play_impulse(sound).has_value(),"Completion callback failed to chain actual playback");
  };
  const auto first=audio.play_impulse(sound,1,MultiplayerAudioKind::Impulse,0x6d04,0,completed);
  need(bool(first),"Actual impulse was not admitted");
  audio.master_volume(.75f);std::array<float,sound_class_count> gains{};gains.fill(-3.f);audio.class_gains(gains);
  audio.paused(true);const auto silent=audio.render(96);
  need(std::all_of(silent.begin(),silent.end(),[](float x){return x==0;}),"Paused Audio consumed PCM");audio.paused(false);
  result.prefix=audio.render(1024);
  result.mixed_peak=std::max(peak(result.prefix),consume(audio));
  need(result.mixed_peak>0,"Actual complete MCC cue produced no nonzero mixed PCM");
  need(callbacks==1 && reject_observer && reject_completion,"Accounted callback/reentry controls were not exercised");
  const auto scheduled=audio.schedule_impulse(sound,audio.presentation_frames()+48000,1,MultiplayerAudioKind::Impulse,0x6d05,0,completed);
  need(bool(scheduled),"Actual scheduled impulse was not admitted");audio.stop();
  need(callbacks==2 && result.completed.back().status==SdlSoundCompletionStatus::Flushed,"Scheduled stop lost real flushed accounting");
  result.physical=audio.mixed_frames();result.presentation=audio.presentation_frames();return result;
}
void equal(const Result&a,const Result&b){
  need(a.prefix==b.prefix && a.mixed_peak==b.mixed_peak && a.physical==b.physical && a.presentation==b.presentation,"Enrollment changed actual PCM or clock behavior");
  need(a.completed.size()==b.completed.size() && a.submitted.size()==b.submitted.size(),"Enrollment changed packet/callback counts");
  for(unsigned i=0;i<a.completed.size();++i){const auto&x=a.completed[i];const auto&y=b.completed[i];
    need(x.voice==y.voice && x.channel_context==y.channel_context && x.packet_context==y.packet_context &&
        x.submission==y.submission && x.status==y.status && x.pcm_frames==y.pcm_frames,"Enrollment changed exact completion identity");}
  for(unsigned i=0;i<a.submitted.size();++i){const auto&x=a.submitted[i];const auto&y=b.submitted[i];
    need(x.sound==y.sound && x.voice==y.voice && x.pitch_range==y.pitch_range && x.permutation==y.permutation &&
        x.frames==y.frames && x.rng_before==y.rng_before && x.rng_after==y.rng_after &&
        x.source_pitch_bits==y.source_pitch_bits,"Enrollment changed actual authored selection");}
}
void failed_observer(const std::shared_ptr<const Cache>&cache,std::uint32_t sound){
  for(const bool enrolled:{false,true}){
    bool fail=true;std::uint64_t failed{};MultiplayerAudio*current=nullptr;
    MultiplayerAudio audio(cache,31,manual,[&](const auto&packet){
      (void)current->playback_position(packet.voice);
      if(fail){failed=packet.voice;throw FormatError("intentional packet observer failure");}
    });current=&audio;if(enrolled)audio.enroll_continuation();
    rejects([&]{audio.play_impulse(sound);},"intentional packet observer failure","Packet observer control did not fail");
    need(audio.voices()==0,"Failed pre-emplace packet leaked a Core voice");
    bool retired=false;try{audio.playback_position(failed);}catch(const std::exception&){retired=true;}
    need(retired,"Failed packet retained an unaccounted platform stream");
    fail=false;need(audio.play_impulse(sound).has_value(),"Observer failure poisoned following playback");consume(audio);
  }
}
SourceScriptSoundClockPolicyTu15 policy(){
  SourceScriptSoundClockPolicyTu15 p;
  // Explicit fixed policy controls isolate actual Core/PCM lifetime. They do
  // not claim authentic World timing or a restored native script caller.
  p.time=[]{return SourceScriptSoundClockTimeTu15{100,30,0x3d088889};};
  p.selected_seconds=[](unsigned,std::uint32_t,const auto&){return 0x3f800000u;};
  p.select=[](std::uint32_t,auto&selection){selection={0xff,0xff};};return p;
}
std::vector<std::int32_t> script_fade(const std::shared_ptr<const Cache>&cache,std::uint32_t sound,bool enrolled){
  MultiplayerAudio audio(cache,37,manual);if(enrolled)audio.enroll_continuation();auto clock=audio.make_script_sound_clock();
  auto prepared=audio.prepare_script_impulse(clock,sound,policy(),{},fp);need(bool(prepared),"Script preparation control unavailable");
  const auto rows=clock->rows();
  rejects([&]{audio.enroll_continuation();},"quiescent","Pending script admission acquired enrollment");
  need(clock->rows()==rows,"Rejected enrollment changed script metadata");unsigned completions=0;
  const auto id=audio.play_prepared_script_impulse(*prepared,1,MultiplayerAudioKind::Impulse,none,0,{},
      audio.presentation_frames()+48000*2,[&](const auto&packet){
        need(packet.status==SdlSoundCompletionStatus::Flushed,"Timed script stop lost actual queued packet status");++completions;});
  need(bool(id),"Script PCM publication failed");
  need(rows[0].sound==sound,"Fresh single script admission did not occupy row zero");
  auto stopped_rows=rows;stopped_rows[0].sound=none;stopped_rows[0].start_tick_bits=none;
  need(clock->stop_first(sound,[&](const auto&receipt){need(receipt && audio.request_script_stop(*receipt),"Actual script receipt failed timed stop");}),"Script timing row unavailable");
  need(clock->rows()==stopped_rows,"Original stop did not clear only sound/start while preserving all other row fields");
  std::vector<std::int32_t> volumes;
  audio.paused(true);(void)audio.render(48);audio.update();volumes.push_back(audio.voice_parameters(*id).volume_hundredths_db);
  audio.paused(false);(void)audio.render(4800);audio.update();need(audio.voice_active(*id),"Script fade retired early");volumes.push_back(audio.voice_parameters(*id).volume_hundredths_db);
  (void)audio.render(48000);audio.update();
  need(!audio.voice_active(*id),"Script fade retained its native voice after retirement");
  need(completions==1,"Script fade did not report exactly one accounted completion");
  need(clock->rows()==stopped_rows,"PCM retirement changed the exact post-stop script metadata");return volumes;
}
std::uint32_t loop_sound(const Cache&cache){
  for(const auto&tag:cache.select_tags({.group=TagGroup{"lsnd"},.require_address=true})){
    const auto d=cache.load_looping_sound(tag.datum);
    if((d.flags&2) || d.tracks.size()!=1)continue;const auto&t=d.tracks.front();
    if(t.start!=none || t.end!=none || t.loop==none || t.fade_in!=0)continue;
    const auto variation=cache.load_sound_variation(t.loop);
    if(variation.pitch_ranges.empty() || variation.permutations.empty() || variation.permutations.size()>16)continue;
    const auto pcm=decode_sound(cache.load_sound(t.loop,0,0));
    if(pcm.frames() && pcm.frames()<=96000)return tag.datum;
  }
  throw FormatError("Explicit MCC fixture has no bounded ordinary authored loop");
}
std::vector<std::uint32_t> looping(const std::shared_ptr<const Cache>&cache,std::uint32_t tag,bool enrolled){
  std::vector<std::uint32_t> permutations;MultiplayerAudio audio(cache,41,manual,[&](const auto&packet){permutations.push_back(packet.permutation);});
  if(enrolled)audio.enroll_continuation();const auto ids=audio.interface_loop(tag,0x6d06,0);need(ids.size()==1,"Authored loop fixture changed membership");
  for(unsigned i=0;i<512 && permutations.size()<3;++i){(void)audio.render(4096);audio.update();}
  need(permutations.size()>=3 && audio.voice_active(ids[0]),"Actual loop failed completion/ACK/resubmission");
  audio.listeners(std::array<Vec3,1>{{{0,0,0}}});audio.master_volume(.5f);audio.paused(true);(void)audio.render(64);audio.paused(false);
  audio.stop();need(audio.voices()==0,"Actual loop stop leaked playback");return permutations;
}
bool publish(MultiplayerAudio&audio,MultiplayerAudio::PreparedReplacement&prepared,MultiplayerAudio::HeldPublication&held){
  allocations=releases=0;watch_commit=true;
  const auto began=audio.begin_commit(prepared,held);const auto result=began && audio.commit(prepared,held);
  watch_commit=false;need(allocations==0 && releases==0,"Core publication allocated or retired storage while held");
  return result;
}
void same_pcm(const std::vector<float>&a,const std::vector<float>&b){
  need(a.size()==b.size(),"Core restore changed actual mixed extent");
  for(std::size_t i=0;i<a.size();++i)need(std::bit_cast<std::uint32_t>(a[i])==std::bit_cast<std::uint32_t>(b[i]),
      "Core restore changed actual MCC mixed sample bits");
}
LoopingSound::Track radio_track(const std::shared_ptr<const Cache>& cache,std::uint32_t collection,unsigned row,
    std::string_view name){
  const MccSoundEffectDefinitions definitions(cache);
  const auto& effect=definitions.collection(TagHandle{collection}).effects.at(row);
  need(effect.name.text==name && effect.instances.size()==1 && effect.instances[0].components.size()==1,
      "Expected one actual authored radio effect component");
  const Bytes component(effect.instances[0].components[0].bytes);
  need(component.u32(0)==0x6c736e64u && component.f32(8)==-3.f && component.u32(12)==0,
      "Authored radio loop reference or component controls changed");
  const auto child=cache->load_looping_sound(component.u32(4));
  need(child.flags==0 && child.details.empty() && child.tracks.size()==1 && child.tracks[0].flags==3,
      "Expected one ordinary radio loop track with authored fades");
  return child.tracks[0];
}

void radio_parent_admission(const std::shared_ptr<const Cache>& cache,std::uint32_t sound){
  const auto track=radio_track(cache,lockout_effect_collection,11,"radio_default_in");
  need(track.start!=none && track.loop!=none && track.end==none,"Radio-in track phases changed");
  std::vector<MultiplayerAudioSubmission> submitted;
  MultiplayerAudio audio(cache,0x5821b36du,manual,[&](const auto& packet){submitted.push_back(packet);});
  const auto rejected=effect_request(0x105u,global_effect(11),{},-80.f);
  need(!audio.source_impulse(sound,rejected,MultiplayerAudioKind::Impulse,0),
      "Inaudible parent did not exercise actual Core rejection");
  audio.object_loop_frame(1.f/30);
  need(submitted.empty() && audio.voices()==0,"Rejected parent admitted a radio companion");

  audio.listeners(std::array<Vec3,1>{{{0,0,0}}});
  const auto request=effect_request(0x105u,global_effect(11),Vec3{1,0,0});
  const auto first=audio.source_impulse(sound,request,MultiplayerAudioKind::Impulse,0);
  need(first && submitted.size()==3 && submitted[0].voice==*first &&
      submitted[0].sound==sound && submitted[1].sound==track.start && submitted[2].sound==track.loop,
      "Admitted parent did not submit its authored radio-in start and loop in order");
  const auto first_loop=submitted[2].voice;
  need(submitted[2].position && submitted[2].position->x==1.f && !audio.voice_parameters(first_loop).effect,
      "Radio loop lost the admitted parent's position or inherited its DSP send");

  const auto second=audio.source_impulse(sound,request,MultiplayerAudioKind::Impulse,0);
  need(second && *second!=*first && submitted.size()==6 && submitted[3].voice==*second &&
      submitted[4].sound==track.start && submitted[5].sound==track.loop && submitted[5].voice!=first_loop,
      "Two admitted parents with the same emitter and sound shared a radio loop");
  const auto second_loop=submitted[5].voice;
  const auto has_route=[](const SdlSoundVoiceParameters& parameters){
    return std::ranges::any_of(parameters.routes,[](const auto& route){return route.linear_gain>0.f;});
  };
  need(has_route(audio.voice_parameters(first_loop)) && has_route(audio.voice_parameters(second_loop)),
      "Radio distance fixture initially has silent routes");
  audio.emitter(*first,{9,0,0});
  audio.object_loop_frame(1.f/30);
  need(!has_route(audio.voice_parameters(first_loop)) && has_route(audio.voice_parameters(second_loop)),
      "Radio loop refresh lost its parent position, explicit maximum distance or parent identity");
  audio.stop();
  need(audio.voices()==0,"Stopping Audio leaked a parent or a radio companion");
}

void radio_parent_retirement(const std::shared_ptr<const Cache>& cache,std::uint32_t sound){
  const auto track=radio_track(cache,lockout_effect_collection,12,"radio_default_out");
  need(track.start==none && track.loop!=none && track.end!=none,"Radio-out track phases changed");
  std::vector<MultiplayerAudioSubmission> submitted;
  MultiplayerAudio audio(cache,0x5821b36du,manual,[&](const auto& packet){submitted.push_back(packet);});
  audio.enroll_continuation();
  const auto request=effect_request(0x105u,global_effect(12));
  const auto begin=[&]{
    const auto first_packet=submitted.size();
    const auto parent=audio.source_impulse(sound,request,MultiplayerAudioKind::Impulse,0);
    need(parent && submitted.size()==first_packet+2 && submitted[first_packet].voice==*parent &&
        submitted[first_packet+1].sound==track.loop,
        "Admitted radio-out parent did not start its actual authored loop");
    return *parent;
  };
  const auto end_count=[&]{return std::ranges::count(submitted,track.end,&MultiplayerAudioSubmission::sound);};
  const auto drain=[&]{
    std::vector<float> pcm;
    for(unsigned i=0;i<512 && audio.voices();++i){
      audio.object_loop_frame(1024.f/48000);
      auto next=audio.render(1024);
      pcm.insert(pcm.end(),next.begin(),next.end());
      audio.update();
    }
    need(audio.voices()==0,"Radio-out parent or its companion did not retire in the bounded render");
    return pcm;
  };

  const auto stopped=begin();
  audio.stop_voice(stopped);
  audio.stop_voice(stopped);
  (void)drain();
  need(end_count()==1,"Explicit parent stop lost or duplicated the authored radio-out exit");

  (void)begin();
  audio.stop();
  audio.object_loop_frame(1024.f/48000);
  need(audio.voices()==0 && end_count()==1,"Bulk teardown published a radio-out exit or retained playback");

  const auto parent=begin();
  audio.object_loop_frame(1024.f/48000);
  (void)audio.render(1024);
  audio.update();
  need(audio.voice_active(parent),"Checkpoint fixture retired the natural parent too early");
  const auto saved=audio.checkpoint();
  need(saved.voices()==2,"Checkpoint did not retain both admitted radio-out streams");
  auto expected=drain();
  need(end_count()==2 && peak(expected)>0,"Natural retirement lost or duplicated the audible radio-out exit");

  auto restored=audio.prepare_restore(saved);
  {auto held=audio.hold_publication(restored);need(publish(audio,restored,held),"Radio checkpoint publication failed");}
  need(audio.voice_active(parent),"Checkpoint did not restore the radio parent");
  same_pcm(expected,drain());
  need(end_count()==3,"Restored parent lost or duplicated its authored radio-out exit");
  std::cout<<"PASS authored Lockout radio companion admission, movement, stop and bit-exact checkpoint replay\n";
}

void attached_radio_descriptor(const std::shared_ptr<const Cache>& cache,std::uint32_t sound){
  const auto track=radio_track(cache,lockout_effect_collection,12,"radio_default_out");
  std::vector<MultiplayerAudioSubmission> submitted;
  std::vector<SdlSoundCompletion> completions;
  MultiplayerAudio audio(cache,0x5821b36du,manual,[&](const auto& packet){submitted.push_back(packet);});
  audio.listeners(std::array<Vec3,1>{{{0,0,0}}});
  const auto request=effect_request(0x105u,global_effect(12),Vec3{1,0,0});
  SourceAttachedSoundLocationTu15 attachment{};
  std::copy_n(request.begin()+0xc,attachment.location.size(),attachment.location.begin());
  attachment.location[3]=std::byte{0x11};
  attachment.marker.emplace().at(0)=std::byte{7};
  const auto clock=audio.make_script_sound_clock();
  auto prepared=audio.prepare_script_impulse(clock,sound,policy(),{},fp);
  need(bool(prepared),"Attached radio fixture lost script admission");
  constexpr std::uint32_t emitter=0x87650007u;
  const auto parent=audio.play_prepared_script_impulse(*prepared,1.f,MultiplayerAudioKind::Impulse,emitter,
      0,{},0,[&](const auto& done){completions.push_back(done);},
      MultiplayerAudioEffect{lockout_effect_collection,12},attachment);
  need(parent && submitted.size()==2 && submitted[1].sound==track.loop,
      "Attached controller did not publish the authored group");
  const auto companion=submitted[1].voice;
  const auto audible=[&]{return std::ranges::any_of(audio.voice_parameters(companion).routes,
      [](const auto& route){return route.linear_gain>0.f;});};
  need(audible(),"Attached controller companion starts outside its authored distance");

  unsigned calls{};
  const auto refresh=[&](auto requested_sound,auto owner,auto marker,auto where){
    need(requested_sound==sound && owner==emitter && std::ranges::equal(marker,*attachment.marker),
        "Phase 1 lost its retained descriptor or full object identity");
    const Bytes before(where);
    constexpr std::array previous{1.f,9.f,4.f};
    constexpr std::array proposed{9.f,4.f,12.f};
    const float expected=previous.at(calls);
    need(before.f32(0xc)==expected,"Descriptor refresh did not receive its previous location");
    const auto write=[&](std::size_t offset,float value){
      const auto bits=std::bit_cast<std::uint32_t>(value);
      for(unsigned i=0;i<4;++i)where[offset+i]=std::byte(bits>>(8*i));
    };
    write(0xc,proposed.at(calls));
    write(0x1c,20.f);
    ++calls;
    return calls<=2;
  };
  audio.object_loop_frame(1.f/30,refresh);
  need(calls==1 && !audible(),"Companion phase 1 did not consume its refreshed parent location");
  audio.object_loop_frame(1.f/30,refresh);
  need(calls==2 && audible(),"Companion phase 1 did not retain the restored spatial route");
  audio.object_loop_frame(1.f/30,refresh);
  need(calls==3 && !audio.voice_active(companion) && audio.voice_active(*parent),
      "The failed phase-1 frame did not retire its untouched nonretained companion");
  const auto previous_packets=submitted.size();
  audio.object_loop_frame(1.f/30,refresh);
  need(submitted.size()>previous_packets,"Latched phase 1 did not restart the companion");
  const auto& restarted=submitted[previous_packets];
  need(restarted.sound==track.loop && restarted.position && restarted.position->x==4.f &&
      restarted.voice!=companion && audio.voice_active(restarted.voice),
      "Latched phase 1 did not restart the companion at the last admitted location");
  need(calls==3 && audio.voice_active(*parent),"The failed saved descriptor was called again or retired its parent");
  for(unsigned block=0;block<512 && audio.voices();++block){
    (void)audio.render(1024);
    audio.object_loop_frame(1024.f/48000,refresh);
    audio.update();
  }
  const auto exit=std::ranges::find(submitted,track.end,&MultiplayerAudioSubmission::sound);
  need(audio.voices()==0 && completions.size()==1 && completions[0].status==SdlSoundCompletionStatus::Success &&
      exit!=submitted.end() && std::ranges::count(submitted,track.end,&MultiplayerAudioSubmission::sound)==1 &&
      exit->owner==emitter && exit->position && exit->position->x==4.f,
      "Natural phase 2 lost its saved descriptor location, original exit, or single completion");
}

void delta_radio_schedule(const std::shared_ptr<const Cache>& cache){
  constexpr auto sound=0xfc6b1a37u;
  constexpr auto collection=0x84602213u;
  const auto parent=cache->query_tag({.handle=TagHandle{sound},.group=TagGroup{"snd!"},.require_address=true});
  need(parent && parent->name.ends_with("x05_0060_mir"),"Delta Miranda radio parent fixture changed");
  const auto track=radio_track(cache,collection,11,"radio_default_in");
  need(track.start==0x84642217u && track.loop==0x84652218u && track.end==none,
      "Delta radio-in authored clips changed");
  constexpr std::uint64_t due=2048;
  for(const bool render_during_submission:{false,true}){
    std::vector<MultiplayerAudioSubmission> submitted;
    MultiplayerAudio* output=nullptr;
    MultiplayerAudio audio(cache,0x5821b36du,manual,[&](const auto& packet){
      submitted.push_back(packet);
      if(!render_during_submission)return;
      // The parent PCM has reached the mixer when this observer first runs.
      // Render across each submission while the producer still owns the group.
      need(peak(output->render(256))==0,"Delta radio group sounded before all members were published");
      for(const auto& accepted:submitted){
        const auto position=output->playback_position(accepted.voice);
        need(!position.first_device_frame && !position.first_presentation_frame && position.output_frames==0,
            "Delta radio group consumed frames during partial submission");
      }
    });
    output=&audio;
    if(render_during_submission){
      (void)audio.render(due+256);
      need(audio.presentation_frames()>due,"Delta interleaving control requires an already-due request");
    }
    const auto voice=audio.schedule_impulse(sound,due,1,MultiplayerAudioKind::Impulse,none,0,{},
        MultiplayerAudioEffect{collection,11});
    need(voice && submitted.size()==3 && submitted[0].voice==*voice && submitted[0].sound==sound &&
        submitted[1].sound==track.start && submitted[2].sound==track.loop,
        "Delta radio parent did not submit its authored companion phases");
    if(!render_during_submission)
      need(peak(audio.render(due))==0,"Scheduled Delta radio companion sounded before its parent");
    const auto first_presentation=audio.presentation_frames();
    const auto first_device=audio.mixed_frames();
    if(!render_during_submission)
      need(first_presentation==due,"Delta future-deadline control moved the scheduled presentation frame");
    need(peak(audio.render(4096))>0,"Scheduled Delta radio parent and companion were silent");
    for(const auto& packet:submitted){
      const auto position=audio.playback_position(packet.voice);
      need(position.first_presentation_frame==first_presentation && position.first_device_frame==first_device,
          "Delta parent and companion did not begin on the first common frame after publication");
    }
    audio.stop();
  }
  std::cout<<"PASS authored Delta radio voices share one onset even when the mixer renders during submission\n";
}

void attached_campaign_radio_descriptor(const std::filesystem::path& maps){
  const auto cache=std::make_shared<const Cache>(maps/"03a_oldmombasa.map",maps);
  const auto* sound=cache->query_tag({.group=TagGroup{"snd!"},
      .name="sound\\dialog\\levels\\03_earthcity\\cinematic\\c03_1080_mrs",.require_address=true});
  const auto* collection=cache->query_tag({.group=TagGroup{"sfx+"},.name="sound\\global_fx",.require_address=true});
  need(sound && collection,"Old Mombasa attached radio fixture lost its authored definitions");
  const auto definition=cache->load_sound_variation(sound->datum,0);
  const Bytes cls(definition.sound_class);
  need(std::to_integer<unsigned>(definition.sound[2])==48 && cls.u16(8)==0x00e7 && cls.u16(0xa)==0x0288,
      "Old Mombasa attached radio fixture lost its forced sound class");

  MultiplayerAudio audio(cache,0x5821b36du,manual);
  audio.listeners(std::array<Vec3,1>{{{0,0,0}}});
  constexpr unsigned row=11;
  const auto request=effect_request(0x12du,global_effect(row),Vec3{1,0,0});
  SourceAttachedSoundLocationTu15 attachment{};
  std::copy_n(request.begin()+0xc,attachment.location.size(),attachment.location.begin());
  attachment.location[3]=std::byte{0x11};
  attachment.marker.emplace();
  const auto clock=audio.make_script_sound_clock();
  auto prepared=audio.prepare_script_impulse(clock,sound->datum,policy(),{},fp);
  need(bool(prepared),"Old Mombasa attached radio fixture lost script admission");
  const auto parent=audio.play_prepared_script_impulse(*prepared,1.f,MultiplayerAudioKind::Impulse,0x87650007u,
      0,{},0,{},MultiplayerAudioEffect{collection->datum,row},attachment);
  need(parent && audio.voices()>1,"Old Mombasa attached radio fixture lost its companion");

  unsigned calls{};
  const auto reject=[&](auto,auto,auto,auto where){
    ++calls;
    where[0xf]=std::byte{0x41};
    return false;
  };
  need(SDL_setenv("HALO2_NATIVE_PLAYBACK_EFFECT_TRACE","1",1)==0,"Could not enable the phase dispatch trace");
  const auto frame=[&]{
    std::ostringstream trace;
    struct RestoreOutput {
      std::streambuf* output;
      ~RestoreOutput(){std::cout.rdbuf(output);}
    } restore{std::cout.rdbuf(trace.rdbuf())};
    audio.object_loop_frame(1.f/30,reject);
    return trace.str();
  };
  const auto failed=frame();
  const auto latched=frame();
  need(failed.find(" phase=1 ")==std::string::npos,"Forced class dispatched phase 1 on the failed descriptor frame");
  need(calls==1 && latched.find(" phase=1 ")!=std::string::npos &&
      latched.find(" position=1,0,0")!=std::string::npos && audio.voice_active(*parent),
      "Latched phase 1 lost its last accepted location, active parent, or descriptor latch");
  std::cout<<"PASS Old Mombasa forced class skips only the failed phase-1 frame and retains the admitted location\n";
}

void restored_campaign_radio(const std::filesystem::path& maps){
  struct Cue {const char* map;const char* sound;unsigned row,spatial_row;};
  for(const auto& fixture:std::array{
      Cue{"01b_spacestation.map","sound\\dialog\\levels\\01_spacestation\\cinematic\\x02_0360_ahp",0,2},
      Cue{"04a_gasgiant.map","sound\\dialog\\levels\\04_gasgiant\\cinematic\\c04_1200_soc",8,10}}){
    const auto cache=std::make_shared<const Cache>(maps/fixture.map,maps);
    const auto* sound=cache->query_tag({.group=TagGroup{"snd!"},.name=fixture.sound,.require_address=true});
    const auto* collection=cache->query_tag({.group=TagGroup{"sfx+"},.name="sound\\global_fx",.require_address=true});
    need(sound && collection && cache->load_sound(sound->datum,0,0).channels==1,
        "Original radio control lost its authored mono sound");
    const auto definitions=std::make_shared<const MccSoundEffectDefinitions>(cache);
    const auto classic=definitions->classic_radio_effect(collection->handle(),fixture.row);
    need(classic.has_value(),"Removed MCC radio row did not resolve to the original profile");
    const auto track=cache->load_looping_sound(classic->companion.loop.value).tracks.at(0);
    std::vector<MultiplayerAudioSubmission> submitted;
    MultiplayerAudio audio(cache,0x5821b36du,manual,[&](const auto& packet){submitted.push_back(packet);});
    const auto parent=audio.schedule_impulse(sound->datum,1024,1.f,MultiplayerAudioKind::Impulse,none,0,{},
        MultiplayerAudioEffect{collection->datum,fixture.row});
    need(parent && submitted.size()==3 && submitted[0].voice==*parent && submitted[1].sound==track.start &&
        submitted[2].sound==track.loop,"Restored campaign radio did not submit its authored parent and both opening clips");
    need(submitted[1].pcm_sample_rate==44100 && submitted[2].pcm_sample_rate==44100,
        "Compatible radio phases lost their original 44.1 kHz voice storage");
    const auto parameters=audio.voice_parameters(*parent);
    const auto& filter=parameters.voice_filter;
    need(parameters.effect && filter && filter->mode==SdlSoundFilterMode::Dls2ParaEq &&
        filter->parametric_q==1 && filter->coefficients==std::array<std::uint16_t,4>{0xd540,0x5a9d,0xa546,0xdffa},
        "Restored campaign radio parent lost the original voice filter or DSP send");
    need(peak(audio.render(1024))==0 && peak(audio.render(4096))>0,"Restored campaign radio lost its scheduled audible playback");
    for(const auto& packet:submitted)
      need(audio.playback_position(packet.voice).first_presentation_frame==1024,"Restored radio clips disagreed on the first frame");
    audio.stop();submitted.clear();

    audio.listeners(std::array<Vec3,1>{{{0,0,0}}});
    auto request=effect_request(0x105u,global_effect(fixture.spatial_row),Vec3{1,0,0});
    request[0xd]|=std::byte{1}; // Filter control scales by sqrt(1 - spatial gain).
    request[0x26]=std::byte{0x20};request[0x27]=std::byte{0x80}; // Packed source forward toward the listener.
    const auto spatial=audio.source_impulse(sound->datum,request,MultiplayerAudioKind::Impulse,0);
    need(spatial && submitted.size()==3,"Restored spatial radio did not admit the raw source group");
    const auto near=audio.voice_parameters(*spatial);
    need(near.effect && near.effect->parameters.gain.bits==0 && near.voice_filter &&
        near.voice_filter->coefficients==std::array<std::uint16_t,4>{0,0x8000,0xa546,0},
        "Near radio did not use the original spatial gain and initial filter control");
    audio.emitter(*spatial,{4,0,0});
    const auto away=audio.voice_parameters(*spatial);
    need(away.effect && away.effect->parameters.gain!=near.effect->parameters.gain && away.voice_filter &&
        away.voice_filter->coefficients!=near.voice_filter->coefficients,
        "Spatial radio did not refresh its DSP and hardware filter when the emitter moved");
    audio.stop();
  }
  std::cout<<"PASS Cairo and Gas Giant restored original radio sends, filter words, companion onsets and spatial control changes\n";
  attached_campaign_radio_descriptor(maps);
}

void same_parameters(const SdlSoundVoiceParameters&a,const SdlSoundVoiceParameters&b){
  need(a.relative_rate_bits==b.relative_rate_bits && a.volume_hundredths_db==b.volume_hundredths_db &&
      a.paused==b.paused && a.routes.size()==b.routes.size(),"Core restore lost voice parameters");
  for(unsigned i=0;i<a.routes.size();++i)need(a.routes[i].pcm_channel==b.routes[i].pcm_channel &&
      a.routes[i].output_channel==b.routes[i].output_channel &&
      std::bit_cast<std::uint32_t>(a.routes[i].linear_gain)==std::bit_cast<std::uint32_t>(b.routes[i].linear_gain),
      "Core restore changed route bits");
}
void loop_packet_continuation(const std::shared_ptr<const Cache>&cache,std::uint32_t loop){
  const auto sound=cache->load_looping_sound(loop).tracks.at(0).loop;
  const auto metadata=cache->load_sound_variation(sound);
  const auto center=std::bit_cast<std::int16_t>(Bytes(metadata.pitch_ranges.at(0).interval).u16(0));
  unsigned packets{};std::size_t packet_frames{};
  MultiplayerAudio audio(cache,0x4c173a2bu,manual,[&](const auto&packet){
    if(packet.kind!=MultiplayerAudioKind::Ambient)return;
    need(packet.sound==sound && packet.pitch_range==0 && packet.permutation==0 &&
        packet.rng_before==packet.rng_after,"Selected loop packet reran selection or changed its authored range");
    ++packets;
    packet_frames=packet.frames;
  });
  audio.enroll_continuation();audio.listeners(std::array<Vec3,1>{{{0,0,0}}});
  // This output-port test supplies a selected nonspatial packet. Spatial and
  //layer policy require the actual converted World provider, exercised by
  //the object-loop source-frame regression rather than raw MCC flags here.
  const MultiplayerLoopPacketTu15 input{sound,0x6d0bu,1,0,0,{float(center),-3,1},{}};
  auto invalid=input;invalid.permutation=unsigned(metadata.permutations.size());
  rejects([&]{(void)audio.play_loop_packet(invalid);},"selected authored permutation",
      "Invalid loop permutation created native playback");
  invalid=input;invalid.parameters.pitch_cents=std::numeric_limits<float>::quiet_NaN();
  rejects([&]{(void)audio.play_loop_packet(invalid);},"finite authored pitch/gain",
      "Nonfinite loop input reached native playback");
  need(audio.voices()==0 && packets==0,"Rejected loop input allocated or submitted a native voice");
  const auto original=audio.play_loop_packet(input,audio.presentation_frames()+3000);
  need(bool(original) && packets==1,"Selected loop packet did not reach actual retained SDL output");
  need(audio.loop_packet_accepts_input(*original) && audio.queue_loop_packet(*original,0) && packets==2,
      "Second selected permutation did not reach the retained native stream");
  need(!audio.loop_packet_accepts_input(*original) && !audio.queue_loop_packet(*original,0) && packets==2,
      "Full native loop queue consumed another selected permutation");
  audio.loop_packet_parameters(*original,{float(center)+1200,-12,.5f});
  const auto parameters=audio.voice_parameters(*original);
  const auto prefix_frames=3000+std::size_t(std::ceil(double(packet_frames)/std::bit_cast<float>(parameters.relative_rate_bits)))+32;
  const auto saved=audio.checkpoint();const auto expected=audio.render(prefix_frames);audio.update();
  need(std::ranges::any_of(expected,[](float sample){return std::abs(sample)>0;}),
      "Actual loop packet continuity control consumed only silence");
  auto replacement=audio.prepare_restore(saved);const auto target=replacement.voice(*original);
  need(bool(target),"Actual loop packet receipt has no prepared target");
  {auto held=audio.hold_publication(replacement);need(publish(audio,replacement,held),"Loop packet publication failed");}
  same_parameters(parameters,audio.voice_parameters(*target));
  rejects([&]{audio.loop_packet_parameters(*original,input.parameters);},"stale or foreign",
      "Loop packet source receipt survived publication");
  same_pcm(expected,audio.render(prefix_frames));
  // This also proves that the restored voice retained its loop-packet kind.
  if(audio.voice_active(*target))audio.loop_packet_parameters(*target,input.parameters);
  audio.update();audio.stop();need(audio.voices()==0,"Loop packet restore/stop retained a native voice");
  unsigned completions{};std::optional<SdlSoundCompletionStatus> status;
  const auto queued=audio.play_loop_packet(input,audio.presentation_frames()+48000,[&](const auto&completion){
    ++completions;status=completion.status;
  });
  need(bool(queued),"Native loop packet completion control was rejected");
  need(audio.queue_loop_packet(*queued,0),"Completion control did not queue its second actual packet");
  const auto rate=std::bit_cast<float>(audio.voice_parameters(*queued).relative_rate_bits);
  const auto plain_volume=audio.voice_parameters(*queued).volume_hundredths_db;
  // The nominal 48 kHz rate differs slightly from the quantized native
  // pitch step. Render toward the middle of the second packet and verify
  // the actual source cursor crossed only the first boundary.
  const double first_packet=double(packet_frames);
  const auto partial=std::size_t(std::ceil(1.5*first_packet/rate));
  (void)audio.render(48000+partial);audio.update();
  need(audio.voice_active(*queued) && completions==0 && audio.loop_packet_accepts_input(*queued),
      "First packet completion retired its still-playing native loop stream");
  const auto source_frames=audio.playback_position(queued->id()).source_frames;
  need(source_frames>=first_packet && source_frames<2*first_packet,
      "Loop packet completion control did not cross exactly one authored packet");
  audio.stop_voice(*queued);audio.stop();
  need(completions==1 && status==SdlSoundCompletionStatus::Flushed,
      "Loop packet did not report its single actual flushed completion");
  const auto ordinary=audio.play_impulse_receipt(sound);
  need(bool(ordinary),"Loop packet type control lacks an ordinary actual voice");
  rejects([&]{audio.loop_packet_parameters(*ordinary,input.parameters);},"actual loop packet voice",
      "An ordinary impulse acquired loop-packet parameter ownership");
  audio.stop();
  const auto fade_ms=std::max(1u,std::min(100u,unsigned(double(packet_frames)/rate/192.)));
  auto fading=input;fading.fade_in_seconds=float(fade_ms)/1000.f;
  const auto rising=audio.play_loop_packet(fading);
  const auto first_volume=rising?audio.voice_parameters(*rising).volume_hundredths_db:0;
  if(!rising || first_volume>=plain_volume)throw std::runtime_error("Initial loop fade first="+
      std::to_string(first_volume)+" plain="+std::to_string(plain_volume)+" ms="+std::to_string(fade_ms)+
      " frames="+std::to_string(packet_frames)+" rate="+std::to_string(rate));
  (void)audio.render(fade_ms*24u);audio.update();
  need(audio.voice_active(*rising),"Rising loop fade retired live PCM");
  (void)audio.render(fade_ms*24u+96u);audio.update();
  need(audio.voice_active(*rising) && audio.voice_parameters(*rising).volume_hundredths_db==plain_volume,
      "Completed loop fade-in did not retain its actual output");
  audio.stop();
  MultiplayerAudio foreign(cache,0x1934,manual);foreign.enroll_continuation();
  const auto other=foreign.play_loop_packet(input);
  need(bool(other),"Foreign receipt control has no actual packet");
  rejects([&]{audio.loop_packet_parameters(*other,input.parameters);},"stale or foreign",
      "A foreign loop packet receipt acquired this output port");
  foreign.stop();
}
void continuation(const std::shared_ptr<const Cache>&cache,std::uint32_t sound,std::uint32_t loop){
  std::vector<MultiplayerAudioSubmission> submitted;
  MultiplayerAudio audio(cache,0x651d83f1,manual,[&](const auto&p){submitted.push_back(p);});
  audio.enroll_continuation();audio.listeners(std::array<Vec3,1>{{{0,0,0}}});audio.master_volume(.625f);
  std::array<float,sound_class_count> gains{};gains.fill(-4.f);audio.class_gains(gains);
  const auto spatial=audio.play_impulse_at_receipt(sound,{0,0,0});need(bool(spatial),"Actual spatial continuation cue unavailable");
  const auto scheduled=audio.schedule_impulse_receipt(sound,audio.presentation_frames()+3000);
  need(bool(scheduled),"Actual scheduled continuation cue unavailable");
  const auto loops=audio.interface_loop_receipts(loop,0x6d07,0);need(loops.size()==1,"Actual continuation loop membership differs");
  const std::array<MultiplayerAmbientTarget,1> ambient{{{loop,0,.75f,-6.f,.25f}}};
  audio.ambient(ambient,.05f);
  (void)audio.render(137);audio.update();audio.paused(true);
  const auto before_position=audio.playback_position(*spatial);const auto before_parameters=audio.voice_parameters(*spatial);
  const auto cp=audio.checkpoint();need(cp.voices()==4,"Core checkpoint lost actual stream census");
  struct Branch {std::vector<float> pcm;std::vector<MultiplayerAudioSubmission> packets;MultiplayerAudio::VoiceReceipt created;};
  const auto branch=[&]{
    Branch result;const auto first=submitted.size();audio.ambient(ambient,.1f);
    auto samples=audio.render(257);need(peak(samples)==0,"Restored global pause did not retain actual silence");
    result.pcm.insert(result.pcm.end(),samples.begin(),samples.end());audio.paused(false);
    samples=audio.render(511);result.pcm.insert(result.pcm.end(),samples.begin(),samples.end());audio.update();
    const auto created=audio.play_impulse_receipt(sound,.8f);need(bool(created),"Post-cut genuine typed cue unavailable");result.created=*created;
    unsigned loop_packets=0;
    for(unsigned n=0;n<512 && loop_packets<3;++n){
      samples=audio.render(4096);(void)peak(samples);result.pcm.insert(result.pcm.end(),samples.begin(),samples.end());audio.update();
      loop_packets=0;for(std::size_t k=first;k<submitted.size();++k)if(submitted[k].kind==MultiplayerAudioKind::Shield)++loop_packets;
    }
    need(loop_packets>=3,"Actual restored loop did not resubmit bounded PCM");
    result.packets.assign(submitted.begin()+std::ptrdiff_t(first),submitted.end());audio.stop();return result;
  };
  const auto original=branch();need(peak(original.pcm)>0,"Core continuation reference branch was silent");
  audio.master_volume(.125f);gains.fill(-27.f);audio.class_gains(gains);audio.listeners(std::array<Vec3,1>{{{40,3,1}}});
  auto first=audio.prepare_restore(cp);auto sibling=audio.prepare_restore(cp);
  const auto first_identity=first.identity();const auto sibling_identity=sibling.identity();
  need(first.matches(first_identity) && !first.matches(sibling_identity),"Core preparations share authority");
  const auto doomed=first.voice(*spatial);const auto restored=sibling.voice(*spatial);
  need(doomed && restored && !doomed->same(*restored),"Sibling Core target record was reused");
  need(!audio.voice_active(*restored),"Prospective Core receipt mutated the old branch");
  first=MultiplayerAudio::PreparedReplacement{};
  const auto physical=audio.mixed_frames();
  {
    auto held=audio.hold_publication(sibling);
    need(audio.ready(sibling,held),"Core full target refused unchanged actual source");
    worker([&]{need(!audio.ready(sibling,held),"Foreign Core ready admitted callback ownership");});
    rejects([&]{audio.update();},"held","Ordinary Core method reentered held callback exclusion");
    need(publish(audio,sibling,held),"Core full target did not publish");
    need(sibling.published() && sibling.matches(sibling_identity),"Core published witness is not exact");
    need(!audio.commit(sibling,held),"Core target committed twice");
  }
  need(audio.mixed_frames()==physical,"Core publication rewound physical frames");
  need(!audio.voice_active(*spatial) && !audio.voice_active(*doomed) && !audio.voice_active(original.created),
      "Old/canceled Core receipt revived after reused logical IDs");
  need(audio.voice_active(*restored),"Actual restored Core receipt was not installed");
  rejects([&]{audio.stop_voice(spatial->id());},"raw voice mutation","Legacy raw ID regained restored mutation authority");
  rejects([&]{audio.stop_voice(*spatial);},"stale or foreign","Old Core receipt stopped restored playback");
  same_parameters(before_parameters,audio.voice_parameters(*restored));
  const auto position=audio.playback_position(*restored);
  need(position.source_frames==before_position.source_frames && position.output_frames==before_position.output_frames &&
      position.first_device_frame==before_position.first_device_frame && !position.first_resumed_device_frame &&
      position.publication_epoch>before_position.publication_epoch,"Core restore invented/omitted consumption history");
  const auto replay=branch();same_pcm(original.pcm,replay.pcm);
  need(!original.created.same(replay.created) && original.created.id()==replay.created.id(),"Restored Core reused fresh packet-owner record");
  need(original.packets.size()==replay.packets.size(),"Core restore changed selection event count");
  for(unsigned i=0;i<original.packets.size();++i){const auto&a=original.packets[i];const auto&b=replay.packets[i];
    need(a.sound==b.sound && a.voice==b.voice && a.permutation==b.permutation && a.pitch_range==b.pitch_range &&
        a.frames==b.frames && a.rng_before==b.rng_before && a.rng_after==b.rng_after && a.source_pitch_bits==b.source_pitch_bits,
        "Core restore changed authored RNG/permutation/packet counters");}
  auto stale=audio.prepare_restore(cp);const auto identity=stale.identity();audio.master_volume(.4f);
  need(!stale.matches(identity),"Core producer mutation retained preparation authority");
  rejects([&]{(void)audio.hold_publication(stale);},"stale","Core held a revision-stale target");
  auto canceled=audio.prepare_restore(cp);
  {auto held=audio.hold_publication(canceled);canceled=MultiplayerAudio::PreparedReplacement{};
    need(!audio.ready(canceled,held),"Canceled wrapper published its still-held image");}
}
void script_continuation(const std::shared_ptr<const Cache>&cache,std::uint32_t sound,bool retire_previous){
  MultiplayerAudio audio(cache,0x128c38,manual);audio.enroll_continuation();auto clock=audio.make_script_sound_clock();
  auto first=audio.prepare_script_impulse(clock,sound,policy(),{},fp);need(bool(first),"Initial script continuation admission unavailable");
  const auto old=audio.play_prepared_script_impulse(*first,1,MultiplayerAudioKind::Impulse,none,0,{},audio.presentation_frames()+96000);
  need(bool(old),"Initial genuine script continuation packet unavailable");
  std::optional<SourceScriptSoundClockVoice64Tu15> previous;
  auto pending=audio.prepare_script_impulse(clock,sound,policy(),[&](const auto&voice){
    need(bool(voice),"Repeated script admission lost actual previous voice");previous=voice;
    if(retire_previous)audio.stop();else need(audio.request_script_stop(*voice),"Active previous script voice lost its fade");
  },fp);
  need(pending && previous,"Actual mixed previous/pending script graph unavailable");
  const auto rows=clock->rows();const auto cp=audio.checkpoint();need(cp.voices()==(retire_previous?0:1),"Core invented or omitted prior script stream");
  need(audio.play_prepared_script_impulse(*pending).has_value(),"Future pending script branch failed genuine PCM");audio.stop();
  auto prepared=audio.prepare_restore(cp);auto target=prepared.script(*pending);need(bool(target),"Pending external script caller was not remapped");
  need(!prepared.script(*pending),"Pending script target was issued to two cancel-owning callers");
  {auto held=audio.hold_publication(prepared);need(audio.ready(prepared,held),"Mixed script target was not ready");
    rejects([&]{clock->reset();},"unavailable","Ordinary clock reset crossed held producer fence");
    rejects([&]{(void)clock->rows();},"unavailable","Ordinary clock query crossed held producer fence");
    need(audio.ready(prepared,held),"Rejected held clock calls changed the prepared witness");
    need(publish(audio,prepared,held),"Mixed script target did not publish");}
  need(clock->rows()==rows,"Core/clock publication changed complete16 metadata rows");
  rejects([&]{audio.play_prepared_script_impulse(*pending);},"another Audio owner","Old pending script wrapper regained authority");
  rejects([&]{audio.request_script_stop(*previous);},"actual Audio owner","Old previous script receipt regained authority");
  (void)audio.render(48000);audio.update();
  need(clock->rows()==rows,"Previous script retirement cleared replacement pending metadata");
  need(audio.play_prepared_script_impulse(*target).has_value(),"Fresh pending wrapper failed once-only actual PCM publication");
  rejects([&]{audio.play_prepared_script_impulse(*target);},"stale clock generation","Fresh script wrapper published twice");
  need(consume(audio)>0,"Restored script branch produced no genuine nonzero PCM");
}
void held_owner_retirement(const std::shared_ptr<const Cache>&cache,std::uint32_t sound){
  const auto initialized=SDL_WasInit(SDL_INIT_AUDIO);
  auto audio=std::make_unique<MultiplayerAudio>(cache,73,manual);audio->enroll_continuation();
  need(bool(audio->play_impulse_receipt(sound)),"Owner-retirement genuine packet unavailable");
  auto cp=audio->checkpoint();auto prepared=audio->prepare_restore(cp);const auto identity=prepared.identity();
  {auto held=audio->hold_publication(prepared);audio.reset();
    need(!prepared.matches(identity) && !prepared.published(),"Dead public Core retained publication authority");}
  need(SDL_WasInit(SDL_INIT_AUDIO)==initialized,"Held owner death retained native device initialization");
  worker([p=std::move(prepared),saved=std::move(cp)]()mutable{p=MultiplayerAudio::PreparedReplacement{};saved=MultiplayerAudio::Checkpoint{};});
}
void script_cancellation(const std::shared_ptr<const Cache>&cache,std::uint32_t sound){
  MultiplayerAudio audio(cache,0x528,manual);audio.enroll_continuation();auto clock=audio.make_script_sound_clock();
  unsigned empty_stops=0;
  const auto actual_stop=[&](const std::optional<SourceScriptSoundClockVoice64Tu15>&voice){
    if(voice)need(audio.request_script_stop(*voice),"Repeated cancellation admission lost its actual previous voice");
    else ++empty_stops;
  };
  auto pending=audio.prepare_script_impulse(clock,sound,policy(),{},fp);need(bool(pending),"Cancellation control lacks genuine pending admission");
  const auto saved=audio.checkpoint();
  auto canceled=audio.prepare_restore(saved);auto target=canceled.script(*pending);need(bool(target),"Prospective cancellation target unavailable");
  worker([p=std::move(target)]()mutable{p.reset();});
  {auto held=audio.hold_publication(canceled);need(!audio.ready(canceled,held) && !audio.begin_commit(canceled,held),
      "Canceled prospective wrapper retained a sealed pending image");}
  auto source_stale=audio.prepare_restore(saved);
  worker([p=std::move(pending)]()mutable{p.reset();});
  {auto held=audio.hold_publication(source_stale);need(!audio.ready(source_stale,held),
      "Actual current wrapper cancellation did not stale Core preparation");}
  // The retained checkpoint is still a genuine historical pending image.
  audio.update();
  pending=stage("script cancellation second admission",[&]{return audio.prepare_script_impulse(clock,sound,policy(),actual_stop,fp);});need(bool(pending),"Second cancellation admission unavailable");
  const auto rows=clock->rows();const auto second=audio.checkpoint();auto reserved=audio.prepare_restore(second);
  target=reserved.script(*pending);need(bool(target),"Reserved prospective wrapper unavailable");
  const auto identity=reserved.identity();
  {auto held=audio.hold_publication(reserved);need(audio.begin_commit(reserved,held),"Exact Core intent did not reserve");
    worker([p=std::move(target)]()mutable{p.reset();});
    need(audio.ready(reserved,held) && reserved.matches(identity),"Late cancellation changed the reserved target before publication");
    need(publish(audio,reserved,held) && reserved.published(),"Reserved target failed after prospective cancellation");}
  need(!reserved.published(),"Released cancellation reservation hid a genuine producer request");
  audio.update();need(audio.voices()==0,"Deferred pending cancellation invented playback");
  need(clock->rows()==rows,"Failure retirement changed the original clock metadata policy");
  auto again=stage("script cancellation abort admission",[&]{return audio.prepare_script_impulse(clock,sound,policy(),actual_stop,fp);});need(bool(again),"Abort-intent admission unavailable");
  need(empty_stops==2,"Repeated actual metadata rows did not exercise their empty-voice stop owner");
  const auto last=audio.checkpoint();auto aborted=audio.prepare_restore(last);const auto abort_identity=aborted.identity();
  {auto held=audio.hold_publication(aborted);need(audio.begin_commit(aborted,held),"Abort control did not reserve intent");}
  need(!aborted.matches(abort_identity),"Unpublished intent survived held scope retirement");
  need(audio.play_prepared_script_impulse(*again).has_value(),"Aborted target disturbed the actual current pending branch");
  need(consume(audio)>0,"Abort control lost actual current MCC PCM");
}
void callback_owner_retirement(const std::shared_ptr<const Cache>&cache,std::uint32_t sound,std::uint32_t loop,bool enrolled){
  const auto initialized=SDL_WasInit(SDL_INIT_AUDIO);bool armed=false,removed=false,pending_at_removal=false;unsigned completed=0;
  std::optional<MultiplayerAudio::Voice> pending;
  std::optional<SdlSoundCompletionStatus> completion_status;
  std::unique_ptr<MultiplayerAudio> audio;
  audio=std::make_unique<MultiplayerAudio>(cache,0x74,manual,[&](const auto&){
    if(armed){armed=false;removed=true;
      pending_at_removal=pending && audio->voice_active(*pending) &&
        !audio->playback_position(*pending).first_device_frame;
      audio.reset();}
  });
  if(enrolled)audio->enroll_continuation();
  pending=audio->schedule_impulse(sound,std::uint64_t(512)*4096+1,1,MultiplayerAudioKind::Impulse,none,0,
      [&](const auto&packet){++completed;completion_status=packet.status;});
  need(pending.has_value(),
      "Callback-owner control lacks genuine one-shot completion");
  need(audio->interface_loop(loop,0x6d08,0).size()==1,"Callback-owner control lacks genuine loop");armed=true;
  for(unsigned i=0;i<512 && audio;++i){(void)audio->render(4096);audio->update();}
  need(removed && pending_at_removal && !audio && completed==1 && completion_status==SdlSoundCompletionStatus::Flushed,
      "Observer owner retirement lost or repeated pending actual flushed completion");
  need(SDL_WasInit(SDL_INIT_AUDIO)==initialized,"Observer retirement leaked the actual SDL endpoint");
}

}
int main(int argc,char**argv){try{
  if(argc==2 && std::string_view(argv[1])=="--owner-preflight"){preflight();std::cout<<"PASS Core rejects null retaining owner before SDL\n";return 0;}
  need(argc==3,"Use --owner-preflight, --mcc LOCKOUT_MAP, --radio-lockout LOCKOUT_MAP, --radio-delta DELTA_MAP or --radio-campaign MAPS");
  const std::string_view mode=argv[1];
  if(mode=="--radio-campaign"){restored_campaign_radio(argv[2]);return 0;}
  need(mode=="--mcc" || mode=="--radio-lockout" || mode=="--radio-delta","Unknown Core test mode");
  const std::filesystem::path map=argv[2];need(map.is_absolute() && std::filesystem::is_regular_file(map),"Explicit MCC map must be an existing absolute file");
  auto cache=std::make_shared<const Cache>(map);need(cache->is_mcc(),"Core fixture requires MCC-only runtime resources");
  if(mode=="--radio-delta"){delta_radio_schedule(cache);return 0;}
  preflight();const auto sound=impulse(*cache);
  stage("raw effect request",[&]{source_effect_request(cache,sound);});
  if(mode=="--radio-lockout"){
    stage("radio parent admission",[&]{radio_parent_admission(cache,sound);});
    stage("radio parent retirement",[&]{radio_parent_retirement(cache,sound);});
    stage("attached radio descriptor",[&]{attached_radio_descriptor(cache,sound);});
    return 0;
  }
  stage("TU1.5 source priority",[&]{source_priority(cache,sound);});
  const auto turf=map.parent_path()/"turf.map";
  if(std::filesystem::is_regular_file(turf))
    stage("TU1.5 Turf device priority",[&]{turf_device_priority(turf);});
  owners(map,cache);legacy_and_enrollment(cache,sound);
  equal(ordinary(cache,sound,false),ordinary(cache,sound,true));failed_observer(cache,sound);
  need(script_fade(cache,sound,false)==script_fade(cache,sound,true),"Enrollment changed logical fade behavior before restoration");
  const auto loop=loop_sound(*cache);need(looping(cache,loop,false)==looping(cache,loop,true),"Enrollment changed actual loop permutation/packet behavior");
  stage("loop packet continuation",[&]{loop_packet_continuation(cache,loop);});
  stage("PCM suffix",[&]{continuation(cache,sound,loop);});stage("active previous script",[&]{script_continuation(cache,sound,false);});stage("retired previous script",[&]{script_continuation(cache,sound,true);});stage("held owner retirement",[&]{held_owner_retirement(cache,sound);});
  stage("script cancellation",[&]{script_cancellation(cache,sound);});stage("legacy callback retirement",[&]{callback_owner_retirement(cache,sound,loop,false);});stage("enrolled callback retirement",[&]{callback_owner_retirement(cache,sound,loop,true);});
  std::cout<<"PASS genuine MCC Core local continuation: retaining Cache, invalid aliases, legacy foreign producer, creator/reentry/pending guards, pre-emplace observation, exact PCM/RNG/completion, failure cleanup, actual loops, typed script and logical fade\n";
  std::cout<<"LIMIT local Core/clock continuation only; native target-World binding, aggregate companion adoption, physical audibility and complete M04 readiness remain open; fixed script policy is a lifetime control\n";return 0;
}catch(const std::exception&error){std::cerr<<error.what()<<'\n';return 1;}}
