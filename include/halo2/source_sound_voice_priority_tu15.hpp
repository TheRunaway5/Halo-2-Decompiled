#pragma once
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>
#include <optional>
#include <span>

namespace halo2::tu15_voice_priority {
// Inputs to the static source chooser. Keep the encoding even on an empty
// slot. "promotion" is source+A0, not the caller's source flags at request+4.
inline constexpr auto empty=0xffffffffu;
struct Source {
  std::uint32_t sound=empty,owner=empty,callback{},start_ms{};
  std::int16_t priority{};
  std::int8_t promotion=-1;
  std::uint8_t encoding{},location{};
  bool exclusive{};
  float distance{};
};
struct Limits {
  std::int16_t tag,owner;
  std::int32_t minimum_ms;
};
struct Choice {
  int slot=-1;
  unsigned reason{};
  int also_release=-1;
};

// 12A930 does not put the two kinds of distance in the same units. For
// a vertical source the listener also has to lie inside its height range.
inline float world_distance(float x,float y,float z,std::optional<float> height) {
  if(!height)return (z*z+y*y)+x*x;
  if(z<0.f || z>*height)return std::numeric_limits<float>::max();
  return x*x+y*y;
}
inline float head_distance(double x,double y,double z) {
  return float(std::sqrt((x*x+y*y)+z*z));
}

// 12B6A0. Equal class priority only compares promotion for the same tag.
// Equal distances leave the incumbent in place.
inline bool beats(const Source& challenger,const Source& incumbent) {
  if(challenger.priority!=incumbent.priority)return challenger.priority>incumbent.priority;
  if(challenger.sound==incumbent.sound && challenger.promotion!=incumbent.promotion)
    return challenger.promotion>incumbent.promotion;
  return incumbent.distance>challenger.distance;
}

// 12B210, with 12B010 and 12B570 combined in one pass over static slot
// order. The signed clock delta wraps in 32 bits as in the source.
inline Choice choose(const Source& incoming,Limits limits,std::span<const Source> slots,std::uint32_t now) {
  int other=-1;
  if(incoming.exclusive && incoming.owner!=empty) {
    for(unsigned i=0;i<slots.size();++i) {
      const auto& old=slots[i];
      if(old.sound==empty || old.owner!=incoming.owner || !old.exclusive)continue;
      if(old.encoding==incoming.encoding)return {int(i),13,other};
      other=int(i);
    }
  }else{
    struct Candidates {
      int count{},slot=-1;
      std::int32_t oldest{};
      void add(int i,std::int32_t age,std::int32_t minimum,bool promoted){
        ++count;
        if((age>=minimum && age>oldest) || promoted){oldest=age;slot=i;}
      }
    } tag,owner;
    for(unsigned i=0;i<slots.size();++i){
      const auto& old=slots[i];
      if(old.sound!=incoming.sound || old.encoding!=incoming.encoding)continue;
      const auto age=std::bit_cast<std::int32_t>(now-old.start_ms);
      const auto promoted=incoming.promotion>old.promotion;
      tag.add(int(i),age,limits.minimum_ms,promoted);
      if(incoming.owner!=empty && old.owner==incoming.owner && old.callback==incoming.callback){
        if(age==0)return {-1,5};
        owner.add(int(i),age,limits.minimum_ms,promoted);
      }
    }
    if(owner.count>=limits.owner)return {owner.slot,5};
    if(tag.count>=limits.tag)return {tag.slot,6};
  }

  // 12B430. Prefer the first free slot of this encoding. Otherwise choose
  // the weakest incumbent that the incoming sound can actually displace.
  Choice result;
  for(unsigned i=0;i<slots.size();++i){
    const auto& old=slots[i];
    if(old.encoding!=incoming.encoding)continue;
    if(old.sound==empty)return {int(i),result.reason,other};
    if(beats(incoming,old) && (result.slot<0 || beats(slots[result.slot],old)))
      result={int(i),9,other};
  }
  return result;
}
}
