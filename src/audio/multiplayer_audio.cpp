#include "halo2/multiplayer_audio.hpp"
#include "halo2/sound_i3dl2_tu15.hpp"
#include "halo2/menu_music.hpp"
#include "halo2/sound_driver_parameters.hpp"
#include "halo2/sound_variation.hpp"
#include "halo2/sound_spatial.hpp"
#include "halo2/sound_direct_route_tu15.hpp"
#include "halo2/sound_fade.hpp"
#include "halo2/mcc_sound_variation_provider.hpp"
#include "audio/mcc_sound_variation_provider_internal.hpp"
#include "halo2/mcc_sound_metadata_publication.hpp"
#include "halo2/mcc_script_sound_world_access.hpp"
#include "halo2/effect_audio_auxiliary.hpp"
#include "halo2/source_tag_metadata.hpp"
#include "halo2/source_loop_track_control_tu15.hpp"
#include "halo2/source_loop_detail_control_tu15.hpp"
#include "halo2/source_loop_phased_output_tu15.hpp"
#include "halo2/source_loop_combined_listener_tu15.hpp"
#include "halo2/source_sound_doppler_tu15.hpp"
#include "halo2/source_sound_hrtf_tu15.hpp"
#include "halo2/source_sound_voice_priority_tu15.hpp"
#include "halo2/math.hpp"
#include "halo2/mcc_mono_distortion_definition.hpp"
#include <algorithm>
#include <atomic>
#include <thread>
#include <bit>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <iostream>
#include <exception>
#include <limits>
#include <map>
#include <set>
#include <sstream>
#include <utility>

