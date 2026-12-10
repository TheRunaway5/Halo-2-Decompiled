#include "halo2/multiplayer_audio.hpp"
#include "halo2/audio.hpp"
#include "halo2/mcc_sound_metadata_publication.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <iostream>
#include <stdexcept>
using namespace halo2;
namespace {
void check(bool value,const char* reason){if(!value)throw std::runtime_error(reason);}
template<class F>void rejects(F&& operation,const char* reason){bool rejected=false;
  try{operation();}catch(const FormatError&){rejected=true;}check(rejected,reason);}
std::uint32_t sound(const Cache& cache,const std::string& name){
  for(const auto& tag:cache.tags())if(tag.group=="snd!" && tag.name==name)return tag.datum;
  throw std::runtime_error("Actual Banshee phase resource is absent: "+name);
}
void same_pcm(const std::vector<float>& a,const std::vector<float>& b){
  check(a.size()==b.size(),"Phase continuation changed mixed extent");
  for(unsigned n=0;n<a.size();++n)check(std::bit_cast<std::uint32_t>(a[n])==std::bit_cast<std::uint32_t>(b[n]),
      "Phase continuation changed consumed PCM bits");
}
}
int main(int argc,char** argv)try{
  if(argc==2 && !*argv[1])return 77;
  if(argc!=2)throw std::runtime_error("Supply actual prepared MCC Coagulation map");
  auto cache=std::make_shared<const Cache>(argv[1]);check(cache->is_mcc(),"Phase fixture requires actual MCC resources");
  const auto a=sound(*cache,"sound\\vehicles\\banshee\\banshee_boost_left\\track1\\in");
  const auto b=sound(*cache,"sound\\vehicles\\banshee\\banshee_boost_left\\track1\\loop");
  const auto different=sound(*cache,"sound\\vehicles\\banshee\\banshee_multi_eng_left\\b_engine_left\\loop");
  const auto a_encoded=cache->load_sound(a,0,0),b_encoded=cache->load_sound(b,0,0);
  check(a_encoded.codec==1 && b_encoded.codec==1 && a_encoded.sample_rate==b_encoded.sample_rate,
      "Actual Banshee phase fixture lost its common Xbox ADPCM format");
  for(const bool native_storage:{false,true}){
    const auto decode=native_storage?decode_xbox_adpcm_native:decode_sound;
    const auto first=decode(a_encoded),next=decode(b_encoded);
    unsigned packets{};std::uint64_t id{};
    MultiplayerAudio audio(cache,0x3a918c2bu,{SdlSoundPlatformConfiguration::Delivery::Manual,256,{}},
        [&](const auto& event){
          check(event.permutation==0 && event.pitch_range==0 && event.rng_before==event.rng_after,
              "Selected phase output reran its controller selection");
          if(!id)id=event.voice;check(event.voice==id,"Phase output recreated its actual native stream");
          check(event.pcm_sample_rate==first.rate,"Phase queue changed its authored sample storage rate");
          check(event.sound==(packets%2?b:a),"Phase output selected a different authored sound");++packets;
        });
    audio.enroll_continuation();
    const auto metadata=MccSoundMetadataPublication::create(cache);
    audio.bind_native_loop_metadata(metadata);
    MultiplayerLoopPacketTu15 input{a,0xffffffffu,0,0,0,{300,-3,1},{}};
    if(native_storage)input.native_pcm_rate=first.rate;
    const auto voice=audio.play_loop_packet(input,audio.presentation_frames()+1024);
    check(voice && packets==1,"Initial actual phase PCM was not submitted");
    rejects([&]{audio.bind_native_loop_metadata(metadata);},"Active loop voice admitted immutable metadata rebind");
    const auto parameters=audio.voice_parameters(*voice);
    rejects([&]{audio.queue_loop_packet_phase(*voice,different,0,0);},
        "Differing phase controls were silently substituted");
    check(audio.voice_active(*voice) && audio.voices()==1 && packets==1,
        "Rejected phase changed its actual playback owner");
    check(audio.queue_loop_packet_phase(*voice,b,0,0) && packets==2,
        "Following phase did not reach the same actual stream");
    check(!audio.queue_loop_packet_phase(*voice,b,0,0) && packets==2,
        "Full phase queue consumed a third selected packet");
    (void)audio.render(2048);
    check(audio.playback_position(*voice).output_frames>0,"Phase prefix consumed no actual PCM");
    const auto checkpoint=audio.checkpoint();
    check(parameters.native.has_value(),"Converted phase fixture lacks its authored pitch register");
    const auto pitch=parameters.native->pitch;
    const auto native_step=std::floor(std::exp2(pitch/4096.0)*65536.0)/65536.0;
    const auto storage_step=native_step*first.rate/parameters.native->sample_rate;
    const auto frames=first.frames()+next.frames();
    const auto expected_output_frames=std::uint64_t(std::ceil(double(frames)/storage_step));
    const auto remaining=std::size_t(expected_output_frames)+2048;
    const auto expected=audio.render(remaining);
    const auto position=audio.playback_position(*voice);
    const double expected_source_frames=double(frames)*48000.0/first.rate;
    if(position.output_frames!=expected_output_frames ||
        std::abs(position.source_frames-expected_source_frames)>=.00001)
      throw std::runtime_error("Phase queue frame count differs: output "+std::to_string(position.output_frames)+
          "/"+std::to_string(expected_output_frames)+", source "+std::to_string(position.source_frames)+
          "/"+std::to_string(expected_source_frames)+", pitch register "+std::to_string(pitch));
    check(std::ranges::any_of(expected,[](float v){return v!=0;}),"Phase suffix contains only silence");
    audio.update();check(!audio.voice_active(*voice),"Completed phase stream did not retire");
    auto replacement=audio.prepare_restore(checkpoint);const auto target=replacement.voice(*voice);
    check(bool(target),"Phase checkpoint lost its retained stream");
    {auto held=audio.hold_publication(replacement);check(audio.begin_commit(replacement,held) &&
        audio.commit(replacement,held),"Phase publication failed");}
    rejects([&]{audio.queue_loop_packet_phase(*voice,b,0,0);},"Retired phase receipt survived publication");
    same_pcm(expected,audio.render(remaining));audio.update();audio.stop();
  }
  std::cout<<"PASS actual Banshee phase PCM: same native stream, two-slot backpressure, no underrun, exact restored suffix at both storage rates\n"
      <<"LIMIT native output-port control with actual immutable converted metadata; source phase/synchronization ownership and launcher gameplay are separate\n";
  return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
