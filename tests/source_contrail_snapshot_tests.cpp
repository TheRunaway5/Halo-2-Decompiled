#include "halo2/source_contrail_snapshot.hpp"
#include "halo2/source_runtime_image.hpp"
#include "halo2/cache.hpp"
#include "halo2/source_runtime_memory.hpp"
#include <algorithm>
#include <array>
#include <iostream>
using namespace halo2;
namespace {
void check(bool b,const char *why){if(!b)throw FormatError(why);}
template<class F>void rejects(F f){bool rejected{};try{f();}catch(const std::exception&){rejected=true;}check(rejected,"Invalid contrail input was accepted");}
void live_math_policy_snapshot() {
 constexpr std::uint32_t policy=0x46ecd0u,error_policy=0x48d4f4u;
 for(const auto value:{0u,0x2694u,0xffffffffu})for(const auto error_value:{0u,1u,0xffffffffu}) {
  SourceRuntimeMemory live;
  const auto put=[&](unsigned p,unsigned v){live.write(p,std::as_bytes(std::span(&v,1)));};
  const auto word=[&](unsigned p,unsigned v){live.mount(p,std::as_bytes(std::span(&v,1)),
   SourceRuntimeMemory::Access::ReadWrite,"Explicit contrail snapshot caller input");};
  word(policy,value);
  word(error_policy,error_value);
  live.mount(0x4f7210u,std::array<std::byte,8>{},SourceRuntimeMemory::Access::ReadWrite,
   "Explicit adjacent source point/contrail pool bindings");
  for(const auto [cell,pool,stride]:std::array{
   std::array{0x4f7214u,0x60000000u,72u},std::array{0x4f7210u,0x60001000u,56u},
   std::array{0x4ecbd0u,0x60002000u,12u}}) {
   if(cell==0x4ecbd0u)word(cell,pool);else put(cell,pool);
   live.mount(pool,std::array<std::byte,0x4c>{},SourceRuntimeMemory::Access::ReadWrite,
    "Explicit empty source pool header");
   put(pool+0x20,1);put(pool+0x24,stride);put(pool+0x48,pool+0x80);word(pool+0x80,0);
  }
  word(0x4f0414u,0x60003000u);
  for(const auto [cell,bank]:std::array{std::array{0x474c70u,0x60004000u},std::array{0x474d10u,0x60005000u}}) {
   word(cell,bank);live.mount(bank,std::array<std::byte,12>{},SourceRuntimeMemory::Access::ReadWrite,
    "Explicit contrail color/vector input");
  }
  const auto before=live.checkpoint();const auto captured=capture_source_contrail_snapshot(live);
  check(live.checkpoint()==before,"Contrail capture mutated its actual source inputs");
  put(policy,value^0xffffffffu);
  put(error_policy,error_value^0xffffffffu);
  SourceContrailSnapshotMemory replica(captured,live);std::array<std::byte,4> bytes{};
  replica.read(policy,bytes);
  check(Bytes(bytes).u32(0)==value,
   "Contrail replica must read the captured live CRT policy, not later source or loader state");
  replica.read(error_policy,bytes);
  check(Bytes(bytes).u32(0)==error_value,
   "Contrail replica lost its actual live x87 error-dispatch policy");
  const auto row=std::ranges::find_if(captured.slices,[](const auto& r){return r.address==policy;});
  check(row!=captured.slices.end() && row->bytes.size()==4,
   "Contrail policy capture must exclude adjacent mutable CRT state");
  const auto error_row=std::ranges::find_if(captured.slices,[](const auto& r){return r.address==error_policy;});
  check(error_row!=captured.slices.end() && error_row->bytes.size()==4,
   "Contrail error-policy capture must exclude adjacent mutable CRT state");
  auto missing=captured;
  missing.slices.erase(std::remove_if(missing.slices.begin(),missing.slices.end(),
   [](const auto& r){return r.address==policy || r.address==error_policy;}),missing.slices.end());
  SourceContrailSnapshotMemory omitted(missing,live);
  rejects([&]{omitted.read(policy,bytes);});
  rejects([&]{omitted.read(error_policy,bytes);});
  if(value==0 && error_value==0) {
   // One trail, one live owner and a two-bank color block. Replace the
   // renderer's object cache handle without replacing either source input.
   constexpr unsigned trails=0x60000000u,objects=0x60002000u,tags=0x60003000u;
   constexpr unsigned body=0x60006000u,owner=0x45670000u,model=0x43210001u;
   const auto mount=[&](unsigned p,unsigned size) {
    live.mount(p,std::vector<std::byte>(size),SourceRuntimeMemory::Access::ReadWrite,
     "Contrail snapshot owner test");
   };
   for(const auto p:{trails,objects}) {
    put(p+0x38,1);put(p+0x44,p+0x100);put(p+0x80,1);
    mount(p+0x100,p==trails?72:12);
   }
   mount(tags,0x200);mount(body,0x200);
   put(trails+0x100,1);put(trails+0x104,0x12340000u);put(trails+0x108,owner);
   put(objects+0x100,owner>>16);put(objects+0x108,body);
   put(tags+4,0x12340000u);put(tags+8,tags+0x40);put(tags+12,0x38);
   put(tags,0x636f6e74u);put(tags+0x40+0x34,0x34560002u);
   put(tags+20,model);put(tags+24,tags+0x80);put(tags+28,0xa0);
   put(tags+36,0x34560002u);put(tags+40,tags+0x180);put(tags+44,4);
   put(body,model);put(body+0x124,0x01400018u);put(body+0x14c,0x3f800000u);
   const auto sample=capture_source_contrail_snapshot(live);
   put(body+0xcc,0xface0001u);
   check(sample==capture_source_contrail_snapshot(live),"View cache identity leaked into contrail state");
   SourceContrailSnapshotMemory replica(sample,live);
   rejects([&]{replica.read(body+0xcc,bytes);});
   replica.read(body,bytes);check(Bytes(bytes).u32(0)==model,"Lost contrail owner definition");
   replica.read(body+0x124,bytes);check(Bytes(bytes).u32(0)==0x01400018u,"Lost color block descriptor");
   replica.read(body+0x14c,bytes);check(Bytes(bytes).u32(0)==0x3f800000u,"Lost selected owner color");
   // The five reads at the 4303D call site must be covered together.
   for(const auto p:{0x4ecbd0u,objects+0x44,objects+0x108,body+0x124})
    check(replica.try_read_view(p,4).has_value(),"No direct owner color input");
   const auto rgb=replica.try_read_view(body+0x14c,12);
   check(rgb && Bytes(*rgb).u32(0)==0x3f800000u,"Missing complete captured RGB triplet");
   check(!replica.try_read_view(body+0xcc,4) && !replica.try_read_view(body+0x14d,12),
    "Color view escaped the captured object fields");
   put(body+0x14c,0);
   check(Bytes(*rgb).u32(0)==0x3f800000u,"Captured color borrowed the live object");
   check(sample!=capture_source_contrail_snapshot(live),"Contrail snapshot missed a changed owner color");
   put(objects+0x100,(owner>>16)+1);
   rejects([&]{(void)capture_source_contrail_snapshot(live);});
  }
 }
}
}
int main(int argc,char **argv)try {
 if(argc!=2 || !std::filesystem::exists(argv[1]))return 77;
 live_math_policy_snapshot();
 auto original=load_source_runtime_image(argv[1],SourcePhysicsContactImage::TitleUpdate15);
 SourceContrailSnapshot snapshot{true,{{0x70000100u,{std::byte{0x42},std::byte{0x19},std::byte{0x31},std::byte{0x88}}}}};
 SourceContrailSnapshotMemory memory(snapshot,original);std::array<std::byte,4> bytes{};
 memory.read(0x70000100u,bytes);check(std::ranges::equal(bytes,snapshot.slices.front().bytes),"Actual supplied render-input bytes changed");
 std::array<std::byte,4> pinned{};original.read(0x46a0d0u,pinned);memory.read(0x46a0d0u,bytes);check(bytes==pinned,"Immutable original data fallback changed");
 rejects([&]{memory.read(0x70000101u,bytes);});
 rejects([&]{memory.read(0x474c70u,bytes);});
 rejects([&]{memory.write(0x70000100u,bytes);});
 unsigned requests{};
 const auto lookup=[&]() -> const SourceRuntimeMemory& {++requests;return original;};
 SourceContrailSnapshotMemory lazy(snapshot,lookup);
 const auto direct=lazy.try_read_view(0x70000101u,3);
 check(direct && direct->data()==snapshot.slices.front().bytes.data()+1 && direct->size()==3,
  "Covered read did not borrow the original slice");
 check(!lazy.try_read_view(0x70000101u,4) && !lazy.try_read_view(0x70000101u,std::size_t(-1))
   && !lazy.try_read_view(0xfffffffeu,4) && !lazy.try_read_view(0x46a0d0u,4)
   && !lazy.try_read_view(0x474c70u,4) && !requests,"Speculative lookup resolved missing input");
 const SourceContrailSnapshot adjacent{true,{{0x8000,{std::byte{1}}},{0x8001,{std::byte{2}}}}};
 const SourceContrailSnapshotMemory split(adjacent,lookup);
 check(!split.try_read_view(0x8000,2) && split.try_read_view(0x8001,1) && !requests,
  "One borrow joined two independent allocations");
 lazy.read(0x70000100u,bytes);
 check(!requests && std::ranges::equal(bytes,snapshot.slices.front().bytes),"Covered frame requested original data");
 rejects([&]{lazy.write(0x70000100u,bytes);});
 auto invalid_snapshot=snapshot;
 invalid_snapshot.authoritative=false;
 rejects([&]{SourceContrailSnapshotMemory rejected(invalid_snapshot,lookup);});
 check(!requests,"A rejected view requested original data");
 lazy.read(0x46a0d0u,bytes);
 check(requests==1 && bytes==pinned,"Deferred original data did not use the checked immutable owner");
 rejects([&]{lazy.read(0x70000101u,bytes);});
 rejects([&]{lazy.read(0x474c70u,bytes);});
 const auto invalid=[&](auto change){auto value=snapshot;change(value);rejects([&]{validate_source_contrail_snapshot(value);});};
 invalid([](auto&s){s.authoritative=false;});
 invalid([](auto&s){s.slices.front().address=0;});
 invalid([](auto&s){s.slices.front().address=0xfffffffeu;});
 invalid([](auto&s){s.slices.front().bytes.clear();});
 invalid([](auto&s){s.slices.push_back(s.slices.front());});
 invalid([](auto&s){s.slices.front().bytes.resize(2u*1024u*1024u+1u);});
 invalid([](auto&s){s.slices.resize(32769);});
 check(std::ranges::equal(bytes,pinned),"Rejected source input unexpectedly changed the read buffer");
 std::cout<<"PASS contrail snapshot: exact source bytes, pinned immutable data, missing mutable inputs, read-only policy and malformed bounds\n";return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