namespace halo2 {
bool plays_in_classic_audio(const Cache &cache,std::uint32_t sound) {
  if(sound==null_datum)return false;
  if(!cache.is_mcc())return true;
  const auto *tag=cache.query_tag({.handle=TagHandle{sound},
      .group=TagGroup::from_string("snd!"),.require_address=true,.minimum_size=28});
  if(!tag)throw FormatError("Classic playback lost its resident MCC sound record");
  // MCC snd! bit 11 is Play Only In Remastered Mode.
  return !(Bytes(cache.read_tag_bytes(tag->address,28)).u16(0)&0x800u);
}
namespace {
constexpr auto none=0xffffffffu;
void validate_loop_packet_parameters(const MultiplayerLoopPacketParametersTu15&);
struct ScriptCancellationDomain {
  enum class Life {Live,Prospective,Retired};
  std::atomic<Life> life{Life::Live};
  std::atomic<std::uint64_t> requests{0}; // Low bit is a publication reservation.
  std::atomic<unsigned> active{0};
  explicit ScriptCancellationDomain(Life value=Life::Live):life(value){}
  static std::uint64_t next(std::uint64_t value)noexcept{
    const auto limit=UINT64_MAX-(value&1u?0u:1u);return value>=limit-2?limit:value+2;
  }
  void note()noexcept{
    auto value=requests.load();while(!requests.compare_exchange_weak(value,next(value))){}
  }
  bool reserve(std::uint64_t value)noexcept{
    if((value&1u) || value>=UINT64_MAX-2 || !requests.compare_exchange_strong(value,value|1u))return false;
    if(active.load()){release();return false;}return true;
  }
  void release()noexcept{requests.fetch_and(~std::uint64_t(1));}
};
struct ScriptAudioEpoch {
  std::atomic_bool alive{true};
  const std::thread::id thread=std::this_thread::get_id();
};
std::int16_t short_at(const Bytes &b,std::size_t at){return std::bit_cast<std::int16_t>(b.u16(at));}
float pin(float x,float lo,float hi){return lo>x?lo:x>hi?hi:x;}
float disk_distance(const BspAtmosphere &b,unsigned index,Vec3 point){
  const auto &d=b.portals.at(index);const auto &p=b.planes.at(d.plane);
  const Vec3 normal{p[0],p[1],p[2]};auto offset=point-d.center;
  const float distance=dot(normal,offset);const auto projection=normal*distance;
  offset=offset-projection;const auto height=dot(projection,normal),squared=dot(offset,offset);
  if(d.radius*d.radius>=squared)return std::abs(height);
  const float radial=std::sqrt(squared)-d.radius;
  return std::sqrt(radial*radial+height*height);
}
float travel(const MultiplayerAudioBsp &b,int a,int z){
  if(a==z)return 0;
  if(a>z)std::swap(a,z);
  if(a<0 || z<0 || std::size_t(z)>=b.clusters.size())throw FormatError("Ambient cluster pair outside BSP");
  const auto index=(b.clusters.size()-1)*std::size_t(a)-(std::size_t(a)+1)*std::size_t(a)/2+std::size_t(z)-1;
  const auto value=b.pair_distances.at(index);
  if(!b.encoded_distances)return float(value&127)*(256.f/127.f);
  if(!value)return 0;
  if(value==255)return 256;
  return (float(value-1)*(1.f/253.f))*(b.distance_upper-b.distance_lower)+b.distance_lower;
}
float path_gain(float distance,float range){
  range=range>.001f?range:.001f;
  const float t=pin((distance-range)/(0.f-range),0,1);
  const float blend=pin(t*t*3.f-t*t*t*2.f,0,1);
  const auto floor=sound_db_to_linear(-64);
  return sound_linear_to_db((1.f-floor)*blend+floor);
}
// Original13DE30/13E0E0. Keep its tie ordering, including invalid palettes:
// equal-distance palette order is observable when only two tags are retained.
void palette_sort(std::vector<unsigned> &order,std::span<const float> distance,
                  std::ptrdiff_t lo,std::ptrdiff_t hi){
  if(hi<=lo)return;
  const auto compare=[&](unsigned a,unsigned b){return distance[a]>distance[b];};
  if(hi-lo+1<=8){
    for(auto end=hi;end>lo;--end){auto maximum=lo;
      for(auto p=lo+1;p<=end;++p)if(compare(order[p],order[maximum]))maximum=p;
      std::swap(order[maximum],order[end]);}
    return;
  }
  std::swap(order[lo+(hi-lo+1)/2],order[lo]);
  auto lower=lo,upper=hi+1;
  for(;;){do{++lower;}while(lower<=hi&&!compare(order[lower],order[lo]));
    do{--upper;}while(upper>lo&&!compare(order[lo],order[upper]));
    if(upper<lower)break;
    std::swap(order[lower],order[upper]);}
  std::swap(order[lo],order[upper]);
  palette_sort(order,distance,lo,upper-1);palette_sort(order,distance,lower,hi);
}
}

MultiplayerAudioBsp Cache::load_multiplayer_audio_bsp(std::size_t index)const {
  if(index>=bsps_.size())throw FormatError("Audio BSP outside scenario");
  const auto &bsp=bsps_[index];const Bytes file(cache_bytes()),b(file.slice(bsp.file_offset,bsp.size));
  
  MultiplayerAudioBsp out;
  const auto [palettes,p]=TagAddressSpace(b, bsp.memory_address).block(16+0xd4, 0x64, 0x100000);
  for(std::size_t i=0;i<palettes;++i){const auto at=p+i*0x64;
    out.palette.push_back({b.u32(at+0x24),b.u32(at+0x2c),b.u32(at+0x48),
      b.f32(at+0x44),b.f32(at+0x4c),b.f32(at+0x50),b.f32(at+0x54),b.f32(at+0x58)});
  }
  if(palettes>64)throw FormatError("Original ambient palette exceeds 64 slots");
  const auto [clusters,c]=TagAddressSpace(b, bsp.memory_address).block(16+0x9c, 0xb0, 0x100000);
  for(std::size_t i=0;i<clusters;++i)out.clusters.push_back({short_at(b,c+i*0xb0+0x72),short_at(b,c+i*0xb0+0x78)});
  const auto [leaves,l]=TagAddressSpace(b,bsp.memory_address).block(16+0x2c,8,0x100000);
  for(std::size_t i=0;i<leaves;++i)out.leaf_clusters.push_back(short_at(b,l+i*8));
  const auto [paths,r]=TagAddressSpace(b, bsp.memory_address).block(16+0x148, 0x14, 0x100000);
  for(std::size_t i=0;i<paths;++i){const auto [count,at]=TagAddressSpace(b, bsp.memory_address).block(r+i*0x14+4, 2, 0x100000);auto &path=out.paths.emplace_back();
    for(std::size_t j=0;j<count;++j)path.push_back(b.u16(at+j*2));
  }
  const auto [audibility,a]=TagAddressSpace(b, bsp.memory_address).block(16+0x224, 0x34, 0x100000);
  if(audibility){out.encoded_distances=true;out.distance_lower=b.f32(a+4);out.distance_upper=b.f32(a+8);
    const auto [count,at]=TagAddressSpace(b, bsp.memory_address).block(a+0x24, 1, 0x100000);for(std::size_t i=0;i<count;++i)out.pair_distances.push_back(std::to_integer<std::uint8_t>(b.slice(at+i,1)[0]));
  }else{const auto count=b.u32(16+0xe4),pointer=b.u32(16+0xe8);
    if(count){if(pointer<bsp.memory_address)throw FormatError("Audio PAS pointer outside BSP");
      const auto bytes=b.slice(pointer-bsp.memory_address,count);for(auto x:bytes)out.pair_distances.push_back(std::to_integer<std::uint8_t>(x));}}
  return out;
}

std::vector<MultiplayerAmbientTarget> multiplayer_ambient_targets(const MultiplayerAudioBsp &b,
    const BspAtmosphere &geometry,Vec3 point,int cluster,float weather,bool weather_enabled){
  if(cluster<0)return {};
  const auto &current=b.clusters.at(std::size_t(cluster));const auto count=b.palette.size();
  struct Candidate{bool valid{};float distance{};int portal=-1,cluster=-1;};
  std::vector<Candidate> candidates(count);
  if(current.palette>=0)candidates.at(unsigned(current.palette))={true,0,-1,cluster};
  float nearest=std::numeric_limits<float>::max();
  if(current.path>=0)for(const auto encoded:b.paths.at(unsigned(current.path))){
    const auto portal=unsigned(encoded&0x7fff);const auto &p=geometry.portals.at(portal);
    const int other=(encoded&0x8000)?p.front:p.back;const auto &adjacent=b.clusters.at(std::size_t(other));
    if((p.flags&0x28)||adjacent.palette==current.palette)continue;
    const float path=travel(b,cluster,other),distance=disk_distance(geometry,portal,point)+path;
    if(nearest>=distance && current.palette>=0){candidates.at(unsigned(current.palette)).portal=int(portal);nearest=distance;}
    if(adjacent.palette>=0){auto &candidate=candidates.at(unsigned(adjacent.palette));
      float limit=b.palette.at(unsigned(adjacent.palette)).cutoff;
      if(limit>=path){if(candidate.valid)limit=candidate.distance;
        if(limit>=distance)candidate={true,distance,int(portal),other};}}
  }
  std::vector<unsigned> ordered;std::vector<float> distances;
  for(unsigned i=0;i<count;++i){ordered.push_back(i);distances.push_back(candidates[i].valid?candidates[i].distance:std::numeric_limits<float>::max());}
  palette_sort(ordered,distances,0,std::ptrdiff_t(count)-1);
  ordered.erase(std::find_if(ordered.begin(),ordered.end(),[&](unsigned i){return !candidates[i].valid;}),ordered.end());
  std::vector<MultiplayerAmbientTarget> out;
  const bool inside=!ordered.empty()&&cluster==candidates[ordered.front()].cluster;
  for(const auto index:ordered){const auto &s=b.palette[index];const auto &candidate=candidates[index];
    if(s.sound==none || std::any_of(out.begin(),out.end(),[&](const auto &v){return v.sound==s.sound;}))continue;
    float inner=1,portal=1,outer=1;
    if(s.flags&1){inner=s.inside;portal=s.portal;outer=s.outside;}
    bool muted=false;
    if(s.flags&8){inner*=weather;portal*=weather;outer*=weather;muted=!weather_enabled;}
    float distance=candidate.portal<0?0:disk_distance(geometry,unsigned(candidate.portal),point);
    if(out.empty() && inside)for(const auto adjacent_index:ordered){
      if(adjacent_index!=index && b.palette[adjacent_index].sound==s.sound){
        const auto &adjacent=candidates[adjacent_index];
        if(adjacent.portal>=0)distance=disk_distance(geometry,unsigned(adjacent.portal),point);
        if(s.flags&4)outer=(b.palette[adjacent_index].flags&1)?b.palette[adjacent_index].inside:1;
        if(s.flags&2)portal=(b.palette[adjacent_index].flags&1)?b.palette[adjacent_index].inside:1;
        break;
      }}
    const float fraction=std::abs(s.cutoff)<.0001f?(distance<0?0.f:1.f):pin(distance/s.cutoff,0,1);
    const float blend=pin(fraction*fraction*3.f-fraction*fraction*fraction*2.f,0,1);
    const float gain=((inside?inner:outer)-portal)*blend+portal;
    out.push_back({s.sound,index,muted?0.f:gain,path_gain(candidate.distance,s.cutoff),
        std::abs(s.fade_seconds)<.0001f?2.f:s.fade_seconds});
    if(out.size()==2)break;
  }
  return out;
}

struct MultiplayerPreparedScriptImpulseTu15::Impl {
  enum class Status {Pending,CancelRequested,Consumed};
  std::atomic<Status> status{Status::Pending};
  std::shared_ptr<ScriptAudioEpoch> audio_epoch;
  std::shared_ptr<SourceScriptSoundClockNative64Tu15> clock;
  std::optional<SourceScriptSoundClockAdmission64Tu15> admission;
  std::uint32_t sound=none;
  SourceScriptSoundClockSelectionTu15 selection;
  std::weak_ptr<ScriptCancellationDomain> cancellation;
  std::atomic_bool late_cancel{false};
};
MultiplayerPreparedScriptImpulseTu15::MultiplayerPreparedScriptImpulseTu15(std::shared_ptr<Impl>p):impl_(std::move(p)){}
void MultiplayerPreparedScriptImpulseTu15::request_cancel()noexcept{
  if(!impl_ || impl_->status.load()!=Impl::Status::Pending)return;
  const auto domain=impl_->cancellation.lock();
  if(!domain){auto expected=Impl::Status::Pending;impl_->status.compare_exchange_strong(expected,Impl::Status::CancelRequested);return;}
  domain->active.fetch_add(1);
  struct Leave {ScriptCancellationDomain&d;~Leave(){d.active.fetch_sub(1);}} leave{*domain};
  auto value=domain->requests.load();
  for(;;){
    if(domain->life.load()==ScriptCancellationDomain::Life::Retired)return;
    if(value&1u){impl_->late_cancel.store(true);domain->note();return;}
    if(domain->requests.compare_exchange_weak(value,ScriptCancellationDomain::next(value))){
      if(domain->life.load()==ScriptCancellationDomain::Life::Prospective)impl_->late_cancel.store(true);
      else{auto expected=Impl::Status::Pending;impl_->status.compare_exchange_strong(expected,Impl::Status::CancelRequested);}
      return;
    }
  }
}
MultiplayerPreparedScriptImpulseTu15::~MultiplayerPreparedScriptImpulseTu15(){request_cancel();}
MultiplayerPreparedScriptImpulseTu15::MultiplayerPreparedScriptImpulseTu15(MultiplayerPreparedScriptImpulseTu15&&other)noexcept:impl_(std::move(other.impl_)){}
MultiplayerPreparedScriptImpulseTu15&MultiplayerPreparedScriptImpulseTu15::operator=(MultiplayerPreparedScriptImpulseTu15&&other)noexcept{
  if(this!=&other){request_cancel();impl_=std::move(other.impl_);}return *this;
}
std::uint32_t MultiplayerPreparedScriptImpulseTu15::sound()const{
  if(!impl_)throw FormatError("Moved native script sound preparation");
  return impl_->sound;
}
SourceScriptSoundClockSelectionTu15 MultiplayerPreparedScriptImpulseTu15::selection()const{
  if(!impl_)throw FormatError("Moved native script sound preparation");
  return impl_->selection;
}

struct MultiplayerAudio::State {
 struct Core {
  struct Pcm {
    std::shared_ptr<const std::vector<float>> samples;
    std::shared_ptr<const std::vector<std::size_t>> chunk_ends;
    std::uint32_t sample_rate=48000;
  };
  struct PermutationPcm {
    std::optional<Pcm> original;
    std::optional<Pcm> converted;
    const Pcm& stored()const{return original?*original:*converted;}
  };
  struct Bank {
    SoundVariationDefinition definition;
    SoundRangeState range;
    LoopingSoundSelection loop;
    std::vector<PermutationPcm> pcm;
    std::vector<unsigned> chunk_counts;
    std::vector<std::uint16_t> chances;
    // Every permutation decodes to identical channels: a mono sound, which
    // DirectSound 3D (and so the HRTF stage) can place.
    bool mono=true;
    unsigned rate_index{},sound_class{},channels{},native_pcm_rate{};
  };
  struct ScriptVoiceRecord {
    std::uint64_t id{};bool current=false;std::function<bool()> retirement;
    std::weak_ptr<SourceScriptSoundClockNative64Tu15> clock;
    std::optional<SourceScriptSoundClockAdmission64Tu15> admission;
    std::weak_ptr<const SourceScriptSoundClockVoice64Tu15::Impl> source_voice;
  };
  struct ChunkSequence {
    Pcm pcm;
    std::size_t next{};
    std::int8_t gain{};
  };
  struct EffectLoop {
    std::uint32_t sound;
    float gain_db;
    std::uint32_t flags;
    LoopingSound definition;
  };
  struct PreparedEffect {
    std::optional<tu15_sound_mono_distortion::Parameters> dsp;
    std::shared_ptr<const std::vector<EffectLoop>> loops;
    std::optional<std::array<std::uint32_t,18>> filter;
    std::shared_ptr<const tu15_mono_parameter_conversion::CompiledMonoDefinition> spatial_dsp;
    const MccSoundEffectDefinitions::ClassicRadioMonoOverride* spatial_override{};
    bool inherit_distances{};
  };
  struct PlaybackEffectInput {
    std::optional<std::array<std::uint32_t,18>> filter;
    std::shared_ptr<const tu15_mono_parameter_conversion::CompiledMonoDefinition> spatial_dsp;
    const MccSoundEffectDefinitions::ClassicRadioMonoOverride* spatial_override;
    std::optional<std::uint32_t> forward;
    std::array<std::uint32_t,3> cone;
    std::uint32_t seed;
    float scale;
    bool stereo;
    std::optional<float> previous_control,previous_spatial_gain;
  };
  struct PlaybackEffect {
    std::shared_ptr<const std::vector<EffectLoop>> loops;
    std::array<std::byte,68> location;
    std::optional<std::array<float,2>> bounds;
    std::uint16_t source_flags;
  };
  enum class PlaybackRetirement { Natural=2, Explicit=1, Fade=4, OwnerLimit=5, TagLimit=6,
      Priority=9, Reset=10, DeviceLost, Exclusive=13 };
  struct RetiredPlaybackEffect {
    std::uint64_t parent;
    std::uint32_t emitter;
    PlaybackRetirement reason;
    PlaybackEffect effect;
  };
  struct SourceSlot {
    tu15_voice_priority::Source source;
    int index=-1;
    std::optional<float> height;
  };
  struct SourceAdmission {
    SourceSlot slot;
    std::uint64_t displaced{},also_release{};
    unsigned reason{};
    bool rejected{};
  };
  struct Voice {std::uint64_t id{};std::uint32_t sound{},owner{},loop_tag=none;unsigned view{},track{};
    MultiplayerAudioKind kind{};float gain_db{},relative_rate=1,ambient_gain=1;unsigned sound_class{};
    bool loop{};Completion completion;unsigned pitch_range{};std::uint32_t source_pitch_bits{};
    std::int8_t permutation_gain_db{};std::optional<std::uint32_t> permutation_seed;
    std::optional<Vec3> position;std::optional<SoundPlaybackFade> fade;float fade_db{};
    std::shared_ptr<ScriptVoiceRecord> script_record;
    std::optional<unsigned> forced_script_permutation;
    // A combined loop's four source mix-bin amplitudes (front-left,
    // front-right, back-left, back-right), published by 2216D0.
    std::optional<std::array<float,4>> combined;
    std::optional<SdlSoundPlatform::VoiceReceipt> playback;
    std::shared_ptr<const unsigned char> record;
    std::optional<CompanionCompletion> companion;bool loop_packet{};
    std::map<std::uint64_t,std::int8_t> packet_gains;
    std::optional<ChunkSequence> chunks;
    bool single_sound{},chunked_packet{};
    std::uint32_t native_pcm_rate{};
    std::uint16_t location_flags{};
    // A 3D voice's source velocity, and whether its pitch takes the Doppler
    // shift (every located impulse; a loop by its request source flag 2).
    Vec3 velocity{};bool doppler=true;
    std::optional<float> minimum_distance,maximum_distance;
    // 220E00's eased obstruction and occlusion, and 129790's room gain loss
    // in dB, from the last obstruction frame.
    float obstruction{},occlusion{},room_gain_db{};bool obstructed{};
    // The last line-test thickness and the game frames since it was taken.
    std::optional<float> line_obstruction;unsigned line_age{};
    // A loop packet's gain before its control gain (track gain plus the
    // location's dB), so a changed scale can be applied on its own.
    float loop_gain_db{};
    // A centered 0x1000 one-shot's location and its gain before its control
    // gain: 128CA0 takes its gain from the location's scale every frame, after
    // 129790's losses.
    std::optional<std::array<std::byte,68>> centered_location;float impulse_gain_db{};
    // A listener-relative (type 2) sound's position, already in its
    // listener's head frame in the SDK's axes. 129790 hands such a location
    // to the driver without 142700's world transform, an obstruction
    // estimate or Doppler; its distance is the vector's length.
    std::optional<Vec3> head_relative;
    std::optional<tu15_sound_mono_distortion::Parameters> effect;
    std::optional<PlaybackEffect> playback_effect;
    std::optional<SourceAttachedSoundLocationTu15> source_attachment;
    std::optional<SdlSoundVoiceFilter> voice_filter;
    std::optional<PlaybackEffectInput> playback_effect_input;
    // The slot, unlike an SDL voice ID, is stable across checkpoint remaps.
    std::optional<SourceSlot> source_slot;
  };
  struct PacketCompletion {
    SdlSoundCompletion value;
    std::optional<SdlSoundPlatform::CompletionReceipt> receipt;
  };
  struct RetiredCompletion {Completion owner;SdlSoundCompletion packet;
    std::optional<CompanionCompletion> companion;VoiceReceipt voice;};
  struct Ambient {float gain{},linear_db{};MultiplayerAmbientTarget target;std::vector<std::uint64_t> voices;};
  struct ObjectLoopTrack {float control{};std::uint64_t voice{};};
  using ObjectLoopDetailVoice=SourceLoopPhasedDetailVoiceTu15;
  struct ObjectLoop {
    LoopingSound definition;std::uint32_t owner=none;
    std::array<std::byte,68> location{};
    std::vector<ObjectLoopTrack> tracks;
    std::vector<std::int32_t> detail_deadlines;
    std::vector<ObjectLoopDetailVoice> detail_voices;
    bool stopping{},seen{},retain{},alternate{},disable_details{};
    std::uint16_t source_flags{};
  };
  std::shared_ptr<const Cache> cache_owner;
  // Retained MCC effect definitions (built on first effect use).
  std::shared_ptr<const MccSoundEffectDefinitions> effect_definitions;
  // The next impulse's source velocity (its request's location+0x1C).
  std::optional<Vec3> pending_velocity;
  // 18FE80 resolves an explicit playback reference in the current map's
  // globals or scenario. The MCC sound globals keep one extra reference
  // ahead of the Xbox fields, so the collection datum is at +0x14.
  std::optional<MultiplayerAudioEffect> source_effect(std::uint32_t reference) const {
    if(!cache.is_mcc())return std::nullopt;
    TagHandle collection;
    switch(reference>>30) {
    case 1: {
      const Bytes globals(cache.tag_payload(cache.globals_tag()));
      const auto block=read_tag_block_descriptor(globals,0xc0);
      if(!block.count || !block.address)return std::nullopt;
      collection=TagHandle{Bytes(cache.read_tag_bytes(block.address,0x18)).u32(0x14)};
      break;
    }
    case 2:
      collection=TagHandle{Bytes(cache.tag_payload(cache.scenario_tag())).u32(0x324)};
      break;
    default:
      return std::nullopt;
    }
    if(collection.is_null())return std::nullopt;
    return MultiplayerAudioEffect{collection.value,reference&0x3fffffffu};
  }
  PreparedEffect prepare_effect(const MultiplayerAudioEffect& effect) {
    if(!cache_owner)throw FormatError("Native sound effects require the retaining Cache owner");
    if(!effect_definitions)effect_definitions=std::make_shared<const MccSoundEffectDefinitions>(cache_owner);
    const MccSoundEffectDefinitions::Collection* found=nullptr;
    for(const auto& collection:effect_definitions->collections())
      if(collection.handle.value==effect.collection){found=&collection;break;}
    if(!found)for(const auto& collection:effect_definitions->collections())
      if((collection.handle.value&0xffffu)==(effect.collection&0xffffu)){found=&collection;break;}
    if(!found)throw FormatError("Sound effect collection is not a retained MCC definition");
    if(effect.row>=found->effects.size())throw FormatError("Sound effect row is outside its collection");
    const auto& row=found->effects[effect.row];
    const auto classic=effect_definitions->classic_radio_effect(found->handle,effect.row);
    PreparedEffect result;
    result.inherit_distances=((classic?classic->flags:row.flags)&1u)!=0;
    const auto* instance=row.instances.empty()?nullptr:&row.instances.front();
    std::vector<EffectLoop> loops;
    const auto attach=[&](TagHandle loop,std::uint32_t gain,std::uint32_t flags){
      auto definition=cache.load_looping_sound(loop.value);
      if(cache.is_mcc() && (definition.flags&0x200u))return;
      loops.push_back({loop.value,std::bit_cast<float>(gain),flags,std::move(definition)});
    };
    if(classic){
      result.filter=classic->filter;
      const auto& component=classic->companion;
      attach(component.loop,component.gain_bits,component.flags);
      instance=classic->mono_instance;
    }else{
      if(!row.filters.empty()){
        const Bytes filter(row.filters.front().bytes);
        auto& words=result.filter.emplace();
        for(std::size_t i=0;i<words.size();++i)words[i]=filter.u32(i*4);
      }
      if(instance)for(const auto& component:instance->loop_components)
        attach(component.loop,component.gain_bits,component.flags);
    }
    if(!loops.empty())result.loops=std::make_shared<const std::vector<EffectLoop>>(std::move(loops));
    if(classic && classic->mono_override){
      result.spatial_dsp=tu15_mono_parameter_conversion::CompiledMonoDefinition::compile(effect_definitions,classic->mono_template);
      result.spatial_override=classic->mono_override;
      return result;
    }
    // 18FE80/224740/2290C0: select the first DSP instance and convert its
    // override (228CD0 to 385B4F) under CW 027F. An empty template is dry.
    if(!instance || instance->effect_template.handle.is_null())return result;
    const auto& definition=effect_definitions->effect_template(instance->effect_template.handle);
    bool mono=false;
    for(const auto& platform:definition.platforms)
      if(platform.input.text && *platform.input.text=="sfx_mono_distortion")mono=true;
    if(!mono)throw FormatError("Sound effect "+(row.name.text?*row.name.text:std::string("?"))+
        " uses a DSP template without a native effect record");
    const auto compiled=tu15_mono_parameter_conversion::CompiledMonoDefinition::compile(effect_definitions,
        instance->effect_template.handle);
    const auto selected=instance->override_records.empty()?std::nullopt:std::optional<std::size_t>(0);
    result.dsp=compiled->instance(*instance,selected,tu15_mono_parameter_conversion::FpMode::double_53).parameters;
    return result;
  }
  const Cache &cache;SoundLocalRandom random;
  std::shared_ptr<SdlSoundPlatform> platform_storage;SdlSoundPlatform&platform;
  MultiplayerAudioObserver observer;
  std::shared_ptr<ScriptAudioEpoch> script_epoch=std::make_shared<ScriptAudioEpoch>();
  std::atomic_bool script_bound{false};
  std::atomic_bool continuation_enrolled{false};
  std::vector<std::shared_ptr<MultiplayerPreparedScriptImpulseTu15::Impl>> script_preparations;
  std::vector<std::function<void()>> script_closers;
  std::vector<std::shared_ptr<ScriptVoiceRecord>> script_retirements;
  std::vector<std::shared_ptr<SourceScriptSoundClockNative64Tu15>> script_clocks;
  std::optional<MccSoundVariationProvider> native_metadata;
  std::optional<MccSoundMetadataPublication> loop_metadata;
  unsigned play_depth=0,completion_depth=0,operation_depth=0,object_loop_depth=0;
  std::weak_ptr<Core> self;
  const std::thread::id executor=std::this_thread::get_id();
  std::shared_ptr<ScriptCancellationDomain> cancellation=std::make_shared<ScriptCancellationDomain>();
  std::uint64_t revision{},publication_epoch=1;
  bool held=false,public_alive=true,shutdown_requested=false;
  bool transaction=false;
  const void* held_preparation{};
  std::shared_ptr<const unsigned char> publication_record=std::make_shared<const unsigned char>(0);
  struct Phase {
    unsigned& depth;
    explicit Phase(unsigned& value):depth(value){++depth;}
    ~Phase(){--depth;}
  };
  std::uint32_t *shared_variation_random{};
  SoundDriverParameterConstants constants;
  SoundCreateConstants distance_constants;
  std::vector<Vec3> listeners;
  // Each listener's head frame, when its caller supplied one.
  std::vector<std::optional<SourceObjectAudioViewTu15::Orientation>> listener_frames;
  // Each object-audio listener's velocity, from its position on successive
  // game frames (127400 takes its camera's velocity), and those positions.
  std::vector<Vec3> listener_velocities,listener_previous;
  // Whether the listener's reverbs have been published (sound_environments).
  bool reverb_bound=false;
  // The global sound environment's gains and filter (2279E0 clamps gains).
  SourceSoundGlobalEnvironmentTu15 global_environment;
  // The executable's HRTF kernels, when it supplies them.
  // HALO2_REFERENCE_CENTERED_3D=1 restores centered 3D voices.
  std::optional<SourceSoundHrtfTu15> hrtf;
  SourceObjectAudioViewsTu15 loop_views;
  std::shared_ptr<const MultiplayerAudioBsp> loop_bsp;
  std::size_t loop_bsp_index{};
  bool loop_views_bound{};
  std::map<std::pair<std::uint32_t,unsigned>,Bank> banks;
  std::map<std::uint64_t,Voice> voices;
  unsigned source_admission_depth{};
  std::map<std::uint32_t,Ambient> ambience;
  std::map<std::pair<std::uint32_t,std::uint32_t>,ObjectLoop> object_loops;
  SourceLoopPhasedStateTu15 phased_loops;
  std::vector<RetiredPlaybackEffect> retired_effects;
  // 129100's portal estimate for each cluster that a centered loop with
  // location flag 0x1000 names: the door occlusion between it and the first
  // local view, from obstruction_frame. 129100 asks only for sounds in the
  // loaded structure BSP (TU1.5 0x474C24, retail 0x4686C4), read there too.
  std::map<std::int16_t,float> centered_occlusion;
  std::optional<std::int16_t> loaded_bsp;
  // 129790: such a sound's scale (location +4) loses its sound class's share
  // of that occlusion (transmission +0x50), at most all of it; one left in
  // another BSP, which has no estimate, falls silent. A loop voice's gain
  // takes this scale (222E10 hands the sound's own location scale to
  // 127CF0), while its track's slewed control follows the owner's unreduced
  // scale and sets only its pitch.
  float centered_scale(const std::array<std::byte,68>& location,const SoundVariationDefinition& sound)const{
    const Bytes l(location);const float scale=l.f32(4);
    if((std::to_integer<unsigned>(location[3])&15u) || !(l.u16(0)&0x1000u) || !loaded_bsp)return scale;
    if(short_at(l,0x2e)!=*loaded_bsp)return 0.f;
    const auto found=centered_occlusion.find(short_at(l,0x2c));
    if(found==centered_occlusion.end())return scale;
    return scale*(1.f-std::clamp(found->second*Bytes(sound.sound_class).f32(0x50),0.f,1.f));
  }
  // 129790 runs after the loop owners each frame and 222E10 then sets the
  // loop voices' gains, so a centered 0x1000 sound's loss reaches its
  // voices in the frame it is estimated.
  void refresh_centered_gains(){
    const auto centered=[](const std::array<std::byte,68>& l){
      return !(std::to_integer<unsigned>(l[3])&15u) && (Bytes(l).u16(0)&0x1000u);};
    const auto refresh=[&](const std::array<std::byte,68>& location,std::uint64_t id){
      const auto found=voices.find(id);if(found==voices.end() || !found->second.loop_packet)return;
      auto& voice=found->second;const auto& definition=bank(voice.sound,voice.pitch_range).definition;
      const float gain=voice.loop_gain_db+source_sound_control_gain(definition,centered_scale(location,definition));
      if(gain==voice.gain_db)return;
      voice.gain_db=gain;parameters(voice,parameters(voice));
    };
    for(const auto& [key,loop]:object_loops)if(centered(loop.location))
      for(const auto& track:loop.tracks)if(track.voice)refresh(loop.location,track.voice);
    for(const auto& [key,owner]:phased_loops.owners)if(centered(owner.location))
      for(const auto& track:owner.tracks)for(const auto& voice:track.voices)refresh(owner.location,voice.id);
    for(auto& [id,voice]:voices)if(voice.centered_location){
      const auto& definition=bank(voice.sound,0).definition;
      const float gain=voice.impulse_gain_db+source_sound_control_gain(definition,centered_scale(*voice.centered_location,definition));
      if(gain!=voice.gain_db || voice.playback_effect_input){
        voice.gain_db=gain;refresh_playback_effect_input(voice);parameters(voice,parameters(voice));
      }
    }
  }
  std::function<std::uint32_t()> loop_fresh_secondary;
  std::shared_ptr<const unsigned char> loop_random_domain;
  std::vector<RetiredCompletion> retired;
  std::array<float,sound_class_count> class_gain{};
  float master=1.f;
  std::uint64_t next_packet=1;
  bool closing=false,paused=false;
  Core(const Cache &c,std::uint32_t seed,const SdlSoundPlatformConfiguration &configuration,MultiplayerAudioObserver o,
      std::uint32_t *shared):
      cache(c),random(seed),platform_storage(std::make_shared<SdlSoundPlatform>(configuration)),platform(*platform_storage),observer(std::move(o)),shared_variation_random(shared){
    if(!cache.original_data()->sound_driver_parameter_constants)throw FormatError("Authored multiplayer audio requires selected original driver constants");
    constants=*cache.original_data()->sound_driver_parameter_constants;
    if(!cache.original_data()->sound_create_constants)throw FormatError("Authored world audio requires selected original distance constants");
    distance_constants=*cache.original_data()->sound_create_constants;
    static const bool centered_3d=std::getenv("HALO2_REFERENCE_CENTERED_3D")!=nullptr;
    // HALO2_REFERENCE_HRTF_UNITY=1: the earlier unity-power kernel scale
    // rather than the voice processor's.
    static const auto hrtf_scale=std::getenv("HALO2_REFERENCE_HRTF_UNITY")?SourceSoundHrtfScaleTu15::UnityPower:
        SourceSoundHrtfScaleTu15::VoiceProcessor;
    if(!centered_3d && cache.original_data()->sound_sdk_spatial_data)
      hrtf.emplace(*cache.original_data()->sound_sdk_spatial_data,hrtf_scale);
  }
  static const Cache& retained_cache(const std::shared_ptr<const Cache>&owner){
    if(!owner || !owner.use_count())throw FormatError("Native Audio requires a retaining Cache owner");
    return *owner;
  }
  Core(std::shared_ptr<const Cache> owner,std::uint32_t seed,
      const SdlSoundPlatformConfiguration&configuration,MultiplayerAudioObserver observer,
      std::uint32_t*shared):Core(retained_cache(owner),seed,configuration,std::move(observer),shared){
    cache_owner=std::move(owner);
  }
  void script_thread()const{
    if(executor!=std::this_thread::get_id())throw FormatError("Native script Audio used from foreign thread");
    if(!script_epoch->alive.load() && !shutdown_requested)throw FormatError("Native script Audio owner unavailable");
  }
  void script_producer()const{
    if(continuation_enrolled.load() || script_bound.load()){
      script_thread();if(held || transaction)throw FormatError("Native Audio publication is held or preparing");
    }
  }
  struct Mutation {
    Core& core;
    explicit Mutation(Core& c):core(c){
      c.script_producer();
      if(c.object_loop_depth && c.play_depth)
        throw FormatError("Native object-loop packet observation cannot mutate its borrowed playback owner");
      if(c.continuation_enrolled.load() || c.script_bound.load())c.merge_script_cancellations();
      ++c.operation_depth;
      if(c.continuation_enrolled.load() && c.revision!=UINT64_MAX)++c.revision;
    }
    ~Mutation(){--core.operation_depth;core.maybe_shutdown();}
  };
  VoiceReceipt receipt(const Voice&v)const{
    VoiceReceipt out;out.owner_=self;out.owner_pointer_=this;out.id_=v.id;
    out.epoch_=publication_epoch;out.record_=v.record;return out;
  }
  bool accepts(const VoiceReceipt&r)const noexcept{
    const auto owner=r.owner_.lock();if(!owner || owner.get()!=this ||
        r.owner_pointer_!=this || r.epoch_!=publication_epoch || !r.record_)return false;
    const auto found=voices.find(r.id_);return found!=voices.end() &&
      found->second.record.get()==r.record_.get() &&
      !found->second.record.owner_before(r.record_) && !r.record_.owner_before(found->second.record);
  }
  void require_receipt(const VoiceReceipt&r)const{
    if(!accepts(r))throw FormatError("Native Audio voice receipt is stale or foreign");
  }
  void raw_mutation()const{
    if(publication_epoch!=1)throw FormatError("Native Audio raw voice mutation retired after publication");
  }
  void parameters(const Voice&voice,const SdlSoundVoiceParameters&value){
    if(voice.playback)platform.parameters(*voice.playback,value);
    else platform.parameters(voice.id,value);
    for(const auto&[context,gain]:voice.packet_gains) {
      const auto volume=parameters(voice,gain).volume_hundredths_db;
      if(voice.playback)platform.packet_volume(*voice.playback,context,volume);
      else platform.packet_volume(voice.id,context,volume);
    }
  }
  SdlSoundPlatform::Submission submit(Voice&voice,SdlSoundPacket packet){
    return voice.playback?platform.submit(*voice.playback,std::move(packet)):
        platform.submit(voice.id,std::move(packet));
  }
  std::optional<PacketCompletion> completion(const Voice&voice)const{
    if(voice.playback){
      if(auto packet=platform.completion(*voice.playback))return PacketCompletion{packet->value(),std::move(packet)};
    }else if(auto packet=platform.completion(voice.id))return PacketCompletion{*packet,{}};
    return {};
  }
  void acknowledge(Voice&voice,const PacketCompletion&packet){
    if(packet.receipt)platform.acknowledge(*packet.receipt);
    else platform.acknowledge(voice.id,packet.value.submission);
    voice.packet_gains.erase(packet.value.packet_context);
  }
  void flush(const Voice&voice){
    if(voice.playback)platform.flush(*voice.playback);else platform.flush(voice.id);
  }
  void destroy_voice(const Voice&voice){
    if(voice.playback)platform.destroy_voice(*voice.playback);else platform.destroy_voice(voice.id);
  }
  void metadata_current()const{
    if(native_metadata)native_metadata->require_current(cache);
    else if(loop_metadata)loop_metadata->require_owner(cache_owner);
  }
  SoundVariationDefinition definition(std::uint32_t sound,unsigned pitch=0)const{
    if(native_metadata)return native_metadata->load(cache,TagHandle{sound},pitch);
    if(loop_metadata)return loop_metadata->load(cache,TagHandle{sound},pitch);
    return cache.load_sound_variation(sound,pitch);
  }
  void drain_script_cancellations(){
    merge_script_cancellations();
    if(script_preparations.empty())return;
    script_thread();
    using Status=MultiplayerPreparedScriptImpulseTu15::Impl::Status;
    for(auto&p:script_preparations)if(p->status.load()==Status::CancelRequested){
      if(p->admission)(void)p->clock->finish_failure(*p->admission);
      p->status.store(Status::Consumed);
    }
    std::erase_if(script_preparations,[](const auto&p){return p->status.load()==Status::Consumed;});
  }
  void merge_script_cancellations()noexcept{
    for(const auto&p:script_preparations)if(p->late_cancel.exchange(false)){
      auto expected=MultiplayerPreparedScriptImpulseTu15::Impl::Status::Pending;
      p->status.compare_exchange_strong(expected,MultiplayerPreparedScriptImpulseTu15::Impl::Status::CancelRequested);
    }
  }
  void close_script_bindings()noexcept{
    for(auto&p:script_preparations)p->status.store(MultiplayerPreparedScriptImpulseTu15::Impl::Status::Consumed);
    for(auto&close:script_closers)close();
    script_epoch->alive.store(false);script_preparations.clear();script_closers.clear();script_retirements.clear();script_clocks.clear();
  }
  bool classic_sound(std::uint32_t sound)const {
    metadata_current();
    return plays_in_classic_audio(cache,sound);
  }
  std::uint32_t& common_secondary(){return shared_variation_random?*shared_variation_random:random.seed;}
  static constexpr std::array<std::uint32_t,3> native_rates{22050,44100,32000};
  static Pcm retain_pcm(PcmSound pcm,const EncodedSound& encoded) {
    if(!pcm.frames())throw FormatError("Native authored sound has no complete PCM frames");
    std::vector<std::size_t> ends;
    if(!pcm.chunk_boundaries.empty()) {
      if(pcm.chunk_boundaries.size()!=encoded.packet_chunks.size())
        throw FormatError("Native PCM lost its authenticated chunk interval");
      std::size_t previous{};
      for(const auto& boundary:pcm.chunk_boundaries) {
        if(boundary.end_frame<previous || boundary.end_frame>pcm.frames())
          throw FormatError("Native PCM chunk escapes its emitted frames");
        ends.push_back(boundary.end_frame);previous=boundary.end_frame;
      }
      if(ends.back()!=pcm.frames())throw FormatError("Native PCM chunk interval lost its final flush");
    }else if(encoded.packet_chunks.size()<=1)ends.push_back(pcm.frames());
    return {std::make_shared<const std::vector<float>>(std::move(pcm.stereo)),
        std::make_shared<const std::vector<std::size_t>>(std::move(ends)),pcm.rate};
  }
  EncodedSound encoded_sound(std::uint32_t sound,unsigned pitch,unsigned permutation)const {
    if(native_metadata)return native_metadata->encoded(cache,TagHandle{sound},pitch,permutation);
    if(loop_metadata)return loop_metadata->encoded(cache,TagHandle{sound},pitch,permutation);
    return cache.load_sound(sound,pitch,permutation);
  }
  Bank &bank(std::uint32_t sound,unsigned pitch=0){
    script_producer();metadata_current();
    const auto key=std::pair{sound,pitch};
    if(auto found=banks.find(key);found!=banks.end())return found->second;
    Bank b;b.definition=definition(sound,pitch);
    b.rate_index=b.definition.sample_rate_index;b.sound_class=std::to_integer<unsigned>(b.definition.sound[2]);
    b.range=imported_sound_range_state(b.definition);b.loop={b.range.used,b.range.last};
    for(unsigned p=0;p<b.definition.permutations.size();++p){
      const auto encoded=encoded_sound(sound,pitch,p);
      if(!p)b.channels=encoded.channels;
      const bool original=encoded.codec==1 && encoded.channels<=2 && b.rate_index<native_rates.size() &&
          encoded.sample_rate==native_rates[b.rate_index];
      auto pcm=original?decode_xbox_adpcm_native(encoded):decode_sound(encoded);
      for(std::size_t n=0;b.mono && n+1<pcm.stereo.size();n+=2)b.mono=pcm.stereo[n]==pcm.stereo[n+1];
      auto& sample=b.pcm.emplace_back();
      (original?sample.original:sample.converted)=retain_pcm(std::move(pcm),encoded);
      b.chunk_counts.push_back(unsigned(encoded.packet_chunks.size()));
      b.chances.push_back(Bytes(b.definition.permutations[p]).u16(2));
    }
    if(!b.pcm.empty() && std::ranges::all_of(b.pcm,[](const auto& sample){return sample.original.has_value();}))
      b.native_pcm_rate=b.pcm.front().original->sample_rate;
    return banks.emplace(key,std::move(b)).first->second;
  }
  std::uint8_t source_encoding(const SoundVariationDefinition& d)const {
    if(native_metadata || loop_metadata || !cache.is_mcc())
      return std::to_integer<std::uint8_t>(d.sound[4]);
    // Raw MCC +4 is a remastered index. The exact owning gestalt has
    // three-byte rate/encoding/compression rows indexed by +3.
    const auto& gestalt=cache.mcc_sound_gestalt_owner(TagHandle{d.datum});
    const auto codecs=read_tag_block_descriptor(Bytes(cache.read_tag_bytes(gestalt.address,8)),0);
    const auto rows=cache.read_tag_bytes(codecs.address,codecs.extent(3,65536));
    const auto at=3*std::to_integer<unsigned>(d.sound[3]);
    Bytes(rows).require(at,3);
    return std::to_integer<std::uint8_t>(rows[at+1]);
  }
  float priority_distance(std::optional<Vec3> position,std::optional<Vec3> head,
      std::optional<float> height)const {
    // Undo the SDK axis transform before evaluating 12A930 in Halo axes.
    if(head)return tu15_voice_priority::head_distance(head->z,-head->x,head->y);
    if(!position)return 0;
    float nearest=std::numeric_limits<float>::max();
    for(const auto& listener:listeners){
      const auto delta=listener-*position;
      nearest=std::min(nearest,tu15_voice_priority::world_distance(delta.x,delta.y,delta.z,height));
    }
    return nearest;
  }
  bool dlc_stationary_device(const SoundVariationDefinition& definition)const {
    // The stock class conversion supplies the disc's one-owner limit in
    // every map. All eleven Xbox DLC banks have two at sncl[29]+2.
    if(definition.sound[2]!=std::byte{29} || (!native_metadata && !loop_metadata) ||
        !cache.is_mcc() || cache.is_custom_mcc() || cache.preserves_mcc_authoring())return false;
    const Bytes cls(definition.sound_class);
    if(cls.u32(0)!=0x00010004u || cls.u32(4)!=100 || cls.u32(8)!=0x61 || cls.u16(12)!=1)return false;
    const auto* scenario=cache.find_tag(cache.scenario_tag(),TagGroup{"scnr"});
    if(!scenario || scenario->datum!=0xe1790000u || scenario->name!=cache.scenario())return false;
    // Only authenticated stock class publications reach this branch.
    // Use the scenario tag identity and extent, never a map filename.
    struct Scenario {std::string_view path;unsigned size;};
    static constexpr Scenario dlc[]{
      {R"(scenarios\multi\backwash\backwash)",58152},
      {R"(scenarios\multi\containment\containment)",63564},
      {R"(scenarios\multi\deltatap\deltatap)",37612},
      {R"(scenarios\multi\halo\derelict\derelict)",71524},
      {R"(scenarios\multi\dune\dune)",72388},
      {R"(scenarios\multi\elongation\elongation)",53112},
      {R"(scenarios\multi\marathon\gemini\gemini)",37520},
      {R"(scenarios\multi\halo\highplains\highplains)",77292},
      {R"(scenarios\multi\triplicate\triplicate)",64572},
      {R"(scenarios\multi\turf\turf)",62656},
      {R"(scenarios\multi\halo\warlock\warlock)",39956},
    };
    return std::ranges::any_of(dlc,[&](Scenario s){
      return scenario->name==s.path && scenario->size==s.size;
    });
  }
  std::optional<SourceAdmission> admit_source(std::uint32_t sound,std::uint32_t owner,
      std::uint32_t callback,std::uint8_t location,std::optional<float> height,
      std::optional<Vec3> position,std::optional<Vec3> head) {
    const auto& definition=bank(sound).definition;
    // 1299D0 publishes -1 for an absent promotion. A tag with a promotion
    // table needs its live counters and cooldown before static admission.
    if(definition.sound[12]!=std::byte{0xff})return {};
    const auto encoding=source_encoding(definition);
    if(encoding>=3)return {}; // No Xbox category for MCC's extra codec.
    const auto& startup=cache.original_data()->sound_startup_constants;
    if(!startup)throw FormatError("Source voice admission requires its original sound policy");
    const Bytes policy(startup->voice_policy),cls(definition.sound_class);
    // 128085 builds encoding partitions in a 0x1200-byte static bank.
    // Recreate its order from the live voices so retirement, failed packet
    // publication and checkpoint restore need no second allocation table.
    std::array<tu15_voice_priority::Source,0x1200/0x24> slots;
    std::array<std::uint64_t,slots.size()> ids{};
    unsigned count=0;
    for(std::uint8_t category=0;category<3;++category){
      const auto size=policy.u16(6+2*category);
      if(size>slots.size()-count)throw FormatError("Invalid source sound voice policy");
      for(unsigned n=0;n<size;++n)slots[count++].encoding=category;
    }
    for(const auto& [id,voice]:voices)if(voice.source_slot){
      const auto& old=*voice.source_slot;
      if(unsigned(old.index)>=count || ids[old.index] || slots[old.index].encoding!=old.source.encoding)
        throw FormatError("Invalid retained source sound slot");
      auto& current=slots[old.index];
      current=old.source;
      current.distance=priority_distance(voice.position,voice.head_relative,old.height);
      ids[old.index]=id;
    }
    SourceAdmission admission;
    auto& entry=admission.slot;
    entry.height=height;
    auto& incoming=entry.source;
    incoming.sound=sound;incoming.owner=owner;incoming.callback=callback;
    incoming.start_ms=std::uint32_t(platform.elapsed_frames()/48);
    incoming.priority=std::bit_cast<std::int16_t>(cls.u16(0xc));
    incoming.encoding=encoding;incoming.exclusive=(cls.u16(8)&2u)!=0;
    incoming.location=location;
    incoming.distance=priority_distance(position,head,entry.height);
    tu15_voice_priority::Limits limits{std::bit_cast<std::int16_t>(cls.u16(0)),
        std::bit_cast<std::int16_t>(cls.u16(2)),std::bit_cast<std::int32_t>(cls.u32(4))};
    if(dlc_stationary_device(definition))limits.owner=2;
    const auto choice=tu15_voice_priority::choose(incoming,limits,std::span(slots).first(count),incoming.start_ms);
    entry.index=choice.slot;admission.reason=choice.reason;
    if(choice.slot>=0){
      admission.displaced=ids[choice.slot];
      if(choice.reason==13)incoming.location=slots[choice.slot].location;
      if(choice.also_release>=0)admission.also_release=ids[choice.also_release];
    }
    return admission;
  }
  // Publish the replacement successfully before retiring the old PCM.
  // A silent gain rejection or a throwing packet observer keeps its slot.
  void release_displaced(const SourceAdmission& admission) {
    if(admission.also_release && voices.contains(admission.also_release))
      erase(admission.also_release,{},PlaybackRetirement::Exclusive);
    if(admission.displaced && voices.contains(admission.displaced))
      erase(admission.displaced,{},PlaybackRetirement(admission.reason));
  }
  std::array<float,2> distance_bounds(const Voice& voice) const {
    const auto& definition=banks.at({voice.sound,0}).definition;
    const Bytes playback(definition.playback),cls(definition.sound_class);
    const auto flags=std::to_integer<unsigned>(definition.sound[1]);
    return {voice.minimum_distance.value_or(flags&4u?cls.f32(0x18):playback.f32(0)),
        voice.maximum_distance.value_or(flags&8u?cls.f32(0x1c):playback.f32(4))};
  }
  float distance_gain(const Voice &v)const {
    if(!v.position && !v.head_relative)return 1.f;
    if(listeners.empty())return 0.f;
    auto nearest=std::bit_cast<float>(distance_constants.maximum_float_bits);
    if(v.head_relative){
      const auto delta=*v.head_relative;
      nearest=(delta.z*delta.z+delta.y*delta.y)+delta.x*delta.x;
    }else for(const auto &listener:listeners){
      //129570 computes (z*z+y*y)+x*x before129450's square root.
      const auto delta=listener-*v.position;
      const float squared=(delta.z*delta.z+delta.y*delta.y)+delta.x*delta.x;
      if(nearest>squared)nearest=squared;
    }
    const auto epsilon=std::bit_cast<float>(distance_constants.fade_epsilon_bits);
    const auto [authored_minimum,maximum]=distance_bounds(v);
    const auto minimum=authored_minimum>epsilon?authored_minimum:epsilon;
    return std::bit_cast<float>(source_sound_distance_gain(std::bit_cast<std::uint32_t>(minimum),
        std::bit_cast<std::uint32_t>(maximum),std::bit_cast<std::uint32_t>(std::sqrt(nearest)),constants,{0x027f,0x1f80}));
  }
  // 12C5B0 constructs the gain used by both the effect function and the
  // optional filter control. A direct route can still have a spatial gain.
  float playback_effect_spatial_gain(const Voice& voice,const PlaybackEffectInput& effect)const {
    if(!voice.position && !voice.head_relative)return (voice.location_flags&0x100u)?0.f:1.f;
    float gain=distance_gain(voice);
    const auto& definition=banks.at({voice.sound,0}).definition;
    const Bytes sound(definition.sound),playback(definition.playback);
    if(effect.forward && gain>=0.0001f && ((voice.location_flags&0x30u) || !(sound.u16(0)&0x1000u))){
      // 18BC90 decodes unsigned 11/11/10-bit fields and normalizes them.
      // The raw request holds the world direction for a type-1 source.
      const auto component=[](unsigned value,unsigned maximum){
        return value==0?-1.f:value==maximum?1.f:float(2*int(value)-int(maximum))*
            (maximum==2047?std::bit_cast<float>(0x3a001002u):1.f/1023.f);
      };
      const auto word=*effect.forward;
      const auto forward=normalized(Vec3{component(word&2047u,2047),
          component((word>>11)&2047u,2047),component(word>>22,1023)});
      Vec3 toward;
      if(voice.head_relative){const auto p=*voice.head_relative;toward={-p.z,p.x,-p.y};}
      else{
        float nearest=std::numeric_limits<float>::infinity();
        for(const auto& listener:listeners){
          const auto delta=listener-*voice.position;
          const float squared=(delta.z*delta.z+delta.y*delta.y)+delta.x*delta.x;
          if(squared<nearest){nearest=squared;toward=delta;}
        }
      }
      const float squared=(toward.z*toward.z+toward.y*toward.y)+toward.x*toward.x;
      if(squared>=0.000001f){
        const auto angle_word=[](unsigned value){
          if(value==0 || value==0xffffu)return value==0?0.f:std::bit_cast<float>(0x40490fdbu);
          const volatile float radians=float(value)*std::bit_cast<float>(0x40490fdbu);
          return radians*std::bit_cast<float>(0x37800080u);
        };
        const auto& words=effect.cone;
        const float inner=(voice.location_flags&0x10u)?angle_word(words[0]):playback.f32(0x1c);
        const float outer=(voice.location_flags&0x20u)?angle_word(words[1]):playback.f32(0x20);
        const float outside_db=(voice.location_flags&0x40u)?std::bit_cast<float>(words[2]):playback.f32(0x24);
        toward=toward/std::sqrt(squared);
        const float cosine=(toward.z*forward.z+toward.y*forward.y)+toward.x*forward.x;
        const float angle=float(std::acos(double(std::clamp(cosine,-1.f,1.f))));
        const auto bits=[](float value){return std::bit_cast<std::uint32_t>(value);};
        const auto t=std::bit_cast<float>(source_sound_normalized_parameter(bits(outer),bits(inner),bits(angle),
            1,constants,{0x027f,0x1f80}));
        gain*=float(1.0+(std::exp(double(std::clamp(outside_db,-64.f,0.f))*double(0.05f)*double(2.3025851f))-1.0)*t);
      }
    }
    return (voice.location_flags&0x200u)?1.f-gain:gain;
  }
  void refresh_playback_effect_input(Voice& voice){
    if(!voice.playback_effect_input)return;
    auto& effect=*voice.playback_effect_input;
    const float spatial=playback_effect_spatial_gain(voice,effect);
    if(effect.spatial_dsp && effect.previous_spatial_gain!=spatial){
      voice.effect=effect.spatial_dsp->classic_spatial_radio(*effect.spatial_override,spatial,
          tu15_mono_parameter_conversion::FpMode::double_53).parameters;
      effect.previous_spatial_gain=spatial;
    }
    if(effect.filter){
      const auto scale=voice.centered_location?centered_scale(*voice.centered_location,banks.at({voice.sound,0}).definition):effect.scale;
      const float control=(voice.location_flags&0x100u)?float(double(scale)*std::sqrt(1.0-double(spatial))):scale;
      const auto previous=std::exchange(effect.previous_control,control);
      if(previous && std::abs(double(*previous)-control)<double(std::bit_cast<float>(0x38d1b717u)))return;
      const auto filter=source_sound_playback_filter_tu15(*effect.filter,control,effect.seed,effect.stereo);
      if(filter)voice.voice_filter=SdlSoundVoiceFilter{static_cast<SdlSoundFilterMode>(filter->mode),
          filter->q,filter->coefficients,effect.stereo};
    }
  }
  // 129790: a world-located voice's position in its listener's head frame,
  // for the listener distance_gain hears it from (the nearest).
  std::optional<Vec3> head_position(Vec3 position)const {
    std::optional<std::size_t> nearest;float best{};
    for(std::size_t n=0;n<listeners.size();++n){
      const auto delta=listeners[n]-position;
      const float squared=(delta.z*delta.z+delta.y*delta.y)+delta.x*delta.x;
      if(!nearest || squared<best){nearest=n;best=squared;}
    }
    if(!nearest || *nearest>=listener_frames.size() || !listener_frames[*nearest])return {};
    const auto& frame=*listener_frames[*nearest];
    return source_sound_head_position_tu15(listeners[*nearest],frame.forward,frame.up,position);
  }
  static std::array<float,4> combined_bins(const std::array<std::uint32_t,4>& bits){
    std::array<float,4> bins{};
    for(unsigned n=0;n<4;++n)bins[n]=std::bit_cast<float>(bits[n]);
    return bins;
  }
  // 1290A0/21C400: a 3D voice's playback rate with its class Doppler factor
  // (+0x48) times 12A9D0's shift for its listener added to its pitch, through
  // the same driver pitch conversion as its authored pitch.
  float doppler_rate(const Voice& v,const SoundVariationDefinition& definition,unsigned rate_index)const {
    static const bool reference=std::getenv("HALO2_REFERENCE_NO_DOPPLER")!=nullptr;
    const float factor=Bytes(definition.sound_class).f32(0x48);
    if(reference || !v.doppler || !v.position || !std::isfinite(factor) || factor==0.f || listeners.empty())return v.relative_rate;
    std::size_t nearest{};float best{};
    for(std::size_t n=0;n<listeners.size();++n){
      const auto delta=listeners[n]-*v.position;
      const float squared=(delta.z*delta.z+delta.y*delta.y)+delta.x*delta.x;
      if(!n || squared<best){nearest=n;best=squared;}
    }
    const auto velocity=nearest<listener_velocities.size()?listener_velocities[nearest]:Vec3{};
    const float cents=factor*source_sound_doppler_cents_tu15(listeners[nearest],velocity,*v.position,v.velocity);
    if(cents==0.f)return v.relative_rate;
    const float pitch=std::bit_cast<float>(v.source_pitch_bits)+cents;
    const auto driver=source_sound_driver_pitch(rate_index,std::bit_cast<std::uint32_t>(pitch),constants,{0x027f,0x1f80});
    return std::bit_cast<float>(source_sound_relative_rate(driver,rate_index,constants,{0x027f,0x1f80}));
  }
  SdlSoundVoiceParameters parameters(const Voice &v,std::optional<std::int8_t> packet_gain={})const {
    metadata_current();
    // A combined loop's bins already carry its distance gain (192D70).
    const bool direct=(v.location_flags&0x800u)!=0 || v.combined.has_value();
    const float spatial=direct?1.f:distance_gain(v);
    const SoundSpatialConstants gain_constants{distance_constants.one_bits,distance_constants.minimum_gain_bits,distance_constants.linear_db_scale_bits};
    const float spatial_db=std::bit_cast<float>(source_sound_spatial_gain_db(std::bit_cast<std::uint32_t>(spatial),gain_constants,{0x027f,0x1f80}));
    const auto &voice_bank=banks.at({v.sound,v.loop_packet?v.pitch_range:0});
    const auto &definition=voice_bank.definition;
    const auto channel_db=source_sound_direct_gain_tu15(v.location_flags,spatial_db,
        Bytes(definition.sound_class).f32(0x14));
    const float source_gain=v.gain_db+sound_linear_to_db(v.ambient_gain)+class_gain.at(v.sound_class)+channel_db+v.fade_db;
    // Original12A603..12A650 adds the selected permutation's signed gain
    // before the driver attenuation conversion. This must follow selection,
    // including every new ambient packet, rather than using permutation0.
    const float attenuation=source_gain+float(packet_gain.value_or(v.permutation_gain_db));
    const auto volume=source_sound_driver_volume(std::bit_cast<std::uint32_t>(attenuation),constants,{0x027f,0x1f80});
    // Each PCM channel plays into its side's front speaker; the platform
    // folds or keeps the back pair as the speaker setup has it.
    const auto output_gain=spatial>0.f?master:0.f;
    const float rate=direct || v.combined?v.relative_rate:doppler_rate(v,definition,voice_bank.rate_index);
    SdlSoundVoiceParameters out{std::bit_cast<std::uint32_t>(rate),volume,paused,{{0,0,output_gain},{1,1,output_gain}}};
    // The voice processor steps through the sound's own samples by the
    // pitch register: the 48 kHz rate in 4096ths of an octave plus the
    // driver's base for its sample rate (221B90).
    if(voice_bank.rate_index<native_rates.size())
      out.native=SdlSoundNativeRate{native_rates[voice_bank.rate_index],std::clamp(
          std::int32_t(std::lround(4096.0*std::log2(double(rate))))+source_sound_pitch_base(voice_bank.rate_index),-32768,32767)};
    if(v.combined) {
      // The four source mix bins (front left, front right, back left, back
      // right), each at most unity like an Xbox mix-bin volume. A stereo
      // setup folds the back pair into its sides at -3 dB, as the EP does.
      const auto& bins=*v.combined;
      const auto bin=[&](unsigned n){return output_gain*std::clamp(bins[n],0.f,1.f);};
      out.routes={{0,0,bin(0)},{1,1,bin(1)},{0,2,bin(2)},{1,3,bin(3)}};
    }
    if(v.effect)out.effect=SdlSoundEffectSend{*v.effect};
    out.voice_filter=v.voice_filter;
    // A mono world-located voice plays through the HRTF stage, placed in its
    // listener's head frame; direct and combined voices keep their routes.
    const bool located=v.position || v.head_relative;
    if(hrtf && !direct && located && output_gain>0.f) {
      const auto pitched=banks.find({v.sound,v.pitch_range});
      if((pitched!=banks.end()?pitched->second:banks.at({v.sound,0})).mono)
        if(const auto head=v.head_relative?v.head_relative:head_position(*v.position))
          out.hrtf=hrtf->filter(*head,platform.output_channels()>=4);
    }
    // 227BF0: each 3D voice's I3DL2 source. Its levels are millibels of
    // the global gains (ftol of 2000 log10, -6400 when silent): the direct
    // level (a), its HF level (b) and the room send's base (c) less the
    // class reverb gain and room gain loss. Obstruction has no LF loss and
    // occlusion a quarter. DirectSound's 38368B turns the source into the
    // voice processor's direct and room levels and their one-pole HF
    // filters, designed at its own listener's 5000 Hz HF reference.
    const auto source_mb=[](float gain){
      if(gain==0.f)return std::int32_t{-6400};
      return std::clamp(std::int32_t(std::log10(double(gain))*2000.0),std::int32_t{-6400},std::int32_t{0});
    };
    const auto linear=[](std::int32_t millibels){return float(std::pow(10.0,double(millibels)/2000.0));};
    const auto& global=global_environment.gains;
    SoundI3dl2SourceTu15 source;
    source.direct=source_mb(global[0]);
    source.direct_hf=source_mb(global[1]);
    source.room=std::clamp(source_mb(global[2])+source_sound_room_send_tu15(Bytes(definition.sound_class).f32(0x10)+v.room_gain_db),
        std::int32_t{-10000},std::int32_t{0});
    source.room_hf=source.room;
    source.obstruction=source_mb(1.f-v.obstruction);
    source.occlusion=source_mb(1.f-v.occlusion);
    const auto i3dl2=sound_i3dl2_voice_tu15(source);
    if(located && !v.combined && (i3dl2.direct!=0 || i3dl2.direct_pole!=0))
      out.direct=SdlSoundI3dl2Path{linear(i3dl2.direct),i3dl2.direct_pole};
    // Its DLS2 filter (2211E0): the script's cutoff and resonance as the
    // voice processor's words. The defaults (8 kHz, 0 dB) pass the voice
    // unchanged; Cairo's vacuum sets 1200 Hz with a 5 dB peak.
    const SoundDls2FilterTu15 dls2{sound_dls2_cutoff_tu15(float(global_environment.filter_frequency)),
                                   sound_dls2_resonance_tu15(global_environment.filter_gain)};
    if(located && !v.combined && dls2!=SoundDls2FilterTu15{})
      out.dls2=SdlSoundDls2{dls2.cutoff,dls2.resonance};
    // Its send to mixbin 10 feeds both listener reverbs.
    if(reverb_bound && located && !v.combined && output_gain>0.f)
      out.room=SdlSoundI3dl2Path{output_gain*linear(i3dl2.room),i3dl2.room_pole};
    return out;
  }
  void loop_location(Voice& voice,std::optional<Vec3> position){
    if(position && (!std::isfinite(position->x) || !std::isfinite(position->y) || !std::isfinite(position->z)))
      throw FormatError("Native loop lost its finite source location");
    if(position)(void)bank(voice.sound,0);
    voice.position=position;
  }
  unsigned pump_chunks(Voice& voice){
    unsigned accepted{};
    while(voice.chunks){
      auto& chunks=*voice.chunks;
      const auto& ends=*chunks.pcm.chunk_ends;
      // A decoder can buffer a short resource without emitting PCM. Skip
      // its empty output span without inventing a device packet/completion.
      while(chunks.next<ends.size() && ends[chunks.next]==(chunks.next?ends[chunks.next-1]:0u))++chunks.next;
      if(chunks.next==ends.size()){voice.chunks.reset();break;}
      const auto status=voice.playback?platform.status(*voice.playback):platform.status(voice.id);
      if(status.device_removed)throw FormatError("Native chunk output lost its actual device");
      if(!status.accepts_input)break;
      if(next_packet==UINT64_MAX)throw FormatError("Native chunk packet identity exhausted");
      const auto first=chunks.next?ends[chunks.next-1]:0u;
      const auto end=ends[chunks.next];const auto context=next_packet;
      const auto volume=parameters(voice,chunks.gain).volume_hundredths_db;
      if(submit(voice,{chunks.pcm.samples,first,end-first,context,volume,chunks.pcm.sample_rate})==
          SdlSoundPlatform::Submission::Backpressure)break;
      voice.packet_gains.emplace(context,chunks.gain);
      ++next_packet;++chunks.next;++accepted;
    }
    return accepted;
  }
  struct PacketChoice {unsigned permutation;std::uint32_t before,after;};
  PacketChoice select_packet(Voice &voice,bool loop_selection,
      const MccScriptSoundWorldAccess* first_selection=nullptr,
      std::optional<std::uint32_t> expected_auxiliary_seed={}){
    if(voice.chunks)throw FormatError("Native sound selection still owns unsubmitted chunks");
    auto &b=bank(voice.sound,voice.pitch_range);
    SoundLocalRandom per_voice(voice.permutation_seed.value_or(0));
    auto &selection=voice.permutation_seed?per_voice:random;
    const auto before=selection.seed;
    unsigned p;auto after=selection.seed;
    if(first_selection && !voice.forced_script_permutation){
      if(loop_selection || !voice.script_record || !voice.permutation_seed ||
         !expected_auxiliary_seed || !shared_variation_random ||
         *shared_variation_random!=*voice.permutation_seed || voice.pitch_range>UINT16_MAX)
        throw FormatError("Native first permutation requires its successful prepared impulse phase");
      const auto result=first_selection->first_permutation_after_pitch(cache,
          {TagHandle{voice.sound},std::uint16_t(voice.pitch_range),
           *expected_auxiliary_seed,*voice.permutation_seed});
      if(result.relative_permutation<0 ||
         unsigned(result.relative_permutation)>=b.definition.permutations.size())
        throw FormatError("Native first permutation returned an unsupported packet ordinal");
      p=unsigned(result.relative_permutation);after=result.auxiliary_seed_after;
      *shared_variation_random=after;
      // Actual128C38 captured the private subsequent-packet seed before
      // ordinary21FA80. Initial shared selection must not advance that copy
      // or substitute the cached Bank range for the actual World owner.
    }else{
      p=voice.forced_script_permutation?*voice.forced_script_permutation:
          unsigned(loop_selection?source_looping_sound_permutation(b.chances,b.loop,selection.seed):
          source_sound_permutation(b.definition,b.range,selection));
      after=selection.seed;
      if(voice.permutation_seed)voice.permutation_seed=selection.seed;
    }
    voice.permutation_gain_db=std::bit_cast<std::int8_t>(b.definition.permutations.at(p)[4]);
    selection.stores.clear();
    return {p,before,after};
  }
  void packet(Voice &voice,bool loop_selection,
      const MccScriptSoundWorldAccess* first_selection=nullptr,
      std::optional<std::uint32_t> expected_auxiliary_seed={}){
    const auto [p,before,after]=select_packet(voice,loop_selection,first_selection,expected_auxiliary_seed);
    auto& b=banks.at({voice.sound,voice.pitch_range});
    parameters(voice,parameters(voice));
    auto& sample=b.pcm.at(p);
    const bool direct=sample.original && (voice.native_pcm_rate ||
        (voice.single_sound && (!(voice.loop || voice.loop_packet) || b.native_pcm_rate)));
    // The queue keeps a single hardware storage rate. A track with mixed
    // resource formats uses 48 kHz storage across all its phases.
    if(!direct && !sample.converted) {
      const auto encoded=encoded_sound(voice.sound,voice.pitch_range,p);
      sample.converted=retain_pcm(decode_sound(encoded),encoded);
    }
    const auto& pcm=direct?*sample.original:*sample.converted;
    voice.chunked_packet=voice.loop_packet || direct;
    const auto frames=pcm.samples->size()/2;
    if(voice.chunked_packet){
      if(pcm.chunk_ends->empty())throw FormatError("Native sound requires its decoder-owned chunk map");
      voice.chunks=ChunkSequence{pcm,0,voice.permutation_gain_db};
      if(!pump_chunks(voice))throw FormatError("Native chunk packet queue unexpectedly full");
    }else{
      const auto context=next_packet++;
      if(submit(voice,{pcm.samples,0,frames,context,{}})!=SdlSoundPlatform::Submission::Accepted)
        throw FormatError("Native sound packet queue unexpectedly full");
    }
    if(observer)observer({voice.kind,voice.sound,voice.owner,voice.view,voice.pitch_range,p,voice.id,
        frames,before,after,voice.source_pitch_bits,voice.position,pcm.sample_rate});
  }
  std::uint64_t play(std::uint32_t sound,float gain_db,MultiplayerAudioKind kind,
      std::uint32_t owner,unsigned view,bool looping=false,std::uint32_t loop_tag=none,unsigned track=0,float ambient_gain=1,
      Completion completion={},float control=1,std::optional<Vec3> position={},
      std::optional<std::uint64_t> presentation_frame={},
      std::optional<SourceScriptSoundClockSelectionTu15> script_selection={},
      std::shared_ptr<ScriptVoiceRecord> script_record={},
      const MccScriptSoundWorldAccess* first_selection=nullptr,
      std::optional<CompanionCompletion> companion={},
      const MultiplayerLoopPacketTu15* loop_packet=nullptr,
      const std::array<std::byte,68>* source_location=nullptr,
      const PreparedEffect* effect=nullptr,std::optional<Vec3> head_relative={},
      SourceAdmission* admission=nullptr){
    script_producer();
    if(closing)throw FormatError("Native audio is being destroyed");
    Phase phase(play_depth);
    drain_script_cancellations();
    if(!classic_sound(sound))return 0;
    const auto expected_auxiliary_seed=first_selection && shared_variation_random?
        std::optional<std::uint32_t>(*shared_variation_random):std::nullopt;
    // The loop controller has already selected an authored range and packet.
    // Its real output port does not rerun impulse gain/pitch/permutation RNG.
    auto &b=bank(sound,loop_packet?loop_packet->pitch_range:0);float extra=0;
    if(loop_packet && loop_packet->position)(void)bank(sound,0);
    //1269B0/126A40 use the global auxiliary word. Loop-controller and
    // permutation selection keep their separate native owner; sharing that
    // entire stream would incorrectly fold219A90's private1462B0 seed into it.
    float pitch;
    std::optional<std::uint32_t> voice_seed;
    std::uint32_t filter_seed{};
    if(loop_packet) {
      pitch=loop_packet->parameters.pitch_cents;
      extra=source_sound_control_gain(b.definition,loop_packet->parameters.gain_control);
    }else {
      SoundLocalRandom borrowed(shared_variation_random?*shared_variation_random:0);
      auto &variation=shared_variation_random?borrowed:random;
      struct Publish {
        std::uint32_t *owner;SoundLocalRandom &value;
        ~Publish(){if(owner)*owner=value.seed;}
      } publish{shared_variation_random,variation};
      if(!looping){
        extra=source_sound_gain(b.definition,variation)+source_sound_control_gain(b.definition,control);
        if(gain_db+extra+class_gain.at(b.sound_class)<=-64.f)return 0;
      }
      pitch=float(source_sound_pitch(b.definition,variation));
      filter_seed=variation.seed;
      // TU1.5 128C38 retains the global word immediately after pitch as
      // this impulse voice's independent subsequent permutation stream.
      if(shared_variation_random && !looping)voice_seed=variation.seed;
    }
    const auto controlled_pitch=loop_packet?pitch:source_sound_control_pitch(b.definition,pitch,control);
    const bool forced=script_selection && script_selection->pitch_range!=0xff && script_selection->permutation!=0xff;
    const auto range=loop_packet?int(loop_packet->pitch_range):forced?int(script_selection->pitch_range):
        (looping?0:source_sound_pitch_range(b.definition.pitch_ranges,-1,controlled_pitch));
    if(range<0)throw FormatError("Authored sound has no selectable pitch range");
    // Original12A482..12A4A8 retains caller-adjusted pitch for playback,
    // not just range selection.12A551..12A563 subtracts the selected sample
    // range's signed base pitch before the actual driver conversion. Ambient
    // caller-control ownership remains separate; retain its current input.
    const Bytes interval(b.definition.pitch_ranges.at(unsigned(range)).interval);
    const auto center=std::bit_cast<std::int16_t>(interval.u16(0));
    const float packet_pitch=(looping?pitch:controlled_pitch)-float(center);
    const auto driver_pitch=source_sound_driver_pitch(b.rate_index,std::bit_cast<std::uint32_t>(packet_pitch),constants,{0x027f,0x1f80});
    const auto relative=std::bit_cast<float>(source_sound_relative_rate(driver_pitch,b.rate_index,constants,{0x027f,0x1f80}));
    Voice v{0,sound,owner,loop_tag,view,track,kind,gain_db+extra,relative,ambient_gain,b.sound_class,looping,std::move(completion)};
    if(effect)v.effect=effect->dsp;
    if(const auto velocity=std::exchange(pending_velocity,std::nullopt))v.velocity=*velocity;
    if(loop_packet){
      v.velocity=loop_packet->parameters.velocity;v.doppler=loop_packet->parameters.doppler;v.loop_gain_db=gain_db;
      v.minimum_distance=loop_packet->parameters.minimum_distance;v.maximum_distance=loop_packet->parameters.maximum_distance;
    }
    v.record=std::make_shared<const unsigned char>(0);v.companion=std::move(companion);
    v.position=position;v.head_relative=head_relative;
    v.location_flags=source_sound_direct_location_flags_tu15(Bytes(b.definition.sound).u16(0),Bytes(b.definition.sound_class).u16(10));
    if(source_location) {
      const Bytes where(*source_location);v.location_flags=where.u16(0);
      if(v.location_flags&4u)v.minimum_distance=where.f32(0x34);
      if(v.location_flags&8u)v.maximum_distance=where.f32(0x38);
      if((v.minimum_distance && !std::isfinite(*v.minimum_distance)) ||
          (v.maximum_distance && !std::isfinite(*v.maximum_distance)))
        throw FormatError("Source impulse has invalid distance bounds");
    }
    v.loop_packet=bool(loop_packet);
    v.single_sound=!loop_packet || loop_packet->single_sound;
    if(loop_packet){
      v.native_pcm_rate=loop_packet->native_pcm_rate;
      if(v.native_pcm_rate && v.native_pcm_rate!=b.native_pcm_rate)
        throw FormatError("Native phase PCM storage rate differs from its selected sound bank");
    }
    v.script_record=std::move(script_record);
    if(forced)v.forced_script_permutation=script_selection->permutation;
    if(loop_packet)v.forced_script_permutation=loop_packet->permutation;
    if(loop_packet && loop_packet->parameters.combined_amplitudes)
      v.combined=combined_bins(*loop_packet->parameters.combined_amplitudes);
    v.pitch_range=unsigned(range);
    v.source_pitch_bits=std::bit_cast<std::uint32_t>(packet_pitch);
    v.permutation_seed=voice_seed;
    if(admission){
      // Source creation selects the permutation before 12ADE0 attempts
      // static admission. Rejection must not rewind the caller's RNG.
      if(admission->slot.index<0){
        (void)select_packet(v,false);
        admission->rejected=true;
        return 0;
      }
      v.source_slot=admission->slot;
    }
    if(effect && (effect->filter || effect->spatial_dsp)){
      v.playback_effect_input=PlaybackEffectInput{effect->filter,effect->spatial_dsp,effect->spatial_override,
          {},{},filter_seed,control,b.channels!=1,{},{}};
      if(source_location && (position || head_relative)){
        const Bytes where(*source_location);
        v.playback_effect_input->forward=where.u32(0x18);
        v.playback_effect_input->cone={where.u16(0x3c),where.u16(0x3e),where.u32(0x40)};
      }
      refresh_playback_effect_input(v);
    }
    if(loop_packet && loop_packet->fade_in_seconds) {
      v.fade=SoundPlaybackFade{1,-64.f,-1,std::int32_t(*loop_packet->fade_in_seconds*1000.f),true};
      const auto time=std::bit_cast<std::int32_t>(std::uint32_t(platform.elapsed_frames()/48));
      v.fade_db=source_sound_playback_fade(*v.fade,time);
    }
    // Hold the parent and future phase-0 clips until the mixer can observe
    // them in one publication. A shared deadline alone can already be due.
    if(effect && effect->loops &&
        (!source_location || (std::to_integer<unsigned>((*source_location)[3])&15u)<=1u))
      presentation_frame=SdlSoundPlatform::staged_start_frame;
    if(continuation_enrolled.load()){
      v.playback=platform.create_voice_receipt(owner==none?sound:owner,parameters(v),presentation_frame);
      v.id=v.playback->id();
    }else v.id=presentation_frame?platform.create_voice_at(owner==none?sound:owner,parameters(v),*presentation_frame):
        platform.create_voice(owner==none?sound:owner,parameters(v));
    if(v.script_record){v.script_record->id=v.id;v.script_record->current=true;}
    const auto id=v.id;const auto record=v.script_record;const auto playback=v.playback;
    try{
      packet(v,looping,first_selection,expected_auxiliary_seed);if(closing)throw FormatError("Native Audio closed during packet observer");
      const auto[at,inserted]=voices.emplace(id,std::move(v));
      (void)at;if(!inserted)throw FormatError("Native Audio voice publication identity collision");
      return id;
    }catch(...){Voice failed;failed.id=id;failed.playback=playback;flush(failed);
      while(auto c=this->completion(failed))acknowledge(failed,*c);
      destroy_voice(failed);if(record)record->current=false;throw;}
  }
  static std::array<std::byte,68> effect_location(const Voice& voice,const PlaybackEffect& effect) {
    auto location=effect.location;
    if(voice.position) {
      source_sound_location_store_tu15(location,0xc,voice.position->x);
      source_sound_location_store_tu15(location,0x10,voice.position->y);
      source_sound_location_store_tu15(location,0x14,voice.position->z);
    }
    return location;
  }
  void defer_effect_retirement(Voice& voice,PlaybackRetirement reason) {
    if(!voice.playback_effect)return;
    auto effect=std::move(*voice.playback_effect);
    voice.playback_effect.reset();
    effect.location=effect_location(voice,effect);
    retired_effects.push_back({voice.id,voice.owner,reason,std::move(effect)});
  }
  void erase(std::uint64_t id,std::optional<SdlSoundCompletion> completed={},
      std::optional<PlaybackRetirement> reason={}){
    script_producer();
    auto &voice=voices.at(id);
    if(voice.script_record && voice.script_record->retirement)script_retirements.push_back(voice.script_record);
    flush(voice);
    while(auto c=completion(voice)){
      completed=c->value;acknowledge(voice,*c);
    }
    if((voice.completion || voice.companion) && !completed)
      throw FormatError("Native sound callback has no accounted packet");
    const auto retirement=reason.value_or(completed && completed->status==SdlSoundCompletionStatus::Success?
        PlaybackRetirement::Natural:completed && completed->status==SdlSoundCompletionStatus::Failure?
        PlaybackRetirement::DeviceLost:PlaybackRetirement::Explicit);
    if(source_sound_playback_exit_tu15(unsigned(retirement))!=SourceSoundPlaybackExitTu15::Reset)
      defer_effect_retirement(voice,retirement);
    // Optional bounded retirement observation. Read the already-accounted
    // native stream before destruction; never install a completion owner or
    // query the possibly retired World metadata. Ambient (loop track and
    // detail) voices are bounded to IDs1..256 of each Audio; impulses are not.
    if(std::getenv("HALO2_SCRIPT_AUDIO_RETIRE_TRACE") &&
        (voice.id<=256u || voice.kind!=MultiplayerAudioKind::Ambient))try {
      const auto position=voice.playback?platform.playback_position(*voice.playback):platform.playback_position(voice.id);
      // Write each complete receipt together so concurrent host diagnostics
      // cannot split the frame endpoints across records.
      std::ostringstream record;
      record<<"Script audio retired: sound="<<std::to_string(voice.sound)
          <<" owner="<<std::to_string(voice.owner)<<" voice="<<std::to_string(voice.id)
          <<" loop="<<std::to_string(voice.loop)<<" accounted="<<std::to_string(bool(completed))
          <<" status="<<(completed?std::to_string(std::uint32_t(completed->status)):"none")
          <<" packet_frames="<<(completed?std::to_string(completed->pcm_frames):"none")
          <<" source_frames="<<std::to_string(position.source_frames)
          <<" output_frames="<<std::to_string(position.output_frames)
          <<" first_device_frame="<<(position.first_device_frame?std::to_string(*position.first_device_frame):"none")
          <<" first_presentation_frame="<<(position.first_presentation_frame?std::to_string(*position.first_presentation_frame):"none")
          <<" last_device_frame="<<(position.last_device_frame?std::to_string(*position.last_device_frame):"none")
          <<" last_presentation_frame="<<(position.last_presentation_frame?std::to_string(*position.last_presentation_frame):"none")<<'\n';
      std::fputs(record.str().c_str(),stderr);
    } catch(...) {
      // An unavailable diagnostic must not change the actual retirement.
      std::cerr<<"Script audio retirement observation unavailable\n";
    }
    destroy_voice(voice);
    if(voice.script_record)voice.script_record->current=false;
    auto owner=std::move(voice.completion);auto companion=std::move(voice.companion);
    const auto source=receipt(voice);voices.erase(id);
    if(owner || companion)retired.push_back({std::move(owner),*completed,std::move(companion),source});
  }
  void complete(){
    script_producer();
    Phase phase(completion_depth);
    auto pending=std::exchange(retired,{});
    std::exception_ptr failure;
    auto script_pending=std::exchange(script_retirements,{});
    for(auto&record:script_pending)try{if(!record->retirement())script_retirements.push_back(std::move(record));}
      catch(...){script_retirements.push_back(std::move(record));if(!failure)failure=std::current_exception();}
    for(auto &completion:pending)try{
      if(completion.companion){const auto&c=*completion.companion;
        if(const auto owner=c.owner.lock())c.dispatch(owner,c.branch,c.token,c.queued,completion.voice,completion.packet);
      }else completion.owner(completion.packet);
    }
      catch(...){if(!failure)failure=std::current_exception();}
    if(failure)std::rethrow_exception(failure);
  }
  void shutdown()noexcept{
    shutdown_requested=true;closing=true;
    try{while(!voices.empty())erase(voices.begin()->first,{},PlaybackRetirement::Reset);
      ambience.clear();object_loops.clear();phased_loops={};retired_effects.clear();complete();drain_script_cancellations();}catch(...){}
    close_script_bindings();shutdown_requested=false;
  }
  void maybe_shutdown()noexcept{
    if(shutdown_requested && !held && !transaction && !operation_depth && !play_depth && !completion_depth)shutdown();
  }
  ~Core(){if(shutdown_requested)shutdown();}
  struct PhasedOutput final:SourceLoopPhasedOutputTu15 {
    Core& core;MultiplayerAudio& audio;
    std::vector<std::uint64_t>* staged_starts;
    PhasedOutput(Core& c,MultiplayerAudio& a,std::vector<std::uint64_t>* starts=nullptr)
        :core(c),audio(a),staged_starts(starts){}
    const SoundVariationDefinition& metadata(std::uint32_t sound,unsigned range)override{
      if(!core.classic_sound(sound))throw FormatError("Native synchronized phase lacks its Classic sound route");
      return core.bank(sound,range).definition;
    }
    float scale(const std::array<std::byte,68>& location,const SoundVariationDefinition& sound)override{
      return core.centered_scale(location,sound);
    }
    bool single_chunk(std::uint32_t sound,unsigned range,unsigned permutation)override{
      return core.bank(sound,range).chunk_counts.at(permutation)==1;
    }
    bool supports_chunk_queue(std::uint32_t sound,unsigned range,unsigned permutation)override{
      const auto& bank=core.bank(sound,range);
      return bank.chunk_counts.at(permutation)>0 && !bank.pcm.at(permutation).stored().chunk_ends->empty();
    }
    std::uint32_t native_pcm_rate(std::uint32_t sound,unsigned range)override{
      return core.bank(sound,range).native_pcm_rate;
    }
    bool active(std::uint64_t id)const override{return core.voices.contains(id);}
    std::uint64_t play(const MultiplayerLoopPacketTu15& input)override{
      const auto deadline=staged_starts?std::optional(SdlSoundPlatform::staged_start_frame):std::nullopt;
      const auto voice=audio.play_loop_packet(input,deadline);
      if(voice && staged_starts)try {staged_starts->push_back(voice->id());}
      catch(...) {core.erase(voice->id(),{},PlaybackRetirement::Reset);throw;}
      return voice?voice->id():0;
    }
    void parameters(std::uint64_t id,const MultiplayerLoopPacketParametersTu15& input,std::optional<Vec3> position)override{
      validate_loop_packet_parameters(input);
      auto& voice=core.voices.at(id);const auto receipt=core.receipt(voice);
      // The source channel copies its complete location, including changes
      //between local centered playback and an attached world emitter.
      // Do not turn centered horn coordinates into a world point at(0,0,0).
      core.loop_location(voice,position);audio.loop_packet_parameters(receipt,input);
    }
    bool accepts_packet(std::uint64_t id)const override{return audio.loop_packet_accepts_input(core.receipt(core.voices.at(id)));}
    bool queue(std::uint64_t id,std::uint32_t sound,unsigned range,unsigned permutation)override{
      const auto& voice=core.voices.at(id);const auto receipt=core.receipt(voice);
      if(voice.sound==sound && voice.pitch_range==range)return audio.queue_loop_packet(receipt,permutation);
      return audio.queue_loop_packet_phase(receipt,sound,range,permutation);
    }
    void fade(std::uint64_t id,float seconds,bool rising,std::uint16_t curve)override{
      audio.loop_packet_fade(core.receipt(core.voices.at(id)),seconds,rising,curve);
    }
    void retire(std::uint64_t id)override{core.erase(id);}
    std::uint32_t fresh_secondary()override{
      if(!core.loop_fresh_secondary)throw FormatError("Native synchronized loop lacks its actual platform fresh-random owner");
      return core.loop_fresh_secondary();
    }
    std::uint32_t& common_secondary()override{return core.common_secondary();}
    unsigned common_permutation(std::uint32_t sound,unsigned range,std::uint32_t& seed)override{
      auto& bank=core.bank(sound,range);
      return unsigned(source_looping_sound_permutation(bank.chances,bank.loop,seed));
    }
    unsigned common_permutation_without_previous(std::uint32_t sound,unsigned range,std::uint32_t& seed)override{
      // Shared mask, no previous permutation; the selection is still stored.
      auto& bank=core.bank(sound,range);LoopingSoundSelection selection{bank.loop.used,-1};
      const auto selected=source_looping_sound_permutation(bank.chances,selection,seed);
      bank.loop.used=selection.used;bank.loop.previous=selected;return unsigned(selected);
    }
    std::int32_t detail_clock()override{
      return std::bit_cast<std::int32_t>(std::uint32_t(core.platform.elapsed_frames()/48));
    }
    void require_combined_output()const override{}
    std::optional<SourceLoopCombinedListenerInputTu15> combined_listener(
        std::span<const std::byte,68> location,std::uint32_t maximum)override{
      return audio.combined_loop_listener(location,maximum);
    }
  };
  void discard_playback_effect(MultiplayerAudio& audio,std::uint64_t parent,const PlaybackEffect& effect) {
    PhasedOutput output(*this,audio);
    for(const auto& loop:*effect.loops)
      source_loop_phased_remove_tu15(phased_loops,output,{loop.sound,parent,true});
  }
  void dispatch_playback_effect(MultiplayerAudio& audio,std::uint64_t parent,std::uint32_t emitter,
      const PlaybackEffect& effect,unsigned phase,std::optional<PlaybackRetirement> reason={},
      std::vector<std::uint64_t>* staged_starts=nullptr) {
    Phase dispatch(object_loop_depth);
    if(reason==PlaybackRetirement::DeviceLost) {
      discard_playback_effect(audio,parent,effect);
      return;
    }
    const bool interrupted=reason &&
        source_sound_playback_exit_tu15(unsigned(*reason))==SourceSoundPlaybackExitTu15::Interrupted;
    PhasedOutput output(*this,audio,staged_starts);
    for(const auto& loop:*effect.loops) {
      auto request=source_sound_loop_companion_request_tu15(loop.sound,effect.source_flags,none,none,
          effect.location,loop.definition.flags,loop.gain_db,loop.flags,phase,
          interrupted,effect.bounds);
      request.emitter_owner=emitter;
      if(std::getenv("HALO2_NATIVE_PLAYBACK_EFFECT_TRACE")) {
        const Bytes where(request.location);
        std::cout<<"Native playback effect: parent="<<parent<<" loop="<<loop.sound<<" phase="<<phase
            <<" reason="<<(reason?unsigned(*reason):0u)<<" source_flags="<<request.arguments[1]
            <<" loop_flags="<<request.arguments[6]<<" gain_db="<<where.f32(8)
            <<" location_flags="<<where.u16(0)<<" position="<<where.f32(0xc)<<','<<where.f32(0x10)<<','<<where.f32(0x14)<<'\n';
      }
      source_loop_phased_request_tu15(phased_loops,output,request,loop.definition,parent);
    }
  }
  void publish_effect_starts(std::span<const std::uint64_t> starts,std::optional<std::uint64_t> deadline) {
    bool published;
    if(continuation_enrolled.load()) {
      std::vector<SdlSoundPlatform::VoiceReceipt> receipts;
      receipts.reserve(starts.size());
      for(const auto id:starts)receipts.push_back(*voices.at(id).playback);
      published=platform.publish_voice_starts(receipts,deadline);
    }else published=platform.publish_voice_starts(starts,deadline);
    if(!published)throw FormatError("Native playback effect lost its staged voice group");
  }
  void start_playback_effect(MultiplayerAudio& audio,std::uint64_t parent,const PreparedEffect& prepared,
      std::array<std::byte,68> location,std::uint16_t source_flags,std::optional<std::uint64_t> deadline={}) {
    if(!parent || !prepared.loops || (std::to_integer<unsigned>(location[3])&15u)>1u)return;
    auto& voice=voices.at(parent);
    const auto& definition=bank(voice.sound,0).definition;
    // 128C6A keeps the full input location, then publishes these sound and
    // class flags on the retained copy. 224590 reads that copy.
    if(Bytes(definition.sound).u16(0)&8u)location[0]|=std::byte{1};
    if(Bytes(definition.sound_class).u16(0xa)&4u)location[0]|=std::byte{0x80};
    if(prepared.inherit_distances)location[1]|=std::byte{1};
    std::optional<std::array<float,2>> bounds;
    if(Bytes(location).u16(0)&0x100u)bounds=distance_bounds(voice);
    const PlaybackEffect effect{prepared.loops,location,bounds,source_flags};
    voice.playback_effect=effect;
    std::vector<std::uint64_t> starts{parent};
    try {dispatch_playback_effect(audio,parent,voice.owner,effect,0,{},&starts);}
    catch(const FormatError& failure) {
      voice.playback_effect.reset();
      discard_playback_effect(audio,parent,effect);
      if(closing)throw;
      // The parent has already been admitted. An unavailable loop cannot
      // replace its result or leave a partially attached controller behind.
      starts.resize(1);
      std::cerr<<"Native playback effect admission: parent="<<parent<<" "<<failure.what()<<'\n';
    }catch(...) {
      voice.playback_effect.reset();
      discard_playback_effect(audio,parent,effect);
      erase(parent,{},PlaybackRetirement::Reset);
      throw;
    }
    try {publish_effect_starts(starts,deadline);}
    catch(...) {
      voice.playback_effect.reset();
      discard_playback_effect(audio,parent,effect);
      erase(parent,{},PlaybackRetirement::Reset);
      throw;
    }
  }
  void start_script_playback_effect(MultiplayerAudio& audio,std::uint64_t parent,const PreparedEffect& prepared,
      float control,std::optional<Vec3> position,std::optional<std::uint64_t> deadline) {
    if(!parent || !prepared.loops)return;
    const auto& voice=voices.at(parent);
    std::array<std::byte,68> location{};
    location[3]=std::byte{static_cast<unsigned char>(position.has_value())};
    if(!position)location[1]=std::byte{4}; // 18CAC0's centered 0x400 location.
    // 18CDD0's common submit adds the actual parent channel flags before
    // 128B10 copies the location later read by 224590.
    location[0]|=std::byte(voice.location_flags&0xffu);
    location[1]|=std::byte(voice.location_flags>>8);
    source_sound_location_store_tu15(location,4,control);
    PlaybackEffect where{prepared.loops,location,{},0};
    location=effect_location(voice,where);
    start_playback_effect(audio,parent,prepared,location,position?3u:1u,deadline);
  }
  bool refresh_attached_voice(Voice& voice,const MultiplayerAudio::AttachedSoundRefresh& refresh) {
    auto& attachment=*voice.source_attachment;
    auto location=attachment.location;
    if(!refresh(voice.sound,voice.owner,*attachment.marker,location)) {
      // A failed saved descriptor keeps the last admitted location. Its
      // source-channel eligibility result is a separate controller decision.
      attachment.marker.reset();
      return false;
    }
    const Bytes where(location);
    const auto route=std::to_integer<unsigned>(location[3])&15u;
    const Vec3 point{where.f32(0xc),where.f32(0x10),where.f32(0x14)};
    const Vec3 velocity{where.f32(0x1c),where.f32(0x20),where.f32(0x24)};
    if(route>1u || !std::isfinite(point.x) || !std::isfinite(point.y) || !std::isfinite(point.z) ||
        !std::isfinite(velocity.x) || !std::isfinite(velocity.y) || !std::isfinite(velocity.z))
      throw FormatError("Attached sound descriptor returned an invalid location");
    attachment.location=location;
    voice.position=route==1u?std::optional(point):std::nullopt;
    voice.velocity=velocity;
    if(voice.playback_effect_input)
      voice.playback_effect_input->forward=where.u32(0x18);
    if(voice.playback_effect) {
      auto& parent=voice.playback_effect->location;
      parent[3]=location[3];
      std::copy_n(location.begin()+0xc,0x24,parent.begin()+0xc);
    }
    refresh_playback_effect_input(voice);
    parameters(voice,parameters(voice));
    return true;
  }
  void sustain_playback_effects(MultiplayerAudio& audio,const MultiplayerAudio::AttachedSoundRefresh& refresh) {
    std::vector<std::uint64_t> parents;
    for(const auto& [id,voice]:voices)
      if(voice.playback_effect || (refresh && voice.source_attachment && voice.source_attachment->marker))parents.push_back(id);
    for(const auto id:parents) {
      const auto found=voices.find(id);
      if(found==voices.end())continue;
      auto& voice=found->second;
      // 223FB0 uses the saved object descriptor before 224040 phase 1.
      if(refresh && voice.source_attachment && voice.source_attachment->marker &&
          !refresh_attached_voice(voice,refresh) && voice.playback_effect) {
        // 12AA20 rejects the first failed descriptor if 127AA0 forces the
        // admitted sound class. The cleared marker bypasses it next frame.
        const Bytes cls(bank(voice.sound,voice.pitch_range).definition.sound_class);
        if((cls.u16(8)&0x000au) || (cls.u16(0xa)&0x0800u))continue;
      }
      if(voice.playback_effect) {
        auto effect=*voice.playback_effect;
        effect.location=effect_location(voice,effect);
        dispatch_playback_effect(audio,id,voice.owner,effect,1);
      }
    }
  }
  void complete_playback_effects(MultiplayerAudio& audio) {
    for(const auto& retired:std::exchange(retired_effects,{}))
      dispatch_playback_effect(audio,retired.parent,retired.emitter,retired.effect,2,retired.reason);
  }
 };
 std::shared_ptr<Core> core;
 State(const Cache&cache,std::uint32_t seed,const SdlSoundPlatformConfiguration&configuration,
       MultiplayerAudioObserver observer,std::uint32_t*shared):
       core(std::make_shared<Core>(cache,seed,configuration,std::move(observer),shared)){core->self=core;}
 State(std::shared_ptr<const Cache> cache,std::uint32_t seed,const SdlSoundPlatformConfiguration&configuration,
       MultiplayerAudioObserver observer,std::uint32_t*shared):
       core(std::make_shared<Core>(std::move(cache),seed,configuration,std::move(observer),shared)){core->self=core;}
};

MultiplayerAudio::MultiplayerAudio(const Cache &cache,std::uint32_t seed,
    const SdlSoundPlatformConfiguration &configuration,MultiplayerAudioObserver observer,
    std::uint32_t *shared):
    state_(std::make_unique<State>(cache,seed,configuration,std::move(observer),shared)){}
MultiplayerAudio::MultiplayerAudio(std::shared_ptr<const Cache> cache,std::uint32_t seed,
    const SdlSoundPlatformConfiguration &configuration,MultiplayerAudioObserver observer,
    std::uint32_t *shared):
    state_(std::make_unique<State>(std::move(cache),seed,configuration,std::move(observer),shared)){}
MultiplayerAudio::~MultiplayerAudio(){
  const auto state=state_->core;
  if((state->continuation_enrolled.load() || state->script_bound.load()) &&
      state->executor!=std::this_thread::get_id())std::terminate();
  state->public_alive=false;state->closing=true;state->shutdown_requested=true;state->script_epoch->alive.store(false);
  state->maybe_shutdown();
}
void MultiplayerAudio::enroll_continuation(){
  const auto state=state_->core;state->script_thread();
  if(!state->cache_owner)throw FormatError("Native Audio continuation requires a retaining Cache owner");
  if(state->closing || state->play_depth || state->completion_depth ||
      !state->voices.empty() || !state->ambience.empty() || !state->object_loops.empty() || !state->phased_loops.owners.empty() || !state->phased_loops.synchronization.empty() || !state->retired.empty() ||
      state->script_bound.load() || !state->script_preparations.empty() ||
      !state->script_closers.empty() || !state->script_retirements.empty() || !state->script_clocks.empty())
    throw FormatError("Native Audio continuation requires empty quiescent playback before script binding");
  if(state->continuation_enrolled.load())return;
  state->metadata_current();
  // This no-allocation endpoint operation validates sticky foreign-producer
  // history before the Core publishes the same exclusive producer gate.
  state->platform.enroll_continuation();
  state->continuation_enrolled.store(true);
}
void MultiplayerAudio::bind_native_sound_metadata(const MccSoundVariationProvider&input){
  auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();state->script_thread();
  input.require_current(state->cache);
  using Status=MultiplayerPreparedScriptImpulseTu15::Impl::Status;
  if(state->closing || state->play_depth || state->completion_depth ||
     !state->voices.empty() || !state->ambience.empty() || !state->object_loops.empty() || !state->phased_loops.owners.empty() || !state->phased_loops.synchronization.empty() || !state->retired.empty() ||
     !state->script_retirements.empty() ||
     std::ranges::any_of(state->script_preparations,[](const auto&p){return p->status.load()!=Status::Consumed;}))
    throw FormatError("Native sound metadata binding requires quiescent Audio");
  // Allocate before invalidating old clocks or changing cached definitions.
  const auto provider=input;auto epoch=std::make_shared<ScriptAudioEpoch>();
  state->close_script_bindings();state->banks.clear();
  state->native_metadata=provider;state->loop_metadata.reset();state->script_epoch=std::move(epoch);state->script_bound.store(true);
}
void MultiplayerAudio::bind_native_loop_metadata(const MccSoundMetadataPublication &input){
  auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();state->script_thread();
  input.require_owner(state->cache_owner);
  using Status=MultiplayerPreparedScriptImpulseTu15::Impl::Status;
  if(state->closing || state->play_depth || state->completion_depth ||
     !state->voices.empty() || !state->ambience.empty() || !state->object_loops.empty() ||
     !state->phased_loops.owners.empty() || !state->phased_loops.synchronization.empty() || !state->retired.empty() ||
     !state->script_retirements.empty() ||
     std::ranges::any_of(state->script_preparations,[](const auto &p){return p->status.load()!=Status::Consumed;}))
    throw FormatError("Immutable native loop metadata binding requires quiescent Audio");
  const auto publication=input;auto epoch=std::make_shared<ScriptAudioEpoch>();
  state->close_script_bindings();state->banks.clear();
  state->native_metadata.reset();state->loop_metadata=publication;
  state->script_epoch=std::move(epoch);state->script_bound.store(true);
}
void MultiplayerAudio::prepare(std::uint32_t sound){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();if(sound!=none && state->classic_sound(sound))(void)state->bank(sound);}
namespace {
void validate_loop_packet_parameters(const MultiplayerLoopPacketParametersTu15& value) {
  if(value.combined_amplitudes)for(const auto bits:*value.combined_amplitudes) {
    const auto amplitude=std::bit_cast<float>(bits);
    if(!std::isfinite(amplitude) || amplitude<0)throw FormatError("Combined loop has invalid mix-bin amplitudes");
  }
  if(!std::isfinite(value.pitch_cents) || !std::isfinite(value.gain_db) ||
      !std::isfinite(value.gain_control) || value.gain_control<0 || !std::isfinite(value.velocity.x) ||
      !std::isfinite(value.velocity.y) || !std::isfinite(value.velocity.z) ||
      (value.minimum_distance && !std::isfinite(*value.minimum_distance)) ||
      (value.maximum_distance && !std::isfinite(*value.maximum_distance)))
    throw FormatError("Native loop packet requires finite authored pitch/gain and caller control");
}
}
std::optional<MultiplayerAudio::VoiceReceipt> MultiplayerAudio::play_loop_packet(
    const MultiplayerLoopPacketTu15& input,std::optional<std::uint64_t> deadline,Completion completion) {
  const auto state=state_->core;State::Core::Mutation mutation(*state);
  if(input.sound==none)return {};
  validate_loop_packet_parameters(input.parameters);
  if(input.fade_in_seconds && (!std::isfinite(*input.fade_in_seconds) || *input.fade_in_seconds<0 || *input.fade_in_seconds>2147483.f))
    throw FormatError("Native loop initial fade escapes the authored duration domain");
  if(input.view>=4 || (input.position && (!std::isfinite(input.position->x) ||
      !std::isfinite(input.position->y) || !std::isfinite(input.position->z))))
    throw FormatError("Native loop packet has an invalid local view or world position");
  if(!state->classic_sound(input.sound))return {};
  const auto& bank=state->bank(input.sound,input.pitch_range);
  if(input.permutation>=bank.definition.permutations.size())
    throw FormatError("Native loop packet lost its selected authored permutation");
  const auto id=state->play(input.sound,input.parameters.gain_db,MultiplayerAudioKind::Ambient,
      input.owner,input.view,false,none,0,1,std::move(completion),1,input.position,
      deadline,{},{},nullptr,{},&input);
  if(!id)return {};return state->receipt(state->voices.at(id));
}
void MultiplayerAudio::loop_packet_parameters(const VoiceReceipt& receipt,
    const MultiplayerLoopPacketParametersTu15& input) {
  const auto state=state_->core;State::Core::Mutation mutation(*state);
  state->require_receipt(receipt);validate_loop_packet_parameters(input);
  auto& voice=state->voices.at(receipt.id_);
  if(!voice.loop_packet)throw FormatError("Native loop parameters require their actual loop packet voice");
  const auto& bank=state->bank(voice.sound,voice.pitch_range);
  const auto center=std::bit_cast<std::int16_t>(Bytes(bank.definition.pitch_ranges.at(voice.pitch_range).interval).u16(0));
  const float pitch=input.pitch_cents-float(center);
  const auto driver=source_sound_driver_pitch(bank.rate_index,std::bit_cast<std::uint32_t>(pitch),
      state->constants,{0x027f,0x1f80});
  voice.relative_rate=std::bit_cast<float>(source_sound_relative_rate(driver,bank.rate_index,
      state->constants,{0x027f,0x1f80}));
  voice.source_pitch_bits=std::bit_cast<std::uint32_t>(pitch);
  voice.loop_gain_db=input.gain_db;
  voice.gain_db=input.gain_db+source_sound_control_gain(bank.definition,input.gain_control);
  if(input.combined_amplitudes)voice.combined=State::Core::combined_bins(*input.combined_amplitudes);
  voice.velocity=input.velocity;voice.doppler=input.doppler;
  voice.minimum_distance=input.minimum_distance;voice.maximum_distance=input.maximum_distance;
  state->parameters(voice,state->parameters(voice));
}
bool MultiplayerAudio::loop_packet_accepts_input(const VoiceReceipt& receipt)const {
  const auto state=state_->core;state->script_producer();state->require_receipt(receipt);
  const auto& voice=state->voices.at(receipt.id_);
  if(!voice.loop_packet)throw FormatError("Native loop queue requires its actual loop packet voice");
  return !voice.chunks && (voice.playback?state->platform.status(*voice.playback):state->platform.status(voice.id)).accepts_input;
}
bool MultiplayerAudio::queue_loop_packet(const VoiceReceipt& receipt,unsigned permutation) {
  const auto state=state_->core;State::Core::Mutation mutation(*state);state->require_receipt(receipt);
  auto& voice=state->voices.at(receipt.id_);
  if(!voice.loop_packet)throw FormatError("Native loop queue requires its actual loop packet voice");
  const auto& bank=state->bank(voice.sound,voice.pitch_range);
  if(permutation>=bank.definition.permutations.size())throw FormatError("Native loop queue lost its selected authored permutation");
  if(voice.chunks || !(voice.playback?state->platform.status(*voice.playback):state->platform.status(voice.id)).accepts_input)return false;
  voice.forced_script_permutation=permutation;
  try{state->packet(voice,false);}catch(...){state->erase(receipt.id_);state->complete();throw;}
  return true;
}
bool MultiplayerAudio::queue_loop_packet_phase(const VoiceReceipt& receipt,std::uint32_t sound,
    unsigned pitch_range,unsigned permutation) {
  const auto state=state_->core;State::Core::Mutation mutation(*state);state->require_receipt(receipt);
  auto& voice=state->voices.at(receipt.id_);
  if(!voice.loop_packet)throw FormatError("Native loop phase requires its actual loop packet voice");
  if(voice.chunks || !(voice.playback?state->platform.status(*voice.playback):state->platform.status(voice.id)).accepts_input)return false;
  if(sound==none || !state->classic_sound(sound))return false;
  if(voice.single_sound && (voice.sound!=sound || voice.pitch_range!=pitch_range))
    throw FormatError("Single-sound loop cannot switch its retained sound or range");
  const auto& previous=state->bank(voice.sound,voice.pitch_range);
  const auto& next=state->bank(sound,pitch_range);
  if(voice.position)(void)state->bank(sound,0);
  if(permutation>=next.definition.permutations.size())
    throw FormatError("Native loop phase lost its selected authored permutation");
  if(voice.native_pcm_rate && voice.native_pcm_rate!=next.native_pcm_rate)
    throw FormatError("Native loop phase would change its published PCM storage rate");
  //222C17 uses the retained voice+90 pitch; a phase change does not draw
  //the new sound's initial pitch bounds.222D37 publishes its new definition
  //and the following222E10 frame applies that definition's gain control.
  //Both are already retained by this controller/voice. Different source
  //rates, classes, pitch-control shapes or routing still need a new owner.
  const auto& a=previous.definition;const auto& b=next.definition;
  const auto same_playback=std::equal(a.playback.begin(),a.playback.begin()+0x18,b.playback.begin()) &&
      std::equal(a.playback.begin()+0x1c,a.playback.end(),b.playback.begin()+0x1c);
  const auto same_scale=std::equal(a.scale.begin()+8,a.scale.end(),b.scale.begin()+8);
  if(previous.rate_index!=next.rate_index || previous.sound_class!=next.sound_class ||
      Bytes(a.sound).u16(0)!=Bytes(b.sound).u16(0) || !same_playback ||
      !same_scale || a.sound_class!=b.sound_class ||
      a.pitch_ranges.at(voice.pitch_range).interval!=b.pitch_ranges.at(pitch_range).interval)
    throw FormatError("Native loop phase requires its differing in-place driver-control owner");
  voice.sound=sound;voice.pitch_range=pitch_range;voice.forced_script_permutation=permutation;
  try{state->packet(voice,false);}catch(...){state->erase(receipt.id_);state->complete();throw;}
  return true;
}
void MultiplayerAudio::loop_packet_fade(const VoiceReceipt& receipt,float seconds,bool rising,std::uint16_t curve) {
  const auto state=state_->core;State::Core::Mutation mutation(*state);state->require_receipt(receipt);
  auto& voice=state->voices.at(receipt.id_);
  if(!voice.loop_packet)throw FormatError("Native loop fade requires its actual loop packet voice");
  if(!std::isfinite(seconds) || seconds<0 || seconds>2147483.f || curve>1)
    throw FormatError("Native loop fade escapes the authored duration/curve domain");
  const auto time=std::bit_cast<std::int32_t>(std::uint32_t(state->platform.elapsed_frames()/48));
  const auto current=voice.fade?source_sound_playback_fade(*voice.fade,time):(rising?-64.f:0.f);
  const auto duration=std::int32_t(seconds*1000.f);
  voice.fade=SoundPlaybackFade{curve,current,rising?-1:duration,rising?duration:-1,true};
  voice.fade_db=source_sound_playback_fade(*voice.fade,time);
  state->parameters(voice,state->parameters(voice));
}
void MultiplayerAudio::obstruction_frame(float elapsed,const SourceSoundObstructionWorldTu15& world,
    const std::function<SourceSoundObstructionPointTu15(Vec3)>& locate) {
  const auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();state->metadata_current();
  static const bool reference=std::getenv("HALO2_REFERENCE_NO_OBSTRUCTION")!=nullptr;
  state->centered_occlusion.clear();state->loaded_bsp.reset();
  if(reference || !state->loop_views_bound || !locate)return;
  if(!std::isfinite(elapsed) || elapsed<0)throw FormatError("Obstruction frame requires a finite elapsed interval");
  // 11C1B0's loaded structure BSP, which 129100 and 129790 compare with a
  // centered sound's own (location +0x2E).
  if(const auto word=world.memory?world.memory(0x474c24u,2):std::span<const std::byte>{};word.size()==2)
    state->loaded_bsp=std::int16_t(std::to_integer<unsigned>(word[0])|std::to_integer<unsigned>(word[1])<<8);
  // 127400's listener records: the object-audio views of this game frame.
  std::vector<SourceSoundObstructionPointTu15> listeners;
  for(const auto& view:state->loop_views)if(view)listeners.push_back({view->position,view->cluster,view->leaf});
  if(listeners.empty()){state->refresh_centered_gains();return;}
  std::vector<std::optional<std::vector<float>>> doors(listeners.size());
  // Line tests are the pass's whole cost (two structure raycasts a voice).
  // Each game frame retests at most 16 voices, stalest first; the rest keep
  // their last thickness, which the bend-rate easing below smooths anyway.
  constexpr std::size_t line_budget=16;
  std::vector<std::pair<unsigned,std::uint64_t>> stale;
  for(auto& [id,voice]:state->voices)if(voice.position && !voice.combined)
    stale.emplace_back(voice.line_obstruction?voice.line_age:std::numeric_limits<unsigned>::max(),id);
  std::ranges::sort(stale,std::greater<>{});
  std::set<std::uint64_t> retest;
  for(std::size_t n=0;n<std::min(line_budget,stale.size());++n)retest.insert(stale[n].second);
  // 129100: a centered sound with location flag 0x1000 in the loaded BSP
  // asks for the portal estimate (no line test) from its own cluster, at
  // the origin with no leaf. Its loop voices take the loss at once
  // (refresh_centered_gains).
  const auto centered=[&](const std::array<std::byte,68>& location){
    const Bytes l(location);const auto cluster=short_at(l,0x2c);
    if((std::to_integer<unsigned>(location[3])&15u) || !(l.u16(0)&0x1000u) || cluster<0 ||
        short_at(l,0x2e)!=*state->loaded_bsp || state->centered_occlusion.contains(cluster))return;
    if(!doors[0])doors[0]=source_sound_door_values_tu15(world,listeners[0].cluster);
    state->centered_occlusion[cluster]=source_sound_obstruction_tu15(world,*doors[0],listeners[0],
        {Vec3{},cluster,-1},true).occlusion;
  };
  if(state->loaded_bsp){
    for(const auto& [key,loop]:state->object_loops)centered(loop.location);
    for(const auto& [key,owner]:state->phased_loops.owners)centered(owner.location);
    for(const auto& [id,voice]:state->voices)if(voice.centered_location)centered(*voice.centered_location);
  }
  state->refresh_centered_gains();
  for(auto& [id,voice]:state->voices) {
    if(!voice.position || voice.combined)continue;
    std::size_t nearest{};float best{};
    for(std::size_t n=0;n<listeners.size();++n){
      const auto delta=listeners[n].position-*voice.position;
      const float squared=(delta.z*delta.z+delta.y*delta.y)+delta.x*delta.x;
      if(!n || squared<best){nearest=n;best=squared;}
    }
    if(!doors[nearest])doors[nearest]=source_sound_door_values_tu15(world,listeners[nearest].cluster);
    const auto& definition=state->banks.at({voice.sound,voice.loop_packet?voice.pitch_range:0}).definition;
    const Bytes cls(definition.sound_class);
    // 129100's flag47: the class or the sound asks for the portal estimate.
    const bool skip=(std::to_integer<unsigned>(definition.sound_class[0xa])&0x40u) || (Bytes(definition.sound).u16(0)&0x20u);
    const auto source=locate(*voice.position);
    // 221E30 hears a source in the listener's own leaf directly.
    if(!skip && retest.contains(id) && source.leaf!=listeners[nearest].leaf) {
      voice.line_obstruction=source_sound_line_obstruction_tu15(world,listeners[nearest].position,*voice.position);
      voice.line_age=0;
    }else ++voice.line_age;
    const auto result=source_sound_obstruction_tu15(world,*doors[nearest],listeners[nearest],source,skip,
        voice.line_obstruction);
    // 129790: scale by the class transmission multiplier; 220E00 eases the
    // voice toward it by the class bends per second.
    const float scale=cls.f32(0x50);
    const float obstruction=std::clamp(result.obstruction*scale,0.f,1.f),occlusion=std::clamp(result.occlusion*scale,0.f,1.f);
    const float gain=1.f-result.gain*scale;
    const auto ease=[&](float current,float target,float rate){
      if(!voice.obstructed || !(rate>0.f))return target;
      return current+std::clamp(target-current,-rate,rate);
    };
    voice.obstruction=ease(voice.obstruction,obstruction,cls.f32(0x54)*elapsed);
    voice.occlusion=ease(voice.occlusion,occlusion,cls.f32(0x58)*elapsed);
    voice.room_gain_db=gain>0.f?std::max(20.f*std::log10(gain),-64.f):-64.f;
    voice.obstructed=true;
    state->parameters(voice,state->parameters(voice));
  }
}
void MultiplayerAudio::global_sound_environment(const SourceSoundGlobalEnvironmentTu15& input) {
  const auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  auto value=input;
  for(auto& gain:value.gains)gain=std::clamp(gain,0.f,1.f);
  if(state->global_environment==value)return;
  state->global_environment=value;
  for(const auto& [id,voice]:state->voices)if(voice.position)state->parameters(voice,state->parameters(voice));
}
void MultiplayerAudio::sound_environments(const std::array<SourceSoundListenerEnvironmentTu15,2>& environments) {
  const auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  static const bool reference=std::getenv("HALO2_REFERENCE_NO_REVERB")!=nullptr;
  if(reference)return;
  std::array<SdlSoundReverb,2> reverbs{};
  for(unsigned n=0;n<2;++n) {
    reverbs[n].parameters=source_sound_reverb_i3dl2_tu15(environments[n].reverb);
    reverbs[n].speaker_gains=source_sound_reverb_speaker_gains_tu15(environments[n]);
  }
  state->platform.reverb(reverbs);
  if(!std::exchange(state->reverb_bound,true))
    for(const auto& [id,voice]:state->voices)if(voice.position)state->parameters(voice,state->parameters(voice));
}
bool MultiplayerAudio::object_loop_finished(const SourceLoopSoundRequestTu15& input)const {
  const auto state=state_->core;state->script_producer();
  const auto& owners=state->phased_loops.owners;const auto& args=input.arguments;
  auto found=owners.find({args[0],args[2]});
  if(found==owners.end() && (std::to_integer<unsigned>(input.location[3])&15u)!=0)
    found=owners.find({args[0],args[0]|0x6000u});
  if(found==owners.end() || !found->second.finished)return false;
  return std::ranges::all_of(found->second.tracks,[&](const auto& track){
    return std::ranges::none_of(track.voices,[&](const auto& voice){return state->voices.contains(voice.id);});
  });
}
void MultiplayerAudio::object_loop_request(const SourceLoopSoundRequestTu15& input) {
  const auto state=state_->core;State::Core::Mutation mutation(*state);state->metadata_current();
  State::Core::Phase phase(state->object_loop_depth);
  if(state->cache.is_mcc() && !state->native_metadata && !state->loop_metadata)
    throw FormatError("Object loop policy requires its actual converted native metadata owner");
  const auto& args=input.arguments;
  if(args[0]==none)return;
  const Bytes location(input.location);const auto type=std::to_integer<unsigned>(input.location[3])&15u;
  const auto duration=std::bit_cast<float>(args[7]);
  if(args[5]>2 || type>1 || !std::isfinite(location.f32(4)) || location.f32(4)<0 ||
      !std::isfinite(location.f32(8)) || !std::isfinite(duration) || duration<0)
    throw FormatError("Object loop request escapes its original caller domain");
  const auto key=std::pair{args[0],args[2]};auto found=state->object_loops.find(key);
  auto phased=state->phased_loops.owners.find({args[0],args[2]});
  if(phased==state->phased_loops.owners.end() && type!=0){
    const auto shared=state->phased_loops.owners.find({args[0],args[0]|0x6000u});
    if(shared!=state->phased_loops.owners.end() && shared->second.combined)phased=shared;
  }
  if(phased!=state->phased_loops.owners.end()){
    const auto& definition=phased->second.definition;
    State::Core::PhasedOutput output(*state,*this);source_loop_phased_request_tu15(state->phased_loops,output,input,definition);return;
  }
  if(found==state->object_loops.end()) {
    if(args[5]==2)return;
    const auto definition=state->cache.load_looping_sound(args[0]);
    //MCC adds lsnd route bits8/9 after the original eight predicates.
    //Keep this raw-cache mode gate separate from Xbox controller flags.
    if(state->cache.is_mcc() && (definition.flags&0x200u))return;
    const bool authored_phase=std::ranges::any_of(definition.tracks,[](const auto& track){
      return track.start!=none || track.end!=none || track.alternate!=none || track.alternate_end!=none ||
          track.alternate_transition_in!=none || track.alternate_transition_out!=none;
    });
    const bool track_profile=input.emitter_owner!=none && definition.details.empty() &&
        !(definition.flags&~0x3d8u);
    if(track_profile || (definition.flags&0x32u) || authored_phase || ((definition.flags&0x80u) && type!=0)){
      State::Core::PhasedOutput output(*state,*this);source_loop_phased_request_tu15(state->phased_loops,output,input,definition);return;
    }
    //220CCD combines (0x80) only a located source: a centered 0x80 loop is ordinary.
    if(definition.flags&0x32u)
      throw FormatError("Object loop requires its synchronization or one-shot owner");
    if(!definition.details.empty() && type!=1 && !state->loop_views_bound)
      throw FormatError("Nonspatial loop details require their actual local-listener selection owner");
    for(const auto& track:definition.tracks) {
      if(track.start!=none || track.end!=none || track.alternate!=none || track.alternate_end!=none ||
          track.alternate_transition_in!=none || track.alternate_transition_out!=none ||
          ((args[6]&1u) && (track.flags&0x14u)))
        throw FormatError("Object loop requires its authored entry/exit/alternate controller");
      if(track.loop==none || !state->classic_sound(track.loop))continue;
      const auto& bank=state->bank(track.loop);
      if(bank.definition.pitch_ranges.size()!=1 || (Bytes(bank.definition.sound).u16(0)&0x2000u))
        throw FormatError("Object loop requires its pitch-range/layer creation owner");
    }
    State::Core::ObjectLoop loop;loop.definition=definition;loop.owner=input.emitter_owner;loop.location=input.location;
    loop.tracks.resize(definition.tracks.size());for(auto& track:loop.tracks)track.control=location.f32(4);
    const auto clock=std::bit_cast<std::int32_t>(std::uint32_t(state->platform.elapsed_frames()/48));
    for(const auto& detail:definition.details)loop.detail_deadlines.push_back(
        source_loop_detail_deadline_tu15(detail.period,detail.flags,clock,state->common_secondary(),true));
    found=state->object_loops.emplace(key,std::move(loop)).first;
  }
  auto& loop=found->second;
  loop.source_flags=std::uint16_t(args[1]);
  if((args[6]&1u) && std::ranges::any_of(loop.definition.tracks,[](const auto& track){return track.flags&0x14u;}))
    throw FormatError("Object loop requires its authored alternate controller");
  if(!(std::to_integer<unsigned>(input.location[0])&2u)) {
    //220D89 copies a new location into the same channel. Moving between
    //centered and spatial output does not restart its streams or RNG bank.
    loop.location=input.location;
  }
  loop.seen=true;loop.retain=(args[6]&2u)!=0;
  loop.alternate=(args[6]&1u)!=0;loop.disable_details=(args[6]&4u)!=0;
  if(args[5]==2 && !loop.stopping) {
    for(unsigned n=0;n<loop.tracks.size();++n)if(auto voice=state->voices.find(loop.tracks[n].voice);voice!=state->voices.end()) {
      const auto& bank=state->bank(voice->second.sound,voice->second.pitch_range);
      const auto curve=std::uint16_t(!(Bytes(bank.definition.sound_class).u16(10)&0x400u));
      loop_packet_fade(state->receipt(voice->second),duration!=0?duration:loop.definition.tracks[n].fade_out,false,curve);
    }
    loop.stopping=true;
  }else if(args[5]!=2)loop.stopping=false;
}
void MultiplayerAudio::object_loop_frame(float elapsed,const AttachedSoundRefresh& refresh) {
  const auto state=state_->core;State::Core::Mutation mutation(*state);state->metadata_current();
  State::Core::Phase phase(state->object_loop_depth);
  if(!std::isfinite(elapsed) || elapsed<0)throw FormatError("Object loop frame requires a finite elapsed interval");
  // 18EE50 retires consumed sounds before 223DA0 sustains their controllers.
  if(!state->retired_effects.empty() || std::ranges::any_of(state->voices,[&](const auto& row){
      const auto& voice=row.second;
      return voice.playback_effect || (refresh && voice.source_attachment && voice.source_attachment->marker);
    }))
    update();
  {
    // 127400 gives each listener its camera's velocity: here, the change in
    // each object-audio view's position over this game frame. A jump of
    // more than 10 world units (a camera cut) reads as standing still.
    std::vector<Vec3> current;
    for(const auto& view:state->loop_views)if(view)current.push_back(view->position);
    state->listener_velocities.assign(current.size(),Vec3{});
    if(elapsed>0 && state->listener_previous.size()==current.size())
      for(std::size_t n=0;n<current.size();++n) {
        const auto moved=current[n]-state->listener_previous[n];
        if(length(moved)<=10.f)state->listener_velocities[n]=moved*(1.f/elapsed);
      }
    state->listener_previous=std::move(current);
  }
  // 21B0E0's detail pass (223670/2229C0/222166), shared by object loops and
  // phased owners: it does not depend on how a loop's tracks are scheduled.
  const auto details=[&](const LoopingSound& definition,const std::array<std::byte,68>& location,std::uint32_t owner,
      std::vector<std::int32_t>& deadlines,std::vector<State::Core::ObjectLoopDetailVoice>& voices,
      bool stopping,bool disable_details,bool alternate) {
    std::optional<Vec3> position;
    if((std::to_integer<unsigned>(location[3])&15u)==1) {
      const Bytes point(location);position=Vec3{point.f32(0xc),point.f32(0x10),point.f32(0x14)};
    }
    //223670/2229C0 retain each detail's offset relative to its actual
    //spatial parent. They do not contribute to the group's track count.
    std::erase_if(voices,[&](const auto& detail){
      const auto voice=state->voices.find(detail.voice);if(voice==state->voices.end())return true;
      //223670 gives a callback only to details born from spatial parents.
      //A centered detail keeps its independently selected listener point.
      if(detail.attached)emitter(state->receipt(voice->second),position.value_or(Vec3{})+detail.offset);
      return false;
    });
    //223670 follows spatial parents, or selects a genuine local listener
    //for a centered parent. The latter consumes its selection draw first.
    if(stopping || disable_details || definition.details.empty())return;
    if(deadlines.size()!=definition.details.size())throw FormatError("Loop details lost their authored deadlines");
    const auto clock=std::bit_cast<std::int32_t>(std::uint32_t(state->platform.elapsed_frames()/48));
    for(unsigned n=0;n<definition.details.size();++n) {
      const auto& detail=definition.details[n];
      if(detail.sound==none || deadlines[n]>=clock ||
          ((detail.flags&1u)&&alternate) || ((detail.flags&2u)&&!alternate))continue;
      std::optional<SourceLoopDetailSpatialTu15> spatial;
      const SourceLoopDetailBoundsTu15 bounds{detail.yaw,detail.pitch,detail.distance};
      if(position)spatial=source_loop_detail_spatial_tu15(location,bounds,state->common_secondary());
      else {
        if(!state->loop_views_bound)throw FormatError("Centered loop details lost their actual local-listener owner");
        std::vector<Vec3> points;for(const auto& view:state->loop_views)if(view)points.push_back(view->position);
        spatial=source_loop_detail_centered_tu15(location,bounds,points,state->common_secondary());
      }
      if(!spatial)continue;
      const auto voice=state->play(detail.sound,spatial->gain_db,MultiplayerAudioKind::Ambient,
          owner,0,false,none,0,1,{},spatial->control,spatial->position);
      if(voice)voices.push_back({voice,spatial->offset,position.has_value()});
      //222166 reschedules a spatial detail even if native PCM admission
      //failed. Never invent a successful source submission or voice.
      if(voice || position)deadlines[n]=source_loop_detail_deadline_tu15(detail.period,detail.flags,
          clock,state->common_secondary(),false);
    }
  };
  state->sustain_playback_effects(*this,refresh);
  State::Core::PhasedOutput phased(*state,*this);source_loop_phased_frame_tu15(state->phased_loops,phased,elapsed);
  for(auto& [key,owner]:state->phased_loops.owners)
    details(owner.definition,owner.location,owner.emitter,owner.detail_deadlines,owner.detail_voices,
        owner.stopping,owner.disable_details,owner.alternate);
  for(auto it=state->object_loops.begin();it!=state->object_loops.end();) {
    auto& loop=it->second;const Bytes location(loop.location);bool live=false;
    //221B5D..221B85 retires an untouched owner unless its explicit retain
    //flag and actual playback count keep it alive. Leaving PVS supplies no
    //synthetic stop request. Retire these real native streams with the owner.
    const bool output=std::ranges::any_of(loop.tracks,[&](const auto& track){return state->voices.contains(track.voice);});
    if(!loop.seen && !(loop.retain && output)) {
      for(const auto& track:loop.tracks)if(auto voice=state->voices.find(track.voice);voice!=state->voices.end())
        state->erase(voice->first);
      for(const auto& detail:loop.detail_voices)if(auto voice=state->voices.find(detail.voice);voice!=state->voices.end())
        state->erase(voice->first);
      it=state->object_loops.erase(it);continue;
    }
    std::optional<Vec3> position;
    if((std::to_integer<unsigned>(loop.location[3])&15u)==1)
      position=Vec3{location.f32(0xc),location.f32(0x10),location.f32(0x14)};
    for(unsigned n=0;n<loop.tracks.size();++n) {
      const auto& authored=loop.definition.tracks[n];auto& track=loop.tracks[n];
      if(authored.loop==none || !state->classic_sound(authored.loop))continue;
      const auto& bank=state->bank(authored.loop);auto voice=state->voices.find(track.voice);
      if(voice==state->voices.end())track.voice=0;
      else track.control=source_loop_track_gain_control_tu15(track.control,location.f32(4),
          Bytes(bank.definition.playback).f32(0xc),elapsed);
      if(!track.voice && loop.stopping)continue;
      const auto base_pitch=short_at(Bytes(bank.definition.playback),0x18);
      const auto pitch=source_sound_control_pitch(bank.definition,float(base_pitch),track.control);
      MultiplayerLoopPacketParametersTu15 parameters{pitch,authored.gain_db+location.f32(8),
          state->centered_scale(loop.location,bank.definition)};
      parameters.doppler=(loop.source_flags&2u)!=0;
      if(parameters.doppler && position)
        parameters.velocity={location.f32(0x1c),location.f32(0x20),location.f32(0x24)};
      if(location.u16(0)&4u)parameters.minimum_distance=location.f32(0x34);
      if(location.u16(0)&8u)parameters.maximum_distance=location.f32(0x38);
      const auto choose=[&]{return unsigned(source_looping_sound_permutation(bank.chances,
          state->bank(authored.loop).loop,state->common_secondary()));};
      std::optional<VoiceReceipt> receipt;
      if(!track.voice) {
        //222350 advances the common secondary word once for its constant
        //playback+18 pitch before selecting the first normal permutation.
        auto& seed=state->common_secondary();seed=seed*0x19660du+0x3c6ef35fu;
        MultiplayerLoopPacketTu15 input{authored.loop,loop.owner,0,0,choose(),parameters,position};
        input.single_sound=true;
        if(authored.flags&1u)input.fade_in_seconds=authored.fade_in;
        receipt=play_loop_packet(input);
        if(!receipt)continue;
        track.voice=receipt->id();
      }else {
        receipt=state->receipt(voice->second);validate_loop_packet_parameters(parameters);
        state->loop_location(voice->second,position);loop_packet_parameters(*receipt,parameters);
      }
      live=true;
      if(loop_packet_accepts_input(*receipt) && !queue_loop_packet(*receipt,choose()))
        throw FormatError("Object loop lost its retained native packet slot");
    }
    details(loop.definition,loop.location,loop.owner,loop.detail_deadlines,loop.detail_voices,
        loop.stopping,loop.disable_details,loop.alternate);
    loop.seen=false;
    if(loop.stopping && !live) {
      for(const auto& detail:loop.detail_voices)if(auto voice=state->voices.find(detail.voice);voice!=state->voices.end())
        state->erase(voice->first);
      it=state->object_loops.erase(it);
    }else ++it;
  }
  state->complete();
}
void MultiplayerAudio::bind_object_loop_random_source(std::function<std::uint32_t()> source){
  const auto state=state_->core;State::Core::Mutation mutation(*state);
  if(!source || state->closing || state->play_depth || state->completion_depth || !state->voices.empty() ||
      !state->object_loops.empty() || !state->phased_loops.owners.empty() || !state->phased_loops.synchronization.empty())
    throw FormatError("Native loop random binding requires its empty quiescent platform owner");
  auto domain=std::make_shared<const unsigned char>(0);
  state->loop_fresh_secondary=std::move(source);state->loop_random_domain=std::move(domain);
}
void MultiplayerAudio::first_person(unsigned view,const FirstPersonViewBinding &binding,const FirstPersonAnimationEvent &event){
  if(event.type!=1 || event.tag==none || binding.unit==none || binding.hands[0].weapon==none ||
      (binding.hands[0].flags&6)!=6)return;
  impulse(event.tag,1,MultiplayerAudioKind::FirstPerson,binding.hands[0].weapon,view);
}
std::optional<MultiplayerAudio::Voice> MultiplayerAudio::source_impulse(std::uint32_t sound,
    std::span<const std::byte,160> request,MultiplayerAudioKind kind,unsigned view,bool* priority_rejected){
  if(priority_rejected)*priority_rejected=false;
  auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  if(sound==none)return std::nullopt;
  if(!state->classic_sound(sound))return std::nullopt;
  const Bytes raw(request);const auto flags=raw.u32(0);
  if(flags&0x10u)throw FormatError("Source impulse requires its looping-controller owner");
  // 223B20 plays a forced-selection request (bit 0x400, e.g. AI dialogue) from
  // its own pitch range (+9C) and permutation (+9E), not a random choice.
  std::optional<SourceScriptSoundClockSelectionTu15> forced;
  if(flags&0x400u) {
    const auto range=std::uint8_t(raw.u16(0x9c)),permutation=std::uint8_t(raw.u16(0x9e));
    if(range>=state->bank(sound,0).definition.pitch_ranges.size() ||
        permutation>=state->bank(sound,range).definition.permutations.size())
      throw FormatError("Forced source selection escapes its authored pitch range or permutation");
    forced=SourceScriptSoundClockSelectionTu15{range,permutation};
  }
  const auto control=raw.f32(0x10);
  const auto extra=flags&0x80u?raw.f32(0x94):std::bit_cast<float>(state->distance_constants.default_extra_gain_bits);
  const auto gain=raw.f32(0x14)+extra;
  if(!std::isfinite(control)||control<0 || !std::isfinite(gain))
    throw FormatError("Source impulse has invalid authored caller gain");
  auto location=std::to_integer<unsigned>(request[0xf])&15u;
  std::optional<Vec3> position,relative;
  const auto locate=[&]{
    position.reset();relative.reset();
    if(!location)return;
    if(location>2)throw FormatError("Source impulse has an unknown location type");
    const Vec3 at{raw.f32(0x18),raw.f32(0x1c),raw.f32(0x20)};
    if(!std::isfinite(at.x)||!std::isfinite(at.y)||!std::isfinite(at.z))
      throw FormatError("Source impulse has invalid position");
    // Type 2 is in its listener's frame, Halo's forward/left/up axes; the
    // SDK's head frame is right/up/forward.
    if(location==1)position=at;else relative=Vec3{-at.y,at.z,at.x};
  };
  locate();
  const auto owner=flags&8u?raw.u32(0x50):none;
  // 223B20 consumes +0x98 only with an explicit playback reference. The
  // same retained definition owns the parent DSP and its companion loops.
  std::optional<State::Core::PreparedEffect> effect;
  if(flags&0x100u)
    if(const auto reference=state->source_effect(raw.u32(0x98)))effect=state->prepare_effect(*reference);
  std::array<std::byte,68> where{};
  std::copy_n(request.begin()+0xc,where.size(),where.begin());
  if(state->source_admission_depth)throw FormatError("Source impulse reentered static voice admission");
  State::Core::Phase choosing(state->source_admission_depth);
  const auto height=where[2]!=std::byte{}?std::optional(Bytes(where).f32(0x30)):std::nullopt;
  auto admission=state->admit_source(sound,owner,flags&0x20u?raw.u32(0x58):0u,location,height,position,relative);
  if(admission && admission->slot.source.location!=location){
    // 12B341 inherits the previous exclusive source's route nibble.
    location=admission->slot.source.location;
    where[3]=(where[3]&std::byte{0xf0})|std::byte(location);
    locate();
  }
  // The request's location carries its source velocity (+0x28, location+0x1C).
  struct PendingVelocity {std::optional<Vec3>& slot;~PendingVelocity(){slot.reset();}} pending_velocity{state->pending_velocity};
  if(position) {
    const Vec3 velocity{raw.f32(0x28),raw.f32(0x2c),raw.f32(0x30)};
    if(!std::isfinite(velocity.x)||!std::isfinite(velocity.y)||!std::isfinite(velocity.z))
      throw FormatError("Source impulse has invalid source velocity");
    state->pending_velocity=velocity;
  }
  const auto voice=state->play(sound,gain,kind,owner,view,false,none,0,1,{},control,position,
      {},forced,{},nullptr,{},nullptr,&where,effect?&*effect:nullptr,relative,admission?&*admission:nullptr);
  if(priority_rejected && admission)*priority_rejected=admission->rejected;
  if(voice && admission)state->release_displaced(*admission);
  // A centered sound with location flag 0x1000 (the request's location is
  // +0xC; its scale, +0x10, is the control) takes 129790's door loss and
  // other-BSP silence every frame, starting with this one's.
  if(voice && !location && (raw.u16(0xc)&0x1000u)) {
    auto& v=state->voices.at(voice);const auto& definition=state->bank(sound,0).definition;
    v.impulse_gain_db=v.gain_db-source_sound_control_gain(definition,control);
    v.centered_location=where;
    const float lowered=v.impulse_gain_db+source_sound_control_gain(definition,state->centered_scale(where,definition));
    if(lowered!=v.gain_db || v.playback_effect_input){
      v.gain_db=lowered;state->refresh_playback_effect_input(v);state->parameters(v,state->parameters(v));
    }
  }
  if(effect)state->start_playback_effect(*this,voice,*effect,where,raw.u16(4));
  return voice?std::optional<Voice>(voice):std::nullopt;
}
void MultiplayerAudio::impulse(std::uint32_t sound,float gain,MultiplayerAudioKind kind,std::uint32_t owner,unsigned view){
  (void)play_impulse(sound,gain,kind,owner,view);
}
std::optional<MultiplayerAudio::Voice> MultiplayerAudio::play_impulse(std::uint32_t sound,float gain,
    MultiplayerAudioKind kind,std::uint32_t owner,unsigned view,Completion completion){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  if(sound==none)return std::nullopt;
  if(!std::isfinite(gain)||gain<0)throw FormatError("Invalid native sound caller gain");
  const auto voice=state->play(sound,0,kind,owner,view,false,none,0,1,std::move(completion),gain);
  return voice?std::optional<Voice>(voice):std::nullopt;
}
std::optional<MultiplayerAudio::Voice> MultiplayerAudio::schedule_impulse(std::uint32_t sound,
    std::uint64_t frame,float control,MultiplayerAudioKind kind,std::uint32_t owner,unsigned view,Completion completion,
    std::optional<MultiplayerAudioEffect> effect){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  if(sound==none)return std::nullopt;
  if(!std::isfinite(control)||control<0)throw FormatError("Invalid native sound caller gain");
  const auto prepared=effect?std::optional(state->prepare_effect(*effect)):std::nullopt;
  const auto voice=state->play(sound,0,kind,owner,view,false,none,0,1,std::move(completion),control,{},frame,
      {},{},nullptr,{},nullptr,nullptr,prepared?&*prepared:nullptr);
  if(prepared)state->start_script_playback_effect(*this,voice,*prepared,control,{},frame);
  return voice?std::optional<Voice>(voice):std::nullopt;
}
std::shared_ptr<SourceScriptSoundClockNative64Tu15> MultiplayerAudio::make_script_sound_clock(){
  auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();state->script_thread();
  if(state->closing)throw FormatError("Native Audio is being destroyed");
  auto clock=std::make_shared<SourceScriptSoundClockNative64Tu15>();const auto epoch=state->script_epoch;
  clock->bind_audio_owner(epoch,[weak=std::weak_ptr<State::Core>(state),epoch]{
    const auto owner=weak.lock();return owner && owner->public_alive && !owner->held &&
      owner->script_epoch==epoch && epoch->alive.load();
  });
  state->script_clocks.push_back(clock);
  state->script_closers.push_back(clock->close_audio_binding());state->script_bound.store(true);return clock;
}
std::shared_ptr<SourceScriptSoundClockNative64Tu15> MultiplayerAudio::make_script_sound_clock(
    const SourceScriptSoundClockRowsTu15&input){
  auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();state->script_thread();
  state->metadata_current();const auto rows=input;
  using Status=MultiplayerPreparedScriptImpulseTu15::Impl::Status;
  if(state->closing || state->play_depth || state->completion_depth ||
     !state->voices.empty() || !state->ambience.empty() || !state->object_loops.empty() || !state->phased_loops.owners.empty() || !state->phased_loops.synchronization.empty() || !state->retired.empty() ||
     !state->script_retirements.empty() || !state->script_closers.empty() ||
     std::ranges::any_of(state->script_preparations,[](const auto&p){return p->status.load()!=Status::Consumed;}))
    throw FormatError("Restored script metadata requires quiescent Audio with a fresh clock epoch");
  // Authenticate the complete salted sound identities before registering an
  // imported clock. Selector/predicate bytes may retain a partial original
  // admission; the producer qualifies that state rather than normalizing it.
  for(const auto&row:rows)if(row.sound!=none){
    const auto definition=state->definition(row.sound);
    if(definition.datum!=row.sound)throw FormatError("Restored script metadata has a foreign sound");
  }
  auto clock=std::make_shared<SourceScriptSoundClockNative64Tu15>();
  clock->initialize_metadata(rows);const auto epoch=state->script_epoch;
  clock->bind_audio_owner(epoch,[weak=std::weak_ptr<State::Core>(state),epoch]{
    const auto owner=weak.lock();return owner && owner->public_alive && !owner->held &&
      owner->script_epoch==epoch && epoch->alive.load();
  });
  state->script_clocks.push_back(clock);
  state->script_closers.push_back(clock->close_audio_binding());state->script_bound.store(true);return clock;
}
std::optional<MultiplayerPreparedScriptImpulseTu15> MultiplayerAudio::prepare_script_impulse(
    const std::shared_ptr<SourceScriptSoundClockNative64Tu15>&input_clock,
    std::uint32_t sound,const SourceScriptSoundClockPolicyTu15&policy,
    const SourceScriptSoundClockNative64Tu15::StopRequest&stop,
    const SoundDriverFloatingPointContext&fp){
  auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();const auto clock=input_clock;state->script_thread();
  if(state->closing || !clock || !clock->audio_owner_is(state->script_epoch))
    throw FormatError("Native script preparation requires this actual Audio owner");
  state->drain_script_cancellations();if(sound==none || !state->classic_sound(sound))return {};
  // This is typed resident metadata only. PCM decode/backend admission happens
  // after the committed clock/selection phase in play_prepared_script_impulse.
  const auto definition=state->definition(sound);
  if(definition.datum!=sound)throw FormatError("Native script sound full datum differs");
  auto preparation=std::make_shared<MultiplayerPreparedScriptImpulseTu15::Impl>();
  preparation->audio_epoch=state->script_epoch;preparation->clock=clock;preparation->sound=sound;
  preparation->cancellation=state->cancellation;
  state->script_preparations.push_back(preparation);
  try{
    preparation->admission=clock->begin(sound,policy,stop,fp);
    if(!preparation->admission){preparation->status.store(MultiplayerPreparedScriptImpulseTu15::Impl::Status::Consumed);return {};}
    preparation->selection=preparation->admission->selection();
    const auto pair=preparation->selection;
    if(pair.pitch_range!=0xff && pair.permutation!=0xff &&
       (definition.pitch_ranges.size()!=1 || pair.pitch_range!=0 || pair.permutation>=definition.permutations.size()))
      throw FormatError("Native script selector outside actual original213410 namespace");
    return MultiplayerPreparedScriptImpulseTu15(std::move(preparation));
  }catch(...){
    if(preparation->admission && state->script_epoch->alive.load())(void)clock->finish_failure(*preparation->admission);
    preparation->status.store(MultiplayerPreparedScriptImpulseTu15::Impl::Status::Consumed);throw;
  }
}
std::optional<MultiplayerAudio::Voice> MultiplayerAudio::play_prepared_script_impulse(
    MultiplayerPreparedScriptImpulseTu15&input,float control,MultiplayerAudioKind kind,
    std::uint32_t owner,unsigned view,std::optional<Vec3>position,
    std::optional<std::uint64_t>frame,Completion completion,std::optional<MultiplayerAudioEffect> effect,
    const std::optional<SourceAttachedSoundLocationTu15> &source_attachment){
  return play_prepared_script_impulse_impl(input,nullptr,control,kind,owner,view,position,frame,std::move(completion),effect,source_attachment);
}
std::optional<MultiplayerAudio::Voice> MultiplayerAudio::play_prepared_script_impulse(
    MultiplayerPreparedScriptImpulseTu15&input,const MccScriptSoundWorldAccess&access,
    float control,MultiplayerAudioKind kind,std::uint32_t owner,unsigned view,
    std::optional<Vec3>position,std::optional<std::uint64_t>frame,Completion completion,
    std::optional<MultiplayerAudioEffect> effect,
    const std::optional<SourceAttachedSoundLocationTu15> &source_attachment){
  const auto retained=access;
  return play_prepared_script_impulse_impl(input,&retained,control,kind,owner,view,position,frame,std::move(completion),effect,source_attachment);
}
std::optional<MultiplayerAudio::Voice> MultiplayerAudio::play_prepared_script_impulse_impl(
    MultiplayerPreparedScriptImpulseTu15&input,const MccScriptSoundWorldAccess*first_selection,
    float control,MultiplayerAudioKind kind,std::uint32_t owner,unsigned view,
    std::optional<Vec3>position,std::optional<std::uint64_t>frame,Completion completion,
    std::optional<MultiplayerAudioEffect> effect,
    const std::optional<SourceAttachedSoundLocationTu15> &source_attachment){
  auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();state->script_thread();const auto preparation=input.impl_;
  using Status=MultiplayerPreparedScriptImpulseTu15::Impl::Status;
  if(!preparation || preparation->audio_epoch!=state->script_epoch || !preparation->admission)
    throw FormatError("Native script preparation belongs to another Audio owner");
  state->metadata_current();
  if(first_selection){
    if(!state->native_metadata || !state->shared_variation_random)
      throw FormatError("Native first permutation requires converted metadata and shared creation RNG");
    first_selection->require_metadata_owner(state->cache,*state->native_metadata);
  }
  // Before resource decode, gain/pitch RNG, observer or backend calls.
  if(!preparation->clock->admission_pending(*preparation->admission))
    throw FormatError("Native script preparation has stale clock generation");
  auto expected=Status::Pending;
  if(!preparation->status.compare_exchange_strong(expected,Status::Consumed)){
    state->drain_script_cancellations();throw FormatError("Native script preparation already consumed or canceled");
  }
  std::optional<Voice> id;std::optional<SourceScriptSoundClockVoice64Tu15> receipt;
  try{
    const auto* source_location=source_attachment?&source_attachment->location:nullptr;
    const auto route=source_location?std::to_integer<unsigned>((*source_location)[3])&15u:0u;
    if(source_attachment && source_attachment->marker && (owner==none || route!=1u))
      throw FormatError("Attached script sound requires a spatial object owner");
    std::optional<Vec3> relative,velocity;
    if(source_location){
      const Bytes where(*source_location);
      control=where.f32(4);
      const Vec3 point{where.f32(0xc),where.f32(0x10),where.f32(0x14)};
      position.reset();
      if(route==1){
        position=point;
        velocity=Vec3{where.f32(0x1c),where.f32(0x20),where.f32(0x24)};
      }else if(route==2)relative=Vec3{-point.y,point.z,point.x};
      else if(route)throw FormatError("Script sound has an unknown source location type");
    }
    const auto finite=[](const auto &v){return !v || (std::isfinite(v->x)&&std::isfinite(v->y)&&std::isfinite(v->z));};
    if(!std::isfinite(control)||control<0 ||
       !finite(position) || !finite(relative) || !finite(velocity))
      throw FormatError("Invalid prepared native script sound input");
    auto record=std::make_shared<State::Core::ScriptVoiceRecord>();
    const auto prepared_effect=effect?std::optional(state->prepare_effect(*effect)):std::nullopt;
    state->pending_velocity=velocity;
    struct PendingVelocity {std::optional<Vec3>& slot;~PendingVelocity(){slot.reset();}} pending_velocity{state->pending_velocity};
    const auto voice=state->play(preparation->sound,0,kind,owner,view,false,none,0,1,
        std::move(completion),control,position,frame,preparation->selection,record,first_selection,
        {},nullptr,source_location,prepared_effect?&*prepared_effect:nullptr,relative);
    if(!voice){(void)preparation->clock->finish_failure(*preparation->admission);return {};}
    id=voice;
    const auto found=state->voices.find(voice);
    if(found==state->voices.end() || found->second.script_record!=record || !record->current)
      throw FormatError("Native script voice not published by actual Audio owner");
    if(source_attachment && source_attachment->marker)
      found->second.source_attachment=source_attachment;
    const auto epoch=state->script_epoch;const auto platform=state->platform_storage;
    const std::weak_ptr<SdlSoundPlatform> weak_platform=platform;
    const std::weak_ptr<State::Core> weak_core=state;
    const auto playback=found->second.playback;
    receipt=SourceScriptSoundClockVoice64Tu15::published(epoch,platform,record,voice,[epoch,weak_core,weak_platform,record,voice,playback]{
      const auto owner=weak_core.lock();if(!owner || !owner->public_alive || owner->held || owner->script_epoch!=epoch)return false;
      if(!epoch->alive.load() || !record->current || record->id!=voice)return false;
      const auto output=weak_platform.lock();if(!output)return false;
      if(playback)(void)output->status(*playback);else (void)output->status(voice);return true;
    });
    record->clock=preparation->clock;record->admission=preparation->admission;
    record->source_voice=receipt->impl_;
    if(!preparation->clock->finish_voice(*preparation->admission,*receipt))
      throw FormatError("Native script voice lost its actual clock admission");
    record->retirement=preparation->clock->retirement_callback(*preparation->admission,*receipt);
    if(prepared_effect){
      if(source_location){
        if(std::getenv("HALO2_NATIVE_PLAYBACK_EFFECT_TRACE")){
          constexpr std::string_view digits="0123456789abcdef";
          std::string encoded;
          encoded.reserve(source_location->size()*2);
          for(const auto byte:*source_location) {
            const auto value=std::to_integer<unsigned>(byte);
            encoded.push_back(digits[value>>4]);
            encoded.push_back(digits[value&15u]);
          }
          std::cout<<"Native attached script location: parent="<<voice<<" sound="<<preparation->sound
                   <<" owner="<<owner<<" location="<<encoded<<'\n';
        }
        state->start_playback_effect(*this,voice,*prepared_effect,*source_location,route?3u:1u,frame);
      }else state->start_script_playback_effect(*this,voice,*prepared_effect,control,position,frame);
    }
    return voice;
  }catch(...){
    const auto failure=std::current_exception();
    if(id && state->voices.contains(*id))try{state->erase(*id);}catch(...){}
    if(state->script_epoch->alive.load())try{
      if(receipt)(void)preparation->clock->retired(*preparation->admission,*receipt);
      (void)preparation->clock->finish_failure(*preparation->admission);
    }catch(...){}
    try{state->complete();}catch(...){}
    std::rethrow_exception(failure);
  }
}
void MultiplayerAudio::cancel_prepared_script_impulse(MultiplayerPreparedScriptImpulseTu15&input){
  auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();state->script_thread();const auto preparation=input.impl_;
  if(!preparation || preparation->audio_epoch!=state->script_epoch)
    throw FormatError("Native script cancellation belongs to another Audio owner");
  input.request_cancel();state->drain_script_cancellations();
}
bool MultiplayerAudio::request_script_stop(const SourceScriptSoundClockVoice64Tu15&input){
  auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();state->script_thread();const auto receipt=input;
  if(state->closing || !receipt.audio_owner_is(state->script_epoch,state->platform_storage))
    throw FormatError("Native script stop requires this actual Audio owner");
  const auto found=state->voices.find(receipt.id());
  if(found==state->voices.end())return false;
  auto&voice=found->second;
  if(!voice.script_record || !voice.script_record->current ||
     !receipt.voice_record_is(voice.script_record))
    throw FormatError("Native script stop lost actual published voice record");
  const auto time=std::bit_cast<std::int32_t>(std::uint32_t(state->platform.elapsed_frames()/48));
  // No observer/backend callback runs while the actual record is borrowed.
  // Sample any active fade at this time, including a repeated stop request.
  auto fade=voice.fade.value_or(SoundPlaybackFade{0,0,0,0,false});
  source_sound_request_stop_tu15(fade,time);voice.fade=fade;
  // 128ED2 calls 224540 before the fading parent leaves the device. The
  // wrapper dispatches reason 1 and detaches, so later retirement is silent.
  state->defer_effect_retirement(voice,State::Core::PlaybackRetirement::Explicit);
  state->complete_playback_effects(*this);
  return true;
}
void MultiplayerAudio::listeners(std::span<const Vec3> positions,
    std::span<const SourceObjectAudioViewTu15::Orientation> orientations){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  state->metadata_current();
  if(positions.size()>4)throw FormatError("World audio exceeds original local listener count");
  if(!orientations.empty() && orientations.size()!=positions.size())
    throw FormatError("World audio listener frames differ from its positions");
  const auto finite=[](Vec3 p){return std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.z);};
  for(const auto &p:positions)if(!finite(p))
    throw FormatError("World audio listener has nonfinite position");
  for(const auto &o:orientations)if(!finite(o.forward) || !finite(o.up))
    throw FormatError("World audio listener has a nonfinite head frame");
  state->listeners.assign(positions.begin(),positions.end());
  state->listener_frames.assign(positions.size(),std::nullopt);
  for(std::size_t n=0;n<orientations.size();++n)state->listener_frames[n]=orientations[n];
  state->loop_views={};state->loop_views_bound=false;
  for(auto& [id,v]:state->voices)if(v.position || (v.head_relative && v.playback_effect_input)){
    state->refresh_playback_effect_input(v);state->parameters(v,state->parameters(v));
  }
}
void MultiplayerAudio::object_loop_listeners(std::size_t bsp,const SourceObjectAudioViewsTu15& views){
  const auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();state->metadata_current();
  auto geometry=state->loop_bsp;
  if(!geometry || state->loop_bsp_index!=bsp)
    geometry=std::make_shared<const MultiplayerAudioBsp>(state->cache.load_multiplayer_audio_bsp(bsp));
  const auto finite=[](Vec3 value){return std::isfinite(value.x)&&std::isfinite(value.y)&&std::isfinite(value.z);};
  std::vector<Vec3> positions;
  std::vector<std::optional<SourceObjectAudioViewTu15::Orientation>> frames;
  for(const auto& view:views)if(view){
    if(!finite(view->position) || view->cluster< -1 || view->leaf< -1 ||
        (view->cluster>=0 && std::size_t(view->cluster)>=geometry->clusters.size()) ||
        (view->leaf>=0 && (std::size_t(view->leaf)>=geometry->leaf_clusters.size() ||
            geometry->leaf_clusters[std::size_t(view->leaf)]!=view->cluster)) ||
        (view->leaf==-1 && view->cluster!=-1) ||
        (view->orientation && (!finite(view->orientation->forward)||!finite(view->orientation->up))))
      throw FormatError("Object-loop listener differs from its submitted camera/BSP location");
    positions.push_back(view->position);
    frames.push_back(view->orientation);
  }
  state->loop_views=views;state->loop_bsp=std::move(geometry);state->loop_bsp_index=bsp;state->loop_views_bound=true;
  state->listeners.swap(positions);
  state->listener_frames.swap(frames);
  for(auto& [id,voice]:state->voices)if(voice.position || (voice.head_relative && voice.playback_effect_input)){
    state->refresh_playback_effect_input(voice);state->parameters(voice,state->parameters(voice));
  }
}
std::optional<SourceLoopCombinedListenerInputTu15> MultiplayerAudio::combined_loop_listener(
    std::span<const std::byte,68> location,std::uint32_t maximum)const{
  const auto state=state_->core;state->script_producer();state->metadata_current();
  if(!state->loop_views_bound || !state->loop_bsp)
    throw FormatError("Combined loop requires its submitted camera/BSP listener frame");
  const auto selected=source_loop_combined_listener_tu15(location,maximum,*state->loop_bsp,state->loop_views,{0x027f,0x1f80});
  if(selected.listener==none)return {};
  return SourceLoopCombinedListenerInputTu15{selected.local_point,selected.distance};
}
void MultiplayerAudio::emitter_impl(Voice id,Vec3 position){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  state->metadata_current();
  if(!std::isfinite(position.x)||!std::isfinite(position.y)||!std::isfinite(position.z))
    throw FormatError("World audio emitter has nonfinite position");
  auto &voice=state->voices.at(id);
  if(!voice.position)throw FormatError("Centered audio voice cannot acquire a world emitter");
  voice.position=position;
  state->refresh_playback_effect_input(voice);
  state->parameters(voice,state->parameters(voice));
}
bool MultiplayerAudio::present_world_impulse(std::uint32_t sound,Vec3 at,float control,
    MultiplayerAudioKind kind,std::uint32_t owner) {
  auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  if(sound==none || !state->classic_sound(sound))return false;
  if(!std::isfinite(at.x)||!std::isfinite(at.y)||!std::isfinite(at.z)||!std::isfinite(control)||control<0)
    throw FormatError("Invalid world audio emitter or caller control");
  if(state->source_admission_depth)throw FormatError("World impulse reentered static voice admission");
  State::Core::Phase choosing(state->source_admission_depth);
  auto admission=state->admit_source(sound,owner,0,1,{},at,{});
  std::optional<Vec3> position=at,relative;
  if(admission && admission->slot.source.location!=1) {
    position.reset();
    if(admission->slot.source.location==2)relative=Vec3{-at.y,at.z,at.x};
  }
  // Keep the direct route's authored control and location defaults. There
  // is no raw effect reference or callback on a presentation-only event.
  const auto voice=state->play(sound,0,kind,owner,0,false,none,0,1,{},control,position,
      {},{},{},nullptr,{},nullptr,nullptr,nullptr,relative,admission?&*admission:nullptr);
  if(voice && admission)state->release_displaced(*admission);
  return voice || (admission && admission->rejected);
}
void MultiplayerAudio::impulse_at(std::uint32_t sound,Vec3 position,float control,
    MultiplayerAudioKind kind,std::uint32_t owner){
  (void)play_impulse_at(sound,position,control,kind,owner);
}
std::optional<MultiplayerAudio::Voice> MultiplayerAudio::play_impulse_at(std::uint32_t sound,Vec3 position,float control,
    MultiplayerAudioKind kind,std::uint32_t owner){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  if(sound==none)return {};
  if(!std::isfinite(position.x)||!std::isfinite(position.y)||!std::isfinite(position.z)||!std::isfinite(control)||control<0)
    throw FormatError("Invalid world audio emitter or caller control");
  const auto id=state->play(sound,0,kind,owner,0,false,none,0,1,{},control,position);
  return id?std::optional<Voice>(id):std::nullopt;
}
std::optional<MultiplayerAudio::Voice> MultiplayerAudio::schedule_impulse_at(std::uint32_t sound,Vec3 position,
    std::uint64_t frame,float control,MultiplayerAudioKind kind,std::uint32_t owner,
    std::optional<MultiplayerAudioEffect> effect){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  if(sound==none)return {};
  if(!std::isfinite(position.x)||!std::isfinite(position.y)||!std::isfinite(position.z)||!std::isfinite(control)||control<0)
    throw FormatError("Invalid world audio emitter or caller control");
  const auto prepared=effect?std::optional(state->prepare_effect(*effect)):std::nullopt;
  const auto id=state->play(sound,0,kind,owner,0,false,none,0,1,{},control,position,frame,
      {},{},nullptr,{},nullptr,nullptr,prepared?&*prepared:nullptr);
  if(prepared)state->start_script_playback_effect(*this,id,*prepared,control,position,frame);
  return id?std::optional<Voice>(id):std::nullopt;
}
std::vector<MultiplayerAudio::Voice> MultiplayerAudio::interface_loop(std::uint32_t tag,std::uint32_t owner,unsigned view) {auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  state->metadata_current();
  const auto definition=state->cache.load_looping_sound(tag);
  if(state->cache.is_mcc() && (definition.flags&0x200u))return {};
  if(definition.flags&2u)throw FormatError("Interface loop requires ordinary retained looping sound");
  std::vector<Voice> voices;
  try {
    for(unsigned n=0;n<definition.tracks.size();++n) {
      const auto &track=definition.tracks[n];
      if(track.start!=none || track.end!=none || track.fade_in!=0)
        throw FormatError("Interface loop requires additional authored start/end/fade-in owner");
      if(track.loop!=none)if(const auto voice=state->play(track.loop,track.gain_db,
          MultiplayerAudioKind::Shield,owner,view,true,tag,n))voices.push_back(voice);
    }
  }catch(...) {for(const auto id:voices)stop_voice_impl(id);throw;}
  return voices;
}
void MultiplayerAudio::stop_voice_impl(Voice id) {auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  if(auto found=state->voices.find(id);found!=state->voices.end()) {
    auto &v=found->second;
    if(v.fade)return;
    if(v.loop && v.loop_tag!=none) {
      const auto track=state->cache.load_looping_sound(v.loop_tag).tracks.at(v.track);
      if((track.flags&2u) && track.fade_out>0) {
        //21A250 phase2 retains the authored track fade.12A810 chooses the
        //playback curve from sound-class bit10 and uses the sound clock.
        const auto &bank=state->bank(v.sound,v.pitch_range);
        const auto curve=std::uint16_t(!(Bytes(bank.definition.sound_class).u16(10)&0x400u));
        v.fade=SoundPlaybackFade{curve,v.fade_db,std::int32_t(track.fade_out*1000.f),-1,true};
        return;
      }
    }
    state->erase(id,{},State::Core::PlaybackRetirement::Explicit);
  }
  state->complete();
  state->complete_playback_effects(*this);
}
bool MultiplayerAudio::voice_active(Voice id) const {auto state=state_->core;state->script_producer();return state->voices.contains(id);}
void MultiplayerAudio::ambient(std::span<const MultiplayerAmbientTarget> targets,float elapsed){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  state->metadata_current();
  if(!std::isfinite(elapsed)||elapsed<0)throw FormatError("Invalid ambient elapsed time");
  std::set<std::uint32_t> selected;
  for(const auto &target:targets){selected.insert(target.sound);auto found=state->ambience.find(target.sound);
    if(found==state->ambience.end()){
      const auto definition=state->cache.load_looping_sound(target.sound);
      if(state->cache.is_mcc() && (definition.flags&0x200u))continue;
      if(definition.flags&2)throw FormatError("One-shot ambient collection requires its original owner");
      State::Core::Ambient a;a.gain=target.gain;a.linear_db=sound_db_to_linear(-64);a.target=target;
      try{for(unsigned i=0;i<definition.tracks.size();++i){const auto &track=definition.tracks[i];
        if(track.start!=none || track.end!=none)
          throw FormatError("Ambient start/end transition owner is unavailable");
        // Normal lane only. Original21A250's phase0/alternate0 traversal
        // selects track+20, or NONE. Populated alternate rain does not admit
        // a voice without the separate actual alternate/weather producer.
        // Unchanged Base/1.1/1.5 slices cover every resident track on23 maps.
        if(track.loop==none)continue;
        if(const auto voice=state->play(track.loop,track.gain_db,MultiplayerAudioKind::Ambient,none,0,true,target.sound,i,a.gain*a.linear_db))a.voices.push_back(voice);}}
      catch(...){for(auto v:a.voices)state->erase(v);throw;}
      found=state->ambience.emplace(target.sound,std::move(a)).first;
    }
    found->second.target=target;
  }
  for(auto it=state->ambience.begin();it!=state->ambience.end();){auto &a=it->second;
    const float step=elapsed/a.target.fade_seconds;
    const bool retain=selected.contains(it->first);const float target_db=retain?sound_db_to_linear(a.target.gain_db):0;
    a.linear_db+=pin(target_db-a.linear_db,-step,step);
    a.gain+=pin((retain?a.target.gain:0)-a.gain,-step,step);
    if(!retain&&std::abs(a.linear_db)<.0001f){for(auto v:a.voices)state->erase(v);it=state->ambience.erase(it);continue;}
    for(const auto id:a.voices){auto &v=state->voices.at(id);v.ambient_gain=a.gain*a.linear_db;state->parameters(v,state->parameters(v));}
    ++it;
  }
}
std::string MultiplayerAudio::speaker_layout(unsigned layout){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();return state->platform.speaker_layout(layout);}
void MultiplayerAudio::paused(bool paused){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  state->metadata_current();
  if(state->paused==paused)return;
  state->paused=paused;
  if(paused)state->platform.paused(true);
  for(const auto &[id,v]:state->voices)state->parameters(v,state->parameters(v));
  if(!paused)state->platform.paused(false);
}
SdlSoundVoiceParameters MultiplayerAudio::voice_parameters(Voice id)const{auto state=state_->core;state->script_producer();
  return state->parameters(state->voices.at(id));
}
SdlSoundPlaybackPosition MultiplayerAudio::playback_position(Voice id)const{auto state=state_->core;state->script_producer();
  if(const auto found=state->voices.find(id);found!=state->voices.end() && found->second.playback)
    return state->platform.playback_position(*found->second.playback);
  // Packet observation precedes Core map publication. Preserve this existing
  // read-only view of the real submitted stream; it cannot mint authority.
  return state->platform.playback_position(id);
}
void MultiplayerAudio::master_volume(float gain){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  state->metadata_current();
  if(!std::isfinite(gain)||gain<0||gain>1)throw FormatError("Invalid native master volume");
  state->master=gain;
  for(const auto &[id,v]:state->voices)state->parameters(v,state->parameters(v));
}
void MultiplayerAudio::class_gains(const std::array<float,sound_class_count> &gains){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  state->metadata_current();
  for(const auto x:gains)if(!std::isfinite(x)||x<-64||x>0)throw FormatError("Invalid native source class gain");
  state->class_gain=gains;for(const auto &[id,v]:state->voices)state->parameters(v,state->parameters(v));
}
void MultiplayerAudio::update(){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  state->metadata_current();
  state->drain_script_cancellations();
  const auto time=std::bit_cast<std::int32_t>(std::uint32_t(state->platform.elapsed_frames()/48));
  for(auto it=state->voices.begin();it!=state->voices.end();){auto &v=it->second;
    if(v.fade) {
      v.fade_db=source_sound_playback_fade(*v.fade,time);
      const auto elapsed=std::bit_cast<std::int32_t>(std::uint32_t(time)-std::uint32_t(v.fade->start));
      const bool falling=v.fade->start>v.fade->end;
      if(falling && (v.fade_db+v.gain_db<=-64.f || elapsed>=0)) {
        const auto id=v.id;++it;state->erase(id,{},State::Core::PlaybackRetirement::Fade);continue;
      }
      if(!falling && std::bit_cast<std::int32_t>(std::uint32_t(time)-std::uint32_t(v.fade->end))>=0)
        v.fade.reset();
      state->parameters(v,state->parameters(v));
    }
    bool completed=false,failed=false;
    std::optional<SdlSoundCompletion> packet;
    while(auto c=state->completion(v)){completed=true;packet=c->value;failed|=c->value.status!=SdlSoundCompletionStatus::Success;state->acknowledge(v,*c);}
    if(v.chunked_packet && !failed)try{(void)state->pump_chunks(v);}
      catch(...){const auto id=v.id;++it;state->erase(id);state->complete();throw;}
    if(completed){if(v.chunked_packet && !failed &&
          (v.chunks || (v.playback?state->platform.status(*v.playback):state->platform.status(v.id)).pending_packets)){++it;}
      else if(v.loop&&!failed){state->packet(v,true);if(state->closing)break;++it;}
      else{const auto id=v.id;++it;state->erase(id,packet);}}
    else ++it;
  }
  state->complete();
  state->complete_playback_effects(*this);
}
void MultiplayerAudio::stop(){auto state=state_->core;State::Core::Mutation mutation(*state);state->script_producer();
  while(!state->voices.empty())state->erase(state->voices.begin()->first,{},State::Core::PlaybackRetirement::Reset);
  state->ambience.clear();state->object_loops.clear();state->phased_loops={};state->retired_effects.clear();
  state->complete();state->drain_script_cancellations();}
