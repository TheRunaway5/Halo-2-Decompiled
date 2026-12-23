#include "halo2/native_object_factory_attachments_tu15.hpp"
#include "halo2/native_object_factory_core_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <array>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <vector>

namespace {
using namespace halo2;
namespace fn=native_object_factory_tu15;
using Word=std::uint32_t;
void check(bool ok,const char* why) {
  if(!ok)throw std::runtime_error(why);
}

void callback_order() {
  // Each +4C entry in the original 474B90 chains, including empty levels.
  using Row=std::array<Word,3>;
  constexpr std::array<Row,13> rows{{
      {0xbec50,0xc9070,0xe0900}, {0xbec50,0xc9070,0xf9270}, {0xbec50,0,0x1046c0},
      {0xbec50,0,0}, {0xbec50,0,0}, {0xbec50,0x100e70,0}, {0xbec50,0,0},
      {0xbec50,0x10be20,0x11e490}, {0xbec50,0x10be20,0}, {0xbec50,0x10be20,0},
      {0xbec50,0,0}, {0xbec50,0x11e490,0}, {0xbec50,0,0}}};
  for(Word type=0;type<rows.size();++type)
    check(fn::object_type_callbacks(type,0x4c)==rows[type],"Unexpected +4C callback order");
  for(Word type:{13u,255u,0xffffffffu})
    check(fn::object_type_callbacks(type,0x4c)==Row{},"Invalid type selected a row");
  check(fn::object_type_callbacks(7,0x48)==Row{0,0,0x118120},"Adjacent callback slot changed");
}

constexpr Word object=0x37910000,vehicle=0x61000900,child=0x61000e00,headers=0x61000400;
constexpr Word pool=0x61000100,tags=0x61001800,definition=0x61001a00,output=0x61002e00;
struct Fixture final:SourcePhysicsContactMemory {
  SourceRuntimeMemory bank;
  unsigned writes{};
  bool retarget{};
  void put(Word address,Word value) {
    const std::array data{std::byte(value),std::byte(value>>8),std::byte(value>>16),std::byte(value>>24)};
    bank.write(address,data);
  }
  Fixture() {
    bank.mount(0x4ea000,std::vector<std::byte>(0x7000),SourceRuntimeMemory::Access::ReadWrite,"globals");
    bank.mount(0x61000000,std::vector<std::byte>(0x4000),SourceRuntimeMemory::Access::ReadWrite,"objects");
    put(0x4ecbd0,pool);put(pool+0x44,headers);put(headers+8,vehicle);put(headers+20,vehicle);
    put(0x4f0414,tags);put(tags+40,definition);put(vehicle,2);put(child,2);
    put(vehicle+0xaa,1);put(vehicle+0x354,0x3f400000);put(vehicle+0x35c,0x3f000000);
    put(definition+0x1f4,0x3f800000);put(definition+0x22c,0x3f800000);
    put(0x4eabc4,0x61003000);put(0x61003070,0x3f000000);
    put(child+0xaa,6);put(child+4,1u<<26);put(child+0x14,object+1);
    put(vehicle+0xec,0x3e000000);put(child+0xec,0x3f600000);
  }
  void read(Word at,std::span<std::byte> data)const override {bank.read(at,data);}
  void write(Word at,std::span<const std::byte> data)override {
    check(at==output && data.size()==4,"Unexpected published store");
    ++writes;
    if(retarget && writes==2)put(headers+8,child); // after type read, before BEC50
    bank.write(at,data);
  }
  void query(Word name,Word expected) {
    writes=0;
    fn::OriginalOutput out{output};
    const auto active=fn::object_function_value(*this,object,name,out,0x27f,0x1f80);
    check(active==1 && out.value==expected,"Incorrect callback or mapped name");
  }
};

void literal_scope() {
  Fixture f;
  fn::ObjectFunctionNamespace mcc(true);
  // A second translation of left_tread_velocity would select speed_slide_maximum.
  f.query(0x13000596,0x3e800000);
  f.query(0x1300058a,0x3f400000);
  f.query(0x1a000729,0x3f000000); // folded name wins over the SUB distance
  {
    fn::ObjectFunctionNamespace original(false);
    f.query(0x1300058a,0x3e800000);
  }
  fn::OriginalOutput value{},active{};
  check(fn::object_type_function_value(f,object,0x13000596,value,active,0x27f,0x1f80)==1 &&
        active.value==1 && value.value==0x3e800000,"Direct 10DE40 did not resolve its input");
  f.put(headers+8,child);
  f.query(0x13000596,0x3e800000); // inheritance must carry the original name
  f.put(headers+8,vehicle);
  f.retarget=true;
  f.query(0x0d000564,0x3f600000);
  check(f.writes==3,"Unexpected body vitality store sequence");
}
}
int main()try {
  callback_order();
  literal_scope();
  return 0;
}catch(const std::exception& e) {
  std::cerr<<e.what()<<'\n';
  return 1;
}
