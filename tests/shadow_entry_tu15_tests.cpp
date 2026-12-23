#include "halo2/source_shadow_frame_tu15.hpp"
#include "halo2/source_runtime_memory.hpp"
#include "../src/rendering/shadows/native_tu15_shadow_classify_direct.hpp"
#include "../src/rendering/shadows/source_live_shadow_queue_columns.hpp"
#include <fstream>
#include <algorithm>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <nlohmann/json.hpp>
using namespace halo2;
namespace {
void check(bool ok,const char *why){if(!ok)throw std::runtime_error(why);}
// Force the original body with an instruction trace and compare every access,
// including the partial ABI and caller storage left by a failed read or write.
struct QueueFault {};
struct QueueBank final:SourcePhysicsContactMemory {
  std::array<std::byte,0x1800> bank{};
  std::uint32_t cursor{};
  mutable std::vector<std::array<std::uint32_t,4>> calls;
  unsigned stop{},attempted{};
  bool callback_free{},rewrite{};
  static unsigned offset(std::uint32_t address) {
    if(address==0x4ecbd0u)return 0;
    if(address==0x4f0414u)return 4;
    check(address>=0x100 && address<=0x17fc,"Shadow classification escaped fixture");
    return address;
  }
  void put(unsigned address,std::uint32_t value,unsigned size=4) {
    std::memcpy(bank.data()+offset(address),&value,size);
  }
  void record(std::uint32_t address,std::size_t width,bool write)const {
    calls.push_back({cursor,address,unsigned(width),unsigned(write)});
    if(calls.size()==stop)throw QueueFault{};
  }
  void read(std::uint32_t address,std::span<std::byte> output)const override {
    record(address,output.size(),false);
    std::memcpy(output.data(),bank.data()+offset(address),output.size());
  }
  void write(std::uint32_t address,std::span<const std::byte> input)override {
    record(address,input.size(),true);
    std::memcpy(bank.data()+offset(address),input.data(),input.size());
    if(rewrite) {
      // The original loops revisit count and storage after each publication.
      if(address==0xb01)put(0xa04,2);
      if(address==0xe01)put(0xd08,0xe10);
      if(address==0x1002)put(0xf04,1);
    }
  }
  bool try_callback_free_write(std::uint32_t address,std::span<const std::byte> input)noexcept override {
    ++attempted;
    if(!callback_free || rewrite || address>=bank.size() || input.size()>bank.size()-address ||
       calls.size()==calls.capacity())return false;
    calls.push_back({cursor,address,unsigned(input.size()),1});
    std::memcpy(bank.data()+address,input.data(),input.size());
    return true;
  }
};
enum class ShadowCase {ordinary,none,no_model,no_render,negative,clusters_only,instances_only,self,rewrite};
struct Classification {
  SourcePhysicsWorldRuntimeAbi abi{};
  QueueBank memory;
  std::vector<SourcePhysicsContactRecordStore> observations;
  bool failed{};
};
void seed(ShadowCase kind,Classification& out) {
  auto& m=out.memory;
  m.rewrite=kind==ShadowCase::rewrite;
  m.bank.fill(std::byte{0xbd});
  constexpr unsigned owner=0x110001;
  // Object pool, tag table, owner definition, model and render tag.
  m.put(0x4ecbd0,0x100);m.put(0x144,0x200);m.put(0x4f0414,0x300);
  m.put(0x318,0x400);m.put(0x328,0x500);
  m.put(0x438,kind==ShadowCase::no_model?~0u:0xf0002u);
  m.put(0x504,kind==ShadowCase::no_render?~0u:0xe0001u);
  for(unsigned n=1;n<=3;++n) {
    const auto object=0x500+n*0x100;
    m.put(0x208+12*n,object);m.put(object,0x120001u);
    m.put(object+4,n==3?0x80000000u:0u);m.put(object+0xaa,n+32,1);
  }
  // A repeated owner and another generation of its slot exercise salted
  // comparison. Other rows cover both the caller mask and explicit flag.
  const std::array owners{owner,0x220001u,0x330003u,0x440002u,owner};
  const bool empty=kind==ShadowCase::negative;
  m.put(0x914,0xa00);m.put(0xa04,empty?0xfffeu:unsigned(owners.size()));
  m.put(0xa08,0xb01);m.put(0xa0c,0xc03);
  for(unsigned n=0;n<owners.size();++n) {
    m.put(0xb01+2*n,0xf35au+n,2);m.put(0xc03+4*n,owners[n]);
  }
  m.put(0x90c,0xd00);m.put(0xd04,empty?0xffffu:kind==ShadowCase::instances_only?0u:3u);
  m.put(0xd08,0xe00);m.put(0x918,0xf00);
  m.put(0xf04,empty?0x8000u:kind==ShadowCase::clusters_only?0u:2u);m.put(0xf08,0x1001);
  m.put(0x1700,0x80003000);m.put(0x1704,kind==ShadowCase::none?~0u:owner);
  m.put(0x1708,kind==ShadowCase::self?0x80000001u:0x80000000u);m.put(0x170c,4);
  auto& a=out.abi;a.gp={0x1234,0xbaba,0x9876,0xc003,0x1700,0xfefe,0x1ace,0x900};
  a.eflags=0xed7;a.xmm[2]={0x81234567u,1,2,3};a.fs_base=0x400000;
}
Classification classify(ShadowCase kind,bool trace,unsigned stop=0,bool callback_free=false,
                        bool observe=false,bool literal=true) {
  Classification out;
  seed(kind,out);
  auto& m=out.memory;
  auto& a=out.abi;
  m.calls.reserve(512);m.stop=stop;m.callback_free=callback_free;
  SourcePhysicsWorldRuntimeServices services;
  services.instruction=[&](auto pc){m.cursor=pc;};
  constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
  services.instruction_cursor={&m.cursor,&trace,nullptr,sites,std::this_thread::get_id(),
      &services.instruction.target_type(),literal};
  SourcePhysicsContactRecordObserver stores;
  if(observe)stores=[&](const auto& event){out.observations.push_back(event);};
  try{source_run_shadow_frame_tu15(m,0x168900,a,{0x27f,0x1f80},services,stores);}
  catch(const QueueFault&){out.failed=true;}
  return out;
}
void mount_queue(SourceRuntimeMemory& memory,const QueueBank& fixture) {
  constexpr auto writable=SourceRuntimeMemory::Access::ReadWrite;
  const auto bytes=std::span(fixture.bank);
  memory.mount(0x100,bytes.subspan(0x100),writable,"TU1.5 shadow frame and queues");
  memory.mount(0x4ecbd0,bytes.first(4),writable,"object pool pointer");
  memory.mount(0x4f0414,bytes.subspan(4,4),writable,"tag table pointer");
}
void direct_classification(ShadowCase kind,const Classification& expected,bool reference) {
  Classification direct;
  seed(kind,direct);
  SourceRuntimeMemory memory;
  mount_queue(memory,direct.memory);
  SourceRuntimeWriteSerial serial(memory,SourceRuntimeWriteSerial::Visibility::CallBoundary);
  auto& abi=direct.abi;
  abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x27f,0x1f80};
  const auto initial=abi;
  const auto ran=detail::try_shadow_classify_direct(memory,abi,&direct,serial,direct.memory.cursor,
      std::array{0x4c6854u,0x51df54u,0x4ecc18u,0x1100u});
  check(ran!=reference,"Shadow direct dispatch ignored the reference control");
  const auto& target=ran?expected.abi:initial;
  check(abi.gp==target.gp && abi.eflags==target.eflags && abi.fs_base==target.fs_base &&
        abi.xmm==target.xmm && abi.x87==target.x87 && abi.x87_status==target.x87_status &&
        abi.x87_depth==target.x87_depth && !abi.active_mmx && abi.floating_point &&
        abi.floating_point->x87_control_word==target.floating_point->x87_control_word &&
        abi.floating_point->mxcsr==target.floating_point->mxcsr,"Shadow direct ABI differs");
  const auto writes=std::count_if(expected.memory.calls.begin(),expected.memory.calls.end(),
      [](const auto& call){return call[3]!=0;});
  check(serial.load()==(ran?std::uint64_t(writes):0u) &&
        direct.memory.cursor==(ran?expected.memory.cursor:0u),"Shadow direct store count or cursor differs");
  const auto& bank=ran?expected.memory.bank:direct.memory.bank;
  check(std::ranges::equal(memory.view(0x100,bank.size()-0x100),std::span(bank).subspan(0x100)) &&
        std::ranges::equal(memory.view(0x4ecbd0,4),std::span(bank).first(4)) &&
        std::ranges::equal(memory.view(0x4f0414,4),std::span(bank).subspan(4,4)),
        "Shadow direct stack or queues differ");
}
void direct_refusals() {
  Classification data;
  seed(ShadowCase::ordinary,data);
  data.abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x27f,0x1f80};
  SourceRuntimeMemory memory;
  mount_queue(memory,data.memory);
  SourceRuntimeWriteSerial serial(memory,SourceRuntimeWriteSerial::Visibility::CallBoundary);
  const auto refused=[&](std::span<const std::uint32_t> anchors={}) {
    auto abi=data.abi;
    const auto writes=serial.load();
    std::array<std::byte,0x1700> initial;
    memory.read(0x100,initial);
    std::uint32_t cursor=0xfeed;
    check(!detail::try_shadow_classify_direct(memory,abi,&data,serial,cursor,anchors) &&
          cursor==0xfeed && abi.gp==data.abi.gp && abi.eflags==data.abi.eflags &&
          serial.load()==writes && std::ranges::equal(memory.view(0x100,initial.size()),initial),
          "Shadow direct refusal published a partial result");
  };
  refused(std::array{0xb00u}); // The watched word straddles the first flag.
  refused(std::array{0x16fcu}); // Last saved stack word.
  unsigned callbacks{};
  source_runtime_register_write_observer(memory,&callbacks,[&](auto,auto){++callbacks;});
  refused();
  source_runtime_unregister_write_observer(memory,&callbacks);
  source_runtime_register_write_guard(memory,&callbacks,[&](auto,auto){++callbacks;});
  refused();
  source_runtime_unregister_write_guard(memory,&callbacks);
  check(!callbacks,"Shadow direct admission invoked a callback");
  {SourceRuntimeWriteSerial every(memory);refused();}
  const auto set=[&](std::uint32_t at,std::uint32_t value) {
    memory.write(at,std::as_bytes(std::span(&value,1)));
  };
  set(0x208+12*2,0x2000);refused(); // late receiver lookup misses
  set(0x208+12*2,0x700);
  for(auto alias:{0x16f8u,0xa04u,0xc03u,0xe00u,0x8aau}) {
    set(0xa08,alias);refused(); // stack, header, IDs, second column, following receiver
  }
}
void shadow_classification() {
  const auto* control=std::getenv("HALO2_REFERENCE_SHADOW_QUEUES");
  const bool reference=control && *control;
  unsigned compared{};
  for(const auto kind:{ShadowCase::ordinary,ShadowCase::none,ShadowCase::no_model,
      ShadowCase::no_render,ShadowCase::negative,ShadowCase::clusters_only,
      ShadowCase::instances_only,ShadowCase::self,ShadowCase::rewrite}) {
    const auto original=classify(kind,true);
    check(!original.failed && !original.memory.attempted,"Trace bypassed the original classifier");
    if(kind!=ShadowCase::rewrite)direct_classification(kind,original,reference);
    const auto compare=[&](const Classification& expected,const Classification& actual) {
      const auto& a=expected.abi;const auto& b=actual.abi;
      check(a.gp==b.gp && a.xmm==b.xmm && a.eflags==b.eflags && a.fs_base==b.fs_base &&
          a.x87_status==b.x87_status && a.x87_depth==b.x87_depth &&
          a.floating_point && b.floating_point && a.floating_point->mxcsr==b.floating_point->mxcsr &&
          a.floating_point->x87_control_word==b.floating_point->x87_control_word,
          "Shadow classifier changed the returned or faulted ABI");
      check(expected.failed==actual.failed && expected.observations==actual.observations &&
          expected.memory.cursor==actual.memory.cursor &&
          expected.memory.bank==actual.memory.bank && expected.memory.calls==actual.memory.calls,
          "Shadow classifier changed the original ordered access prefix or retained storage");
      ++compared;
    };
    const auto native=classify(kind,false);
    check(reference==!native.memory.attempted,"Shadow classifier control did not select its requested path");
    compare(original,native);compare(original,classify(kind,false,0,true));
    auto observed=classify(kind,false,0,true,true);
    check(!observed.memory.attempted && !observed.observations.empty(),"Shadow store observer bypassed");
    compare(classify(kind,true,0,false,true),observed);
    const auto generic=classify(kind,false,0,true,false,false);
    check(!generic.memory.attempted,"Generic instruction policy admitted to native classifier");
    compare(original,generic);
    for(unsigned n=1;n<=original.memory.calls.size();++n)
      compare(classify(kind,true,n),classify(kind,false,n));
  }
  direct_refusals();
  std::cout<<"PASS "<<compared<<" secondary shadow queue classifications and fault prefixes, "
           <<"8 direct classifications and guarded refusals\n";
}
std::vector<std::byte> bytes(const std::string &hex){std::vector<std::byte>b;for(unsigned n=0;n<hex.size();n+=2)b.push_back(std::byte(std::stoul(hex.substr(n,2),nullptr,16)));return b;}
void shadow_queue_columns() {
  // Retain every column's address, width and identity across batch edges.
  std::array<SourceBspAdmissionRecord,35> rows{};
  const std::array<std::uint32_t,4> layout{0x1021,0x3101,0x4ff9,0x8021};
  for(unsigned n=0;n<rows.size();++n)
    rows[n]={0x80ab0000u+n,std::uint16_t(0x8000u+n),std::uint16_t(65535u-n),0x12345678u+n};
  for(const unsigned count:{0u,1u,15u,16u,17u,32u,35u}) {
    unsigned calls{},stores{};
    detail::publish_shadow_queue_rows(std::span(rows).first(count),layout,[&](auto inputs) {
      ++calls;
      check(!inputs.empty() && inputs.size()<=64 && inputs.size()%4==0,"Partial queue row");
      for(const auto &[at,data]:inputs) {
        const unsigned column=stores%4,row=stores/4;
        const auto& value=rows.at(row);
        const std::array<const void*,4> fields{&value.flags,&value.id,&value.other,&value.association};
        const unsigned width=column==0 || column==3?2:4;
        check(at==layout[column]+width*row && data.size()==width && data.data()==fields[column],
              "Queue input order, address, width or field changed");
        ++stores;
      }
    });
    check(stores==4*count && calls==(count+15)/16,"Queue batch dropped a row");
  }
  SourceRuntimeMemory memory;
  constexpr auto writable=SourceRuntimeMemory::Access::ReadWrite;
  memory.mount(0x1000,std::vector<std::byte>(256),writable,"shadow queue with unaligned columns");
  const std::array<std::uint32_t,4> streams{0x1021,0x1031,0x1041,0x1051};
  memory.write(0x1008,std::as_bytes(std::span(streams)));
  memory.write(streams[0],bytes("0100abff"));memory.write(streams[1],bytes("a1000000eeccbbaa"));
  memory.write(streams[2],bytes("34120000abcd0000"));memory.write(streams[3],bytes("ffffaa55"));
  detail::ShadowQueueColumns columns;
  columns.require_main(memory,streams,2);
  const auto first=columns.row(0),last=columns.row(1);
  check(first.id==0xa1 && first.flags==1 && first.other==0x1234 && first.association==65535 &&
        last.id==0xaabbccee && last.flags==0xffab && last.other==0xcdab && last.association==0x55aa,
        "Shadow queue columns changed row order, salts or association words");
  bool rejected=false;
  try{(void)columns.row(2);}catch(const FormatError&){rejected=true;}
  check(rejected,"Shadow queue column admitted a row beyond the selected count");
  memory.write(streams[2]+4,bytes("44332211"));
  if(memory.try_read_view(0x1000,256))
    check(columns.try_secondary(memory,0x1000,2) && columns.row(1).other==0x11223344,
        "Secondary shadow queue retained the previous column contents");
  // Two separately owned rows still permit the original scalar walk.
  memory.mount(0x2000,bytes("0100"),writable,"first association");
  memory.mount(0x2002,bytes("0200"),writable,"second association");
  memory.write(0x1014,bytes("00200000"));
  check(!columns.try_secondary(memory,0x1000,2) &&
        Bytes(memory.view(0x2000,2)).u16(0)==1 && Bytes(memory.view(0x2002,2)).u16(0)==2,
        "Secondary queue spanned separate storage owners");
  rejected=false;
  try{(void)columns.row(0);}catch(const FormatError&){rejected=true;}
  check(rejected,"Refused shadow queue retained a previous row");
}
}
int main(int argc,char **argv)try {
  shadow_queue_columns();
  shadow_classification();
  check(argc==2,"Supply original shadow admission fixture");std::ifstream file(argv[1]);if(!file)return 77;
  const auto fixture=nlohmann::json::parse(file);unsigned cases{};
  check(fixture.at("original_sha256")=="21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd","Shadow fixture is not the authenticated TU1.5 image");
  for(const auto &c:fixture.at("cases")) {
    SourceRuntimeMemory m;
    for(const auto &reference:c.at("initial_banks")) {
      const auto &b=fixture.at("banks").at(reference.get<unsigned>());
      auto data=b.contains("hex")?bytes(b.at("hex")):std::vector<std::byte>(b.at("zero_bytes").get<unsigned>());
      if(b.contains("patches"))for(const auto &patch:b.at("patches")) {
        const auto value=bytes(patch.at("hex"));const auto offset=patch.at("offset").get<unsigned>();
        check(offset<=data.size() && value.size()<=data.size()-offset,"Scratch fixture patch exceeds its declared bank");
        std::copy(value.begin(),value.end(),data.begin()+offset);
      }
      m.mount(b.at("address"),std::move(data),SourceRuntimeMemory::Access::ReadWrite,"declared original shadow admission ABI bank");
    }
    SourcePhysicsWorldRuntimeAbi abi{};abi.gp=c.at("entry_gp").get<decltype(abi.gp)>();abi.eflags=0x202;
    std::vector<std::uint32_t> trace;SourcePhysicsWorldRuntimeServices services;services.instruction=[&](auto p){trace.push_back(p);};
    services.required_owner=[&](auto &memory,const auto &call,auto &state,const auto &observe){
      if(source_shadow_frame_tu15_owns_entry(call.target))
        source_run_shadow_frame_tu15(memory,call.target,state,{0x27f,0x1f80},services,observe);
      else throw std::runtime_error("Shadow admission reached an unowned original callee");
    };
    source_run_shadow_frame_tu15(m,c.value("entry",fixture.at("entry").get<unsigned>()),abi,{0x27f,0x1f80},services);
    check(abi.gp==c.at("exit_gp").get<decltype(abi.gp)>(),"Original shadow admission GP output differs");
    check((abi.eflags&0xcd5u)==(c.at("eflags").get<unsigned>()&0xcd5u),"Original shadow admission flags differ");
    check(trace==c.at("instructions").get<decltype(trace)>(),"Original shadow admission instruction path differs");
    for(unsigned n=0;n<8;++n){const auto hex=c.at("exit_xmm")[n].get<std::string>();for(unsigned k=0;k<4;++k)check(abi.xmm[n][k]==std::stoul(hex.substr(24-k*8,8),nullptr,16),"Original shadow admission SSE output differs");}
    for(const auto &reference:c.at("final_banks")){const auto &b=fixture.at("banks").at(reference.get<unsigned>());const auto expected=bytes(b.at("hex"));const auto actual=m.view(b.at("address"),expected.size());if(!std::ranges::equal(actual,expected)){const auto mismatch=std::ranges::mismatch(actual,expected);std::cerr<<"case="<<cases<<" address="<<std::hex<<b.at("address").get<unsigned>()+std::distance(actual.begin(),mismatch.in1)<<" got="<<unsigned(*mismatch.in1)<<" expected="<<unsigned(*mismatch.in2)<<std::dec<<"\n";throw std::runtime_error("Original shadow admission retained memory differs");}}
    check(abi.x87_depth==0,"Shadow admission retained an unconsumed x87 value");
    check(abi.x87_status==c.at("x87_status").get<unsigned>(),"Shadow admission changed original x87 status");
    check(abi.floating_point && abi.floating_point->mxcsr==c.at("mxcsr").get<unsigned>(),"Shadow admission changed original MXCSR");
    ++cases;
  }
  std::cout<<"PASS original TU1.5 shadow admission: "<<cases<<" instruction/GP/SSE/flag/observed-memory cases\n";return 0;
}catch(const std::exception &e){std::cerr<<e.what()<<'\n';return 1;}