std::size_t MultiplayerAudio::voices()const{auto state=state_->core;state->script_producer();return state->voices.size();}
std::vector<float> MultiplayerAudio::render(std::size_t frames){auto state=state_->core;state->script_producer();state->metadata_current();return state->platform.render(frames);}
std::uint64_t MultiplayerAudio::mixed_frames()const{auto state=state_->core;state->script_producer();return state->platform.rendered_frames();}
std::uint64_t MultiplayerAudio::presentation_frames()const{auto state=state_->core;state->script_producer();return state->platform.presentation_frames();}
bool MultiplayerAudio::continuation_enrolled()const noexcept{
  const auto&c=*state_->core;return c.executor==std::this_thread::get_id() && c.public_alive && !c.closing &&
    c.continuation_enrolled.load() && c.script_epoch->alive.load();
}
bool MultiplayerAudio::VoiceReceipt::same(const VoiceReceipt&b)const noexcept{
  return owner_pointer_==b.owner_pointer_ && !owner_.owner_before(b.owner_) && !b.owner_.owner_before(owner_) &&
    id_==b.id_ && epoch_==b.epoch_ && record_.get()==b.record_.get() &&
    !record_.owner_before(b.record_) && !b.record_.owner_before(record_);
}
std::optional<MultiplayerAudio::VoiceReceipt> MultiplayerAudio::play_impulse_receipt(std::uint32_t sound,float control,
    MultiplayerAudioKind kind,std::uint32_t owner,unsigned view,Completion completion){
  const auto c=state_->core;State::Core::Mutation operation(*c);
  if(!c->continuation_enrolled.load())throw FormatError("Native Audio typed playback requires explicit enrollment");
  const auto id=play_impulse(sound,control,kind,owner,view,std::move(completion));
  if(!id)return {};return state_->core->receipt(state_->core->voices.at(*id));
}
std::optional<MultiplayerAudio::VoiceReceipt> MultiplayerAudio::schedule_impulse_receipt(std::uint32_t sound,std::uint64_t frame,
    float control,MultiplayerAudioKind kind,std::uint32_t owner,unsigned view,Completion completion){
  const auto c=state_->core;State::Core::Mutation operation(*c);
  if(!c->continuation_enrolled.load())throw FormatError("Native Audio typed playback requires explicit enrollment");
  const auto id=schedule_impulse(sound,frame,control,kind,owner,view,std::move(completion));
  if(!id)return {};return c->receipt(c->voices.at(*id));
}
std::optional<MultiplayerAudio::VoiceReceipt> MultiplayerAudio::play_impulse_at_receipt(std::uint32_t sound,Vec3 point,
    float control,MultiplayerAudioKind kind,std::uint32_t owner){
  const auto c=state_->core;State::Core::Mutation operation(*c);
  if(!c->continuation_enrolled.load())throw FormatError("Native Audio typed playback requires explicit enrollment");
  const auto id=play_impulse_at(sound,point,control,kind,owner);
  if(!id)return {};return state_->core->receipt(state_->core->voices.at(*id));
}
std::vector<MultiplayerAudio::VoiceReceipt> MultiplayerAudio::interface_loop_receipts(std::uint32_t sound,
    std::uint32_t owner,unsigned view){
  const auto c=state_->core;State::Core::Mutation operation(*c);
  if(!c->continuation_enrolled.load())throw FormatError("Native Audio typed playback requires explicit enrollment");
  const auto ids=interface_loop(sound,owner,view);std::vector<VoiceReceipt> out;
  try{out.reserve(ids.size());
    for(const auto id:ids)out.push_back(c->receipt(c->voices.at(id)));return out;
  }catch(...){
    const auto failure=std::current_exception();
    for(const auto id:ids)if(c->voices.contains(id))try{c->erase(id);}catch(...){}
    try{c->complete();}catch(...){}std::rethrow_exception(failure);
  }
}
std::optional<MultiplayerAudio::VoiceReceipt> MultiplayerAudio::play_companion_impulse(std::uint32_t sound,float control,
    MultiplayerAudioKind kind,std::uint32_t owner,unsigned view,CompanionCompletion companion){
  const auto state=state_->core;State::Core::Mutation operation(*state);
  if(sound==none)return {};
  if(!state->continuation_enrolled.load() || companion.owner.expired() || !companion.branch ||
      !companion.branch.use_count() || !companion.dispatch)
    throw FormatError("Native Audio companion requires its real enrolled owner and branch");
  if(!std::isfinite(control)||control<0)throw FormatError("Invalid native sound caller control");
  const auto id=state->play(sound,0,kind,owner,view,false,none,0,1,{},control,{},{},{},{},nullptr,std::move(companion));
  if(!id)return {};return state->receipt(state->voices.at(id));
}
void MultiplayerAudio::emitter(Voice id,Vec3 point){
  const auto c=state_->core;c->script_producer();c->raw_mutation();emitter_impl(id,point);
}
void MultiplayerAudio::emitter(const VoiceReceipt&r,Vec3 point){
  const auto c=state_->core;c->script_producer();c->require_receipt(r);emitter_impl(r.id_,point);
}
void MultiplayerAudio::stop_voice(Voice id){
  const auto c=state_->core;c->script_producer();c->raw_mutation();stop_voice_impl(id);
}
void MultiplayerAudio::stop_voice(const VoiceReceipt&r){
  const auto c=state_->core;c->script_producer();c->require_receipt(r);stop_voice_impl(r.id_);
}
bool MultiplayerAudio::voice_active(const VoiceReceipt&r)const{
  const auto c=state_->core;c->script_producer();return c->accepts(r);
}
SdlSoundVoiceParameters MultiplayerAudio::voice_parameters(const VoiceReceipt&r)const{
  const auto c=state_->core;c->script_producer();c->require_receipt(r);return c->parameters(c->voices.at(r.id_));
}
SdlSoundPlaybackPosition MultiplayerAudio::playback_position(const VoiceReceipt&r)const{
  const auto c=state_->core;c->script_producer();c->require_receipt(r);
  const auto&v=c->voices.at(r.id_);return c->platform.playback_position(*v.playback);
}

struct MultiplayerAudio::ContinuationSnapshot {
  using Core=State::Core;
  struct Values {
    decltype(Core::banks) banks;
    decltype(Core::voices) voices;
    decltype(Core::ambience) ambience;
    decltype(Core::object_loops) object_loops;
    SourceLoopPhasedStateTu15 phased_loops;
    decltype(Core::retired) retired;
    decltype(Core::retired_effects) retired_effects;
    decltype(Core::listeners) listeners;
    decltype(Core::listener_frames) listener_frames;
    decltype(Core::listener_velocities) listener_velocities,listener_previous;
    decltype(Core::loop_views) loop_views;
    decltype(Core::loop_bsp) loop_bsp;
    std::size_t loop_bsp_index{};bool loop_views_bound{};
    SoundLocalRandom random{0};
    std::array<float,sound_class_count> class_gain{};
    float master{};std::uint64_t next_packet{};bool paused{},script_bound{};
    std::optional<MccSoundVariationProvider> native_metadata;
    std::optional<MccSoundMetadataPublication> loop_metadata;
    std::shared_ptr<ScriptAudioEpoch> script_epoch;
    decltype(Core::script_preparations) preparations;
    decltype(Core::script_closers) closers;
    decltype(Core::script_retirements) retirements;
    decltype(Core::script_clocks) clocks;
    std::shared_ptr<ScriptCancellationDomain> cancellation;
  } values;
  struct Record {
    std::shared_ptr<const Core::ScriptVoiceRecord> source;
    std::uint64_t id{};bool current{},retirement{};
    std::weak_ptr<SourceScriptSoundClockNative64Tu15> clock;
    std::optional<SourceScriptSoundClockAdmission64Tu15> admission;
    std::optional<SourceScriptSoundClockVoice64Tu15> voice;
  };
  struct Clock {
    std::shared_ptr<SourceScriptSoundClockNative64Tu15> owner;
    SourceScriptSoundClockNative64Tu15::Checkpoint checkpoint;
  };
  struct Preparation {
    std::shared_ptr<const MultiplayerPreparedScriptImpulseTu15::Impl> source;
    MultiplayerPreparedScriptImpulseTu15::Impl::Status status{};
    std::shared_ptr<SourceScriptSoundClockNative64Tu15> clock;
    std::optional<SourceScriptSoundClockAdmission64Tu15> admission;
    std::uint32_t sound{};SourceScriptSoundClockSelectionTu15 selection;
  };
  std::weak_ptr<Core> owner;const Core* owner_pointer{};
  std::shared_ptr<const Cache> cache;
  SdlSoundPlatform::Checkpoint platform;
  std::vector<Record> records;
  std::vector<Clock> clocks;
  std::vector<Preparation> preparations;
  std::vector<CompanionVoice> companions;
  std::uint32_t* auxiliary{};std::optional<std::uint32_t> auxiliary_value;
  std::shared_ptr<const unsigned char> loop_random_domain;
  std::uint64_t source_epoch{};
};
struct MultiplayerAudio::ContinuationPrepared {
  using Core=State::Core;
  enum class Phase {Pending,CancelRequested,Committing,Consumed};
  std::atomic<Phase> phase{Phase::Pending};
  const std::thread::id executor=std::this_thread::get_id();
  std::weak_ptr<Core> owner;const Core* owner_pointer{};
  std::shared_ptr<const ContinuationSnapshot> source;
  ContinuationSnapshot::Values values;
  SdlSoundPlatform::PreparedReplacement platform;
  struct Clock {
    std::shared_ptr<SourceScriptSoundClockNative64Tu15> owner;
    SourceScriptSoundClockNative64Tu15::PreparedReplacement prepared;
  };
  struct Receipt {VoiceReceipt source,target;};
  struct ScriptPreparation {
    std::shared_ptr<const MultiplayerPreparedScriptImpulseTu15::Impl> source;
    std::shared_ptr<MultiplayerPreparedScriptImpulseTu15::Impl> target;
    bool issued{};
  };
  std::vector<Clock> clocks;
  std::vector<Receipt> receipts;
  std::vector<ScriptPreparation> preparations;
  std::optional<EffectAudioAuxiliary> auxiliary;
  // A transferable preparation never owns a native/timing exclusion. The
  // actual prospective aggregate retains the creator-owned native scope.
  std::optional<MccSoundVariationProvider::NativeBinding> native_target;
  std::shared_ptr<const unsigned char> publication_record=std::make_shared<const unsigned char>(0);
  std::shared_ptr<const unsigned char> swap_publication_record=publication_record;
  std::uint64_t expected_revision{},target_epoch{},installed_revision{};
  std::shared_ptr<ScriptCancellationDomain> source_cancellation;
  std::uint64_t expected_cancellation{};
  const PublicationHold* intent{};
  void cancel()noexcept{
    auto expected=Phase::Pending;
    if(phase.compare_exchange_strong(expected,Phase::CancelRequested) && values.cancellation)
      values.cancellation->life.store(ScriptCancellationDomain::Life::Retired);
  }
  bool cancellation_ready()const noexcept{
    return source_cancellation && values.cancellation &&
      source_cancellation->requests.load()==expected_cancellation && !source_cancellation->active.load() &&
      values.cancellation->requests.load()==0 && !values.cancellation->active.load();
  }
};
struct MultiplayerAudio::PublicationHold {
  std::shared_ptr<State::Core> core;
  std::shared_ptr<ContinuationPrepared> prepared;
  const std::thread::id thread=std::this_thread::get_id();
  struct Busy {
    State::Core&core;
    ContinuationPrepared&prepared;
    explicit Busy(State::Core&c,ContinuationPrepared&p):core(c),prepared(p){core.held=true;core.held_preparation=&p;}
    ~Busy(){
      // SDL exclusion has ended. Only now release the cancellation reservation;
      // queued requests are drained by the next ordinary producer operation.
      if(prepared.intent){
        if(prepared.phase.load()==ContinuationPrepared::Phase::Consumed)core.cancellation->release();
        else{
          prepared.phase.store(ContinuationPrepared::Phase::CancelRequested);
          prepared.source_cancellation->release();
          prepared.values.cancellation->life.store(ScriptCancellationDomain::Life::Retired);
          prepared.values.cancellation->release();
        }
        prepared.intent=nullptr;
      }
      core.held=false;core.held_preparation=nullptr;core.maybe_shutdown();
    }
  } busy;
  // Member order releases SDL before timing, then the producer exclusion and
  // retained outgoing Audio storage. Native exclusion remains aggregate-owned.
  std::unique_ptr<MccSoundVariationProvider::HeldNativeBinding> native;
  SdlSoundPlatform::HeldPublication platform;
  PublicationHold(std::shared_ptr<State::Core>c,std::shared_ptr<ContinuationPrepared>p):
    core(std::move(c)),prepared(std::move(p)),busy(*core,*prepared),
    native(prepared->native_target?new MccSoundVariationProvider::HeldNativeBinding(
      MccSoundVariationProvider::hold_native_binding(*prepared->native_target)):nullptr),
    platform(core->platform.hold_publication(prepared->platform)){}
};
namespace {
template<class A,class B>bool audio_same_owner(const A&a,const B&b)noexcept{
  return a.get()==b.get() && !a.owner_before(b) && !b.owner_before(a);
}
bool audio_same_authored_definition(const SoundVariationDefinition &a,const SoundVariationDefinition &b){
  if(a.datum!=b.datum || a.sound!=b.sound || a.playback!=b.playback ||
      a.sound_class!=b.sound_class || a.scale!=b.scale || a.sample_rate_index!=b.sample_rate_index ||
      a.permutations!=b.permutations || a.pitch_ranges.size()!=b.pitch_ranges.size() ||
      a.used.size()!=b.used.size())return false;
  for(unsigned n=0;n<a.range.size();++n)if(n!=4&&n!=5&&a.range[n]!=b.range[n])return false;
  for(unsigned n=0;n<a.pitch_ranges.size();++n)if(a.pitch_ranges[n].interval!=b.pitch_ranges[n].interval ||
      a.pitch_ranges[n].permutations!=b.pitch_ranges[n].permutations)return false;
  return true;
}
}
std::optional<std::size_t> MultiplayerAudio::Checkpoint::voices()const noexcept{
  if(!data_)return {};return data_->values.voices.size();
}
std::vector<MultiplayerAudio::CompanionVoice> MultiplayerAudio::Checkpoint::companion_completions()const{
  if(!data_)throw FormatError("Empty Native Audio checkpoint");return data_->companions;
}
MultiplayerAudio::PreparedReplacement::~PreparedReplacement(){if(data_)data_->cancel();}
MultiplayerAudio::PreparedReplacement::PreparedReplacement(PreparedReplacement&&b)noexcept:data_(std::move(b.data_)){}
MultiplayerAudio::PreparedReplacement& MultiplayerAudio::PreparedReplacement::operator=(PreparedReplacement&&b)noexcept{
  if(this!=&b){if(data_)data_->cancel();data_=std::move(b.data_);}return *this;
}
std::optional<MultiplayerAudio::VoiceReceipt> MultiplayerAudio::PreparedReplacement::voice(const VoiceReceipt&source)const noexcept{
  if(!data_)return {};const auto phase=data_->phase.load();
  if(phase==ContinuationPrepared::Phase::CancelRequested)return {};
  for(const auto&r:data_->receipts)if(r.source.same(source))return r.target;return {};
}
std::optional<std::size_t> MultiplayerAudio::PreparedReplacement::voices()const noexcept{
  if(!data_)return {};const auto phase=data_->phase.load();
  if(phase==ContinuationPrepared::Phase::CancelRequested)return {};
  return data_->source->values.voices.size();
}
bool MultiplayerAudio::PreparedReplacement::for_audio(const MultiplayerAudio&audio)const noexcept{
  if(!data_ || data_->executor!=std::this_thread::get_id())return false;
  const auto c=data_->owner.lock();const auto phase=data_->phase.load();
  return c && c.get()==audio.state_->core.get() && c.get()==data_->owner_pointer && c->public_alive &&
    !c->closing && c->script_epoch->thread==std::this_thread::get_id() &&
    phase!=ContinuationPrepared::Phase::CancelRequested &&
    (phase==ContinuationPrepared::Phase::Consumed || !data_->native_target || data_->native_target->current());
}
bool MultiplayerAudio::PreparedReplacement::published()const noexcept{
  if(!data_ || data_->executor!=std::this_thread::get_id() || data_->phase.load()!=ContinuationPrepared::Phase::Consumed)return false;
  const auto c=data_->owner.lock();return c && c->public_alive && !c->closing &&
    c->script_epoch->thread==std::this_thread::get_id() && c->publication_epoch==data_->target_epoch &&
    c->revision==data_->installed_revision && audio_same_owner(c->publication_record,data_->publication_record) &&
    ((c->held_preparation==data_.get() && data_->intent) ||
      (!c->cancellation->requests.load() && !c->cancellation->active.load())) &&
    (!data_->auxiliary || data_->auxiliary->committed(data_->source->auxiliary,*data_->source->auxiliary_value));
}
std::optional<MultiplayerPreparedScriptImpulseTu15> MultiplayerAudio::PreparedReplacement::script(
    const MultiplayerPreparedScriptImpulseTu15&old){
  if(!data_ || data_->executor!=std::this_thread::get_id() || !old.impl_)return {};
  if(data_->phase.load()==ContinuationPrepared::Phase::CancelRequested)return {};
  for(auto&p:data_->preparations)if(audio_same_owner(p.source,old.impl_)){
    if(p.issued)return {};p.issued=true;return MultiplayerPreparedScriptImpulseTu15(p.target);
  }
  return {};
}
MultiplayerAudio::HeldPublication::HeldPublication(std::unique_ptr<PublicationHold>p):data_(std::move(p)){}
MultiplayerAudio::HeldPublication::~HeldPublication(){
  if(data_ && data_->thread!=std::this_thread::get_id())std::terminate();
}
MultiplayerAudio::Checkpoint MultiplayerAudio::checkpoint()const{
  const auto c=state_->core;c->script_producer();
  if(!c->continuation_enrolled.load() || !c->cache_owner || !c->public_alive || c->closing ||
      c->operation_depth || c->play_depth || c->completion_depth || c->revision==UINT64_MAX)
    throw FormatError("Native Audio checkpoint requires enrolled quiescent owned playback");
  struct Transaction {State::Core&c;explicit Transaction(State::Core&v):c(v){c.transaction=true;}~Transaction(){c.transaction=false;c.maybe_shutdown();}} transaction(*c);
  c->merge_script_cancellations();
  const auto cancellation=c->cancellation;
  if(!cancellation->reserve(cancellation->requests.load()))
    throw FormatError("Native Audio script cancellation is in progress or exhausted");
  struct Release {ScriptCancellationDomain&d;~Release(){d.release();}} release{*cancellation};
  c->metadata_current();
  auto image=std::make_shared<ContinuationSnapshot>();image->owner=c;image->owner_pointer=c.get();image->cache=c->cache_owner;
  image->source_epoch=c->publication_epoch;
  image->loop_random_domain=c->loop_random_domain;
  image->auxiliary=c->shared_variation_random;
  if(image->auxiliary)image->auxiliary_value=*image->auxiliary;
  const auto append_record=[&](std::shared_ptr<const State::Core::ScriptVoiceRecord> record){
    if(!record)throw FormatError("Native Audio has an absent script record");
    for(const auto&old:image->records)if(audio_same_owner(old.source,record))return;
    ContinuationSnapshot::Record value;value.source=record;value.id=record->id;value.current=record->current;
    value.retirement=bool(record->retirement);value.clock=record->clock;value.admission=record->admission;
    if(const auto voice=record->source_voice.lock())value.voice=SourceScriptSoundClockVoice64Tu15(voice);
    image->records.push_back(std::move(value));
  };
  for(const auto&[id,v]:c->voices){
    if(v.completion)throw FormatError("Native Audio continuation needs the actual opaque completion owner");
    if(!v.playback || !v.record || !v.record.use_count())throw FormatError("Native Audio voice lacks typed retained ownership");
    (void)c->platform.status(*v.playback);
    if(v.script_record)append_record(v.script_record);
    if(v.companion)image->companions.push_back({c->receipt(v),*v.companion});
  }
  for(const auto&r:c->retired){
    if(r.owner)throw FormatError("Native Audio continuation needs its actual retired completion owner");
    if(r.companion)image->companions.push_back({r.voice,*r.companion});
  }
  for(const auto&r:c->script_retirements)append_record(r);
  for(const auto&clock:c->script_clocks){
    std::vector<SourceScriptSoundClockAdmission64Tu15> admissions;
    std::vector<SourceScriptSoundClockVoice64Tu15> voices;
    for(const auto&r:image->records)if(const auto owner=r.clock.lock();owner && audio_same_owner(owner,clock)){
      if(r.admission)admissions.push_back(*r.admission);if(r.voice)voices.push_back(*r.voice);
    }
    for(const auto&p:c->script_preparations)if(audio_same_owner(p->clock,clock) && p->admission)admissions.push_back(*p->admission);
    auto cp=clock->checkpoint(admissions,voices);
    for(const auto&voice:cp.voices()){
      if(!voice.audio_owner_is(c->script_epoch,c->platform_storage))throw FormatError("Native Audio clock has a foreign voice owner");
      append_record(std::static_pointer_cast<const State::Core::ScriptVoiceRecord>(voice.voice_record()));
    }
    image->clocks.push_back({clock,std::move(cp)});
  }
  for(const auto&p:c->script_preparations)image->preparations.push_back({p,p->status.load(),p->clock,p->admission,p->sound,p->selection});
  auto&v=image->values;v.banks=c->banks;v.voices=c->voices;v.ambience=c->ambience;v.object_loops=c->object_loops;v.phased_loops=c->phased_loops;v.retired=c->retired;v.retired_effects=c->retired_effects;
  v.listeners=c->listeners;v.listener_frames=c->listener_frames;v.listener_velocities=c->listener_velocities;v.listener_previous=c->listener_previous;v.random=c->random;v.class_gain=c->class_gain;v.master=c->master;v.next_packet=c->next_packet;
  v.loop_views=c->loop_views;v.loop_bsp=c->loop_bsp;v.loop_bsp_index=c->loop_bsp_index;v.loop_views_bound=c->loop_views_bound;
  v.paused=c->paused;v.script_bound=c->script_bound.load();v.native_metadata=c->native_metadata;v.loop_metadata=c->loop_metadata;v.script_epoch=c->script_epoch;
  v.clocks=c->script_clocks;
  v.retirements=c->script_retirements;
  image->platform=c->platform.checkpoint();
  Checkpoint out;out.data_=std::move(image);return out;
}

MultiplayerAudio::PreparationIdentity MultiplayerAudio::PreparedReplacement::identity()const noexcept{
  PreparationIdentity out;
  if(data_){out.owner_=data_;out.pointer_=data_.get();}return out;
}
bool MultiplayerAudio::PreparedReplacement::matches(const PreparationIdentity&i)const noexcept{
  if(!data_ || data_->executor!=std::this_thread::get_id())return false;const auto owner=i.owner_.lock();
  if(!owner || i.pointer_!=data_.get() || !audio_same_owner(owner,data_))return false;
  const auto c=data_->owner.lock();if(!c || !c->public_alive || c->closing ||
      c->script_epoch->thread!=std::this_thread::get_id())return false;
  const auto phase=data_->phase.load();
  if(phase==ContinuationPrepared::Phase::Consumed)return published();
  return (phase==ContinuationPrepared::Phase::Pending ||
      (phase==ContinuationPrepared::Phase::Committing && data_->intent && c->held_preparation==data_.get())) &&
    (phase==ContinuationPrepared::Phase::Committing || data_->cancellation_ready()) &&
    (!data_->native_target || data_->native_target->current()) &&
    c->revision==data_->expected_revision &&
    (!data_->auxiliary || data_->auxiliary->ready(data_->source->auxiliary,*data_->source->auxiliary_value));
}
bool MultiplayerAudio::PreparedReplacement::auxiliary_agrees(const std::uint32_t*binding,std::uint32_t value)const noexcept{
  return data_ && data_->source->auxiliary==binding && data_->source->auxiliary_value==value;
}
MultiplayerAudio::PreparedReplacement MultiplayerAudio::prepare_restore(const Checkpoint&cp)const{
  return prepare_restore(cp,CompanionBinder{},nullptr);
}
MultiplayerAudio::PreparedReplacement MultiplayerAudio::prepare_restore(const Checkpoint&cp,const CompanionBinder&binder)const{
  return prepare_restore(cp,binder,nullptr);
}
MultiplayerAudio::PreparedReplacement MultiplayerAudio::prepare_restore(const Checkpoint&cp,const EffectAudioAuxiliary&auxiliary)const{
  return prepare_restore(cp,CompanionBinder{},&auxiliary);
}
MultiplayerAudio::PreparedReplacement MultiplayerAudio::prepare_restore(const Checkpoint&cp,
    const MccSoundVariationProvider::NativeBinding&target)const{
  return prepare_restore(cp,CompanionBinder{},nullptr,&target);
}
MultiplayerAudio::PreparedReplacement MultiplayerAudio::prepare_restore(const Checkpoint&cp,const EffectAudioAuxiliary&auxiliary,
    const MccSoundVariationProvider::NativeBinding&target)const{
  return prepare_restore(cp,CompanionBinder{},&auxiliary,&target);
}
MultiplayerAudio::PreparedReplacement MultiplayerAudio::prepare_restore(const Checkpoint&cp,const CompanionBinder&binder,
    const EffectAudioAuxiliary*auxiliary)const{
  return prepare_restore(cp,binder,auxiliary,nullptr);
}
MultiplayerAudio::PreparedReplacement MultiplayerAudio::prepare_restore(const Checkpoint&cp,const CompanionBinder&binder,
    const EffectAudioAuxiliary*auxiliary,const MccSoundVariationProvider::NativeBinding*target)const{
  const auto c=state_->core;c->script_producer();const auto source=cp.data_;
  if(!source || source->owner.lock().get()!=c.get() || source->owner_pointer!=c.get() ||
      !audio_same_owner(source->cache,c->cache_owner) || !c->continuation_enrolled.load() ||
      !c->public_alive || c->closing || c->operation_depth || c->play_depth || c->completion_depth ||
      c->revision>=UINT64_MAX-1 || c->publication_epoch==UINT64_MAX)
    throw FormatError("Native Audio replacement requires its exact owned quiescent endpoint");
  for(const auto&[id,v]:c->voices)if(v.completion)
    throw FormatError("Native Audio outgoing playback requires its actual opaque completion owner");
  if(!audio_same_owner(source->loop_random_domain,c->loop_random_domain))
    throw FormatError("Native Audio replacement changed its actual loop random service owner");
  for(const auto&r:c->retired)if(r.owner)
    throw FormatError("Native Audio outgoing retirement requires its actual opaque completion owner");
  // These owners must provide an actual staged target binding. Never infer a
  // future native lease or restore an effects-owned word from a caller scalar.
  std::optional<MccSoundVariationProvider> target_metadata;
  if(target)target_metadata=MccSoundVariationProvider::binding_provider(*target,source->cache);
  else if(source->values.native_metadata || c->native_metadata)
    throw FormatError("Native Audio replacement requires its genuine target metadata binding");
  if(target_metadata){
    detail::require_mcc_sound_variation_resources(*target_metadata,
        source->values.native_metadata?&*source->values.native_metadata:nullptr,c->cache);
  }
  if(!target) {
    if(bool(source->values.loop_metadata)!=bool(c->loop_metadata) ||
        (c->loop_metadata && !c->loop_metadata->same_owner(*source->values.loop_metadata)))
      throw FormatError("Native Audio replacement changed its immutable sound publication owner");
    if(source->values.loop_metadata)source->values.loop_metadata->require_owner(source->cache);
  }
  if(source->auxiliary!=c->shared_variation_random ||
      (source->auxiliary && (!auxiliary || !source->auxiliary_value ||
        !auxiliary->ready(source->auxiliary,*source->auxiliary_value))) ||
      (!source->auxiliary && auxiliary))
    throw FormatError("Native Audio replacement requires its genuine effects target agreement");
  struct Transaction {State::Core&c;explicit Transaction(State::Core&v):c(v){c.transaction=true;}~Transaction(){c.transaction=false;c.maybe_shutdown();}} transaction(*c);
  auto out=std::make_shared<ContinuationPrepared>();out->owner=c;out->owner_pointer=c.get();out->source=source;
  out->expected_revision=c->revision;out->target_epoch=c->publication_epoch+1;
  out->source_cancellation=c->cancellation;out->expected_cancellation=c->cancellation->requests.load();
  if((out->expected_cancellation&1u) || c->cancellation->active.load() || out->expected_cancellation>=UINT64_MAX-2)
    throw FormatError("Native Audio script cancellation is in progress or exhausted");
  if(auxiliary)out->auxiliary=*auxiliary;
  if(target)out->native_target=*target;
  out->values=source->values;out->values.script_epoch=std::make_shared<ScriptAudioEpoch>();
  if(target_metadata){
    for(auto &[key,bank]:out->values.banks){
      auto definition=target_metadata->load(c->cache,TagHandle{key.first},key.second);
      if(!audio_same_authored_definition(bank.definition,definition))
        throw FormatError("Native Audio target authored metadata or PCM ordering differs");
      // Native last/forced/used snapshots may differ. The captured Audio
      // range/loop histories remain separate real owners and are not reset.
      bank.definition=std::move(definition);
    }
    out->values.native_metadata=std::move(target_metadata);
    out->values.loop_metadata.reset();
  }
  out->values.cancellation=std::make_shared<ScriptCancellationDomain>(ScriptCancellationDomain::Life::Prospective);
  out->values.preparations.clear();out->values.closers.clear();out->values.retirements.clear();
  out->platform=c->platform.prepare_restore(source->platform);
  const auto count=out->platform.voices();
  if(!count || *count!=source->values.voices.size())throw FormatError("Native Audio platform/Core voice census differs");
  const auto target_receipt=[&](const VoiceReceipt&old,std::shared_ptr<const unsigned char>record){
    for(const auto&r:out->receipts)if(r.source.same(old))return r.target;
    VoiceReceipt fresh;fresh.owner_=c;fresh.owner_pointer_=c.get();fresh.id_=old.id_;fresh.epoch_=out->target_epoch;
    fresh.record_=std::move(record);out->receipts.push_back({old,fresh});return fresh;
  };
  for(auto&[id,v]:out->values.voices){
    const auto&old=source->values.voices.at(id);
    if(!old.playback || !old.record)throw FormatError("Native Audio checkpoint lost an actual stream record");
    auto playback=out->platform.voice(old.playback->id());
    if(!playback || playback->id()!=id)throw FormatError("Native Audio target stream membership differs");
    v.playback=std::move(playback);v.record=std::make_shared<const unsigned char>(0);
    VoiceReceipt saved;saved.owner_=source->owner;saved.owner_pointer_=source->owner_pointer;
    saved.id_=id;saved.epoch_=source->source_epoch;
    saved.record_=old.record;
    (void)target_receipt(saved,v.record);
  }
  // The checkpoint contains exact Core receipt identities independently of
  // script epochs. They include pending typed completions whose stream retired.
  for(const auto&saved:source->companions){
    std::shared_ptr<const unsigned char> record;
    if(const auto found=out->values.voices.find(saved.voice.id());found!=out->values.voices.end() &&
        audio_same_owner(source->values.voices.at(saved.voice.id()).record,saved.voice.record_))record=found->second.record;
    else record=std::make_shared<const unsigned char>(0);
    (void)target_receipt(saved.voice,std::move(record));
  }
  struct RecordMap {
    const ContinuationSnapshot::Record* saved{};
    std::shared_ptr<State::Core::ScriptVoiceRecord> target;
  };
  std::vector<RecordMap> records;records.reserve(source->records.size());
  for(const auto&r:source->records){
    auto fresh=std::make_shared<State::Core::ScriptVoiceRecord>();fresh->id=r.id;fresh->current=r.current;
    fresh->clock=r.clock;records.push_back({&r,std::move(fresh)});
  }
  const auto record_for=[&](const std::shared_ptr<const State::Core::ScriptVoiceRecord>&old)->RecordMap&{
    const auto found=std::find_if(records.begin(),records.end(),[&](const auto&r){return audio_same_owner(r.saved->source,old);});
    if(found==records.end())throw FormatError("Native Audio source script record census is incomplete");return *found;
  };
  for(auto&[id,v]:out->values.voices)if(v.script_record)v.script_record=record_for(v.script_record).target;
  const auto new_epoch=out->values.script_epoch;
  const std::weak_ptr<State::Core> weak_core=c;
  const std::weak_ptr<SdlSoundPlatform> weak_platform=c->platform_storage;
  std::vector<std::pair<SourceScriptSoundClockVoice64Tu15,SourceScriptSoundClockVoice64Tu15>> mapped_voices;
  const auto mapper=[&](const SourceScriptSoundClockVoice64Tu15&old){
    for(const auto&pair:mapped_voices)if(audio_same_owner(pair.first.impl_,old.impl_))return pair.second;
    if(!old.audio_owner_is(source->values.script_epoch,c->platform_storage))
      throw FormatError("Native Audio saved script voice belongs to a foreign binding");
    auto&record=record_for(std::static_pointer_cast<const State::Core::ScriptVoiceRecord>(old.voice_record()));
    if(old.id()!=record.saved->id)throw FormatError("Native Audio saved script voice/record identity differs");
    std::optional<SdlSoundPlatform::VoiceReceipt> playback;
    if(const auto found=out->values.voices.find(old.id());found!=out->values.voices.end() &&
        audio_same_owner(found->second.script_record,record.target))playback=found->second.playback;
    if(record.saved->current && !playback)throw FormatError("Native Audio current script voice has no actual target stream");
    const auto target_record=record.target;const auto id=old.id();
    auto fresh=SourceScriptSoundClockVoice64Tu15::published(new_epoch,c->platform_storage,target_record,id,
      [weak_core,new_epoch,weak_platform,target_record,id,playback]{
        const auto core=weak_core.lock();if(!core || !core->public_alive || core->held || core->script_epoch!=new_epoch ||
            !new_epoch->alive.load() || !target_record->current || target_record->id!=id)return false;
        const auto platform=weak_platform.lock();if(!platform || !playback)return false;
        (void)platform->status(*playback);return true;
      });
    if(record.saved->voice && audio_same_owner(record.saved->voice->impl_,old.impl_))record.target->source_voice=fresh.impl_;
    mapped_voices.emplace_back(old,fresh);return fresh;
  };
  for(const auto&clock:source->clocks){
    auto target=clock.owner->prepare_restore(clock.checkpoint,new_epoch,[weak_core,new_epoch]{
      const auto core=weak_core.lock();return core && core->public_alive && !core->held && core->script_epoch==new_epoch && new_epoch->alive.load();
    },mapper);
    out->values.closers.push_back(target.close_audio_binding());out->clocks.push_back({clock.owner,std::move(target)});
  }
  const auto clock_for=[&](const std::shared_ptr<SourceScriptSoundClockNative64Tu15>&owner)->ContinuationPrepared::Clock&{
    const auto found=std::find_if(out->clocks.begin(),out->clocks.end(),[&](const auto&v){return audio_same_owner(v.owner,owner);});
    if(found==out->clocks.end())throw FormatError("Native Audio script clock census is incomplete");return *found;
  };
  for(auto&r:records){
    const auto owner=r.saved->clock.lock();
    if(r.saved->admission && owner){
      auto&clock=clock_for(owner);r.target->admission=clock.prepared.admission(*r.saved->admission);
      if(!r.target->admission)throw FormatError("Native Audio saved script admission was not mapped");
      if(r.saved->voice){
        auto voice=clock.prepared.voice(*r.saved->voice);
        if(!voice)throw FormatError("Native Audio saved script voice was not mapped");
        r.target->source_voice=voice->impl_;
        if(r.saved->retirement)r.target->retirement=clock.prepared.retirement_callback(*r.target->admission,*voice);
      }
    }
    if(r.saved->retirement && !r.target->retirement)r.target->retirement=[]{return true;};
  }
  for(const auto&old:source->values.retirements)out->values.retirements.push_back(record_for(old).target);
  for(const auto&old:source->preparations){
    auto target=std::make_shared<MultiplayerPreparedScriptImpulseTu15::Impl>();target->status.store(old.status);
    target->audio_epoch=new_epoch;target->clock=old.clock;target->sound=old.sound;target->selection=old.selection;
    target->cancellation=out->values.cancellation;
    if(old.admission){target->admission=clock_for(old.clock).prepared.admission(*old.admission);
      if(!target->admission)throw FormatError("Native Audio pending script admission was not mapped");}
    out->preparations.push_back({old.source,target});out->values.preparations.push_back(std::move(target));
  }
  const auto bind=[&](const CompanionCompletion&old,const VoiceReceipt&voice){
    if(!binder)throw FormatError("Native Audio replacement requires its genuine typed completion companion");
    auto fresh=binder(old,voice);const auto a=old.owner.lock(),b=fresh.owner.lock();
    if(!a || !b || !audio_same_owner(a,b) || !fresh.branch || !fresh.branch.use_count() ||
        old.branch.get()==fresh.branch.get() ||
        (!old.branch.owner_before(fresh.branch) && !fresh.branch.owner_before(old.branch)) ||
        fresh.token!=old.token || fresh.queued!=old.queued || fresh.dispatch!=old.dispatch)
      throw FormatError("Native Audio companion target owner, branch or descriptor differs");
    return fresh;
  };
  for(auto&[id,v]:out->values.voices)if(v.companion){
    const auto found=std::find_if(source->companions.begin(),source->companions.end(),[&](const auto&x){return x.voice.id()==id && audio_same_owner(x.voice.record_,source->values.voices.at(id).record);});
    if(found==source->companions.end())throw FormatError("Native Audio companion source census differs");
    const auto fresh=std::find_if(out->receipts.begin(),out->receipts.end(),[&](const auto&x){return x.source.same(found->voice);});
    v.companion=bind(*v.companion,fresh->target);
  }
  for(auto&r:out->values.retired)if(r.companion){
    const auto fresh=std::find_if(out->receipts.begin(),out->receipts.end(),[&](const auto&x){return x.source.same(r.voice);});
    if(fresh==out->receipts.end())throw FormatError("Native Audio retired companion source census differs");
    r.companion=bind(*r.companion,fresh->target);r.voice=fresh->target;
  }
  PreparedReplacement result;result.data_=std::move(out);return result;
}

MultiplayerAudio::HeldPublication MultiplayerAudio::hold_publication(PreparedReplacement&p){
  const auto c=state_->core;c->script_producer();const auto data=p.data_;
  if(!data || data->owner.lock().get()!=c.get() || data->owner_pointer!=c.get() ||
      data->phase.load()!=ContinuationPrepared::Phase::Pending || !c->public_alive || c->closing ||
      c->operation_depth || c->play_depth || c->completion_depth || c->revision!=data->expected_revision ||
      (data->native_target&&!data->native_target->current()))
    throw FormatError("Native Audio replacement is stale, busy or foreign");
  return HeldPublication(std::make_unique<PublicationHold>(c,data));
}
bool MultiplayerAudio::ready(const PreparedReplacement&p,const HeldPublication&h)const noexcept{
  if(!p.data_ || !h.data_ || h.data_->thread!=std::this_thread::get_id() || h.data_->prepared!=p.data_)return false;
  const auto&c=h.data_->core;const auto&data=*p.data_;
  if(c.get()!=state_->core.get() || data.owner_pointer!=c.get() || data.owner.lock().get()!=c.get() ||
      !c->public_alive || c->closing || !c->held || c->transaction || c->operation_depth ||
      c->play_depth || c->completion_depth || c->script_epoch->thread!=std::this_thread::get_id() ||
      !c->script_epoch->alive.load() || c->revision!=data.expected_revision || c->revision>=UINT64_MAX-1 ||
      !audio_same_owner(c->cache_owner,data.source->cache))return false;
  const auto phase=data.phase.load();
  if(phase==ContinuationPrepared::Phase::Pending){if(!data.cancellation_ready())return false;}
  else if(phase!=ContinuationPrepared::Phase::Committing || data.intent!=h.data_.get() ||
      !(data.source_cancellation->requests.load()&1u) || !(data.values.cancellation->requests.load()&1u))return false;
  if(!c->platform.ready(data.platform,h.data_->platform))return false;
  if(data.native_target&&(!h.data_->native||!h.data_->native->matches(*data.native_target)))return false;
  if(data.auxiliary && !data.auxiliary->ready(data.source->auxiliary,*data.source->auxiliary_value))return false;
  for(const auto&clock:data.clocks)if(!clock.owner->ready(clock.prepared))return false;
  return true;
}
bool MultiplayerAudio::begin_commit(PreparedReplacement&p,HeldPublication&h)noexcept{
  if(!ready(p,h))return false;
  const auto data=p.data_;auto expected=ContinuationPrepared::Phase::Pending;
  if(data->phase.load()==ContinuationPrepared::Phase::Committing)return data->intent==h.data_.get();
  if(!data->phase.compare_exchange_strong(expected,ContinuationPrepared::Phase::Committing))return false;
  if(!data->source_cancellation->reserve(data->expected_cancellation)){
    data->phase.store(ContinuationPrepared::Phase::CancelRequested);return false;
  }
  if(!data->values.cancellation->reserve(0)){
    data->source_cancellation->release();data->phase.store(ContinuationPrepared::Phase::CancelRequested);return false;
  }
  data->intent=h.data_.get();return true;
}
bool MultiplayerAudio::commit(PreparedReplacement&p,HeldPublication&h)noexcept{
  if(!begin_commit(p,h))return false;
  const auto data=p.data_;
  if(data->auxiliary && !data->auxiliary->committed(data->source->auxiliary,*data->source->auxiliary_value))return false;
  const auto c=h.data_->core;
  if(!c->platform.commit(data->platform,h.data_->platform))std::terminate();
  // Child wrappers remain private and strongly held. No callback or producer
  // can change their direct witnesses between the full preflight and swaps.
  c->script_epoch->alive.store(false);
  for(auto&clock:data->clocks)if(!clock.owner->commit(clock.prepared))std::terminate();
  auto&v=data->values;
  c->banks.swap(v.banks);c->voices.swap(v.voices);c->ambience.swap(v.ambience);c->object_loops.swap(v.object_loops);std::swap(c->phased_loops,v.phased_loops);c->retired.swap(v.retired);c->retired_effects.swap(v.retired_effects);
  c->listeners.swap(v.listeners);c->listener_frames.swap(v.listener_frames);c->listener_velocities.swap(v.listener_velocities);c->listener_previous.swap(v.listener_previous);std::swap(c->random.seed,v.random.seed);c->random.stores.swap(v.random.stores);
  c->loop_views.swap(v.loop_views);c->loop_bsp.swap(v.loop_bsp);std::swap(c->loop_bsp_index,v.loop_bsp_index);std::swap(c->loop_views_bound,v.loop_views_bound);
  std::swap(c->class_gain,v.class_gain);std::swap(c->master,v.master);std::swap(c->next_packet,v.next_packet);
  std::swap(c->paused,v.paused);c->native_metadata.swap(v.native_metadata);c->loop_metadata.swap(v.loop_metadata);c->script_epoch.swap(v.script_epoch);
  c->script_preparations.swap(v.preparations);c->script_closers.swap(v.closers);c->script_retirements.swap(v.retirements);
  c->script_clocks.swap(v.clocks);v.script_bound=c->script_bound.exchange(v.script_bound);
  c->cancellation->life.store(ScriptCancellationDomain::Life::Retired);
  c->cancellation.swap(v.cancellation);c->cancellation->life.store(ScriptCancellationDomain::Life::Live);
  c->publication_record.swap(data->swap_publication_record);c->publication_epoch=data->target_epoch;
  ++c->revision;data->installed_revision=c->revision;data->phase.store(ContinuationPrepared::Phase::Consumed);
  return true;
}
} // namespace halo2
