// The private locals are deliberately not exported by the factory. The
// standalone validator compiles this TU once, with section GC for unrelated
// factory owners. Any unmodeled dependency reached by a fixture must fail.
#include "gameplay/objects/native_object_factory_nodebuild_tu15.cpp"
#include <ctime>
#include <iostream>
#include <random>

namespace halo2 {
void native_tu15_data_array_delete(SourcePhysicsContactMemory &,std::uint32_t,std::uint32_t){std::abort();}
NativeTu15Velocities native_tu15_object_velocities(const SourcePhysicsContactMemory &,std::uint32_t){std::abort();}
void native_tu15_page_allocate_abi(SourcePhysicsContactMemory &,SourcePhysicsContactRuntimeAbi &,
    const SourcePhysicsContactRuntimeServices &,const SourcePhysicsContactRecordObserver &){std::abort();}
namespace native_object_factory_tu15 {
using Byte=std::uint8_t;
void animation_fade_start(M&,u32,Byte,u32,const UnitFp&){std::abort();}
u32 manager_aim_handle(const M&,u32,u32){std::abort();}
u32 manager_overlay_trial(M&,u32,u32,u32,u32,const UnitFp&){std::abort();}
Byte unit_animation_allows(const M&,u32,u32){std::abort();}
void object_disconnect_from_map(M&,u32,PlacementFp&){std::abort();}
void object_reconnect_to_map(M&,u32,u32,PlacementFp&){std::abort();}
Byte object_function_value(M&,u32,u32,OriginalOutput&,u16,u32){std::abort();}
void quaternion_rotation(M&,u32,u32,u32){std::abort();}
u32 animation_fade_remaining(const M&,u32,u32){std::abort();}
bool animation_interpolation_start(M&,u32,u32,u32,u32,u32,const UnitFp&){std::abort();}
bool animation_manager_setup(M&,u32,u32,u32,bool,u16,u32){std::abort();}
bool manager_start_named_overlay(M&,u32,u32,u32,u32,u32,u32,const UnitFp&){std::abort();}
u32 object_marker_matrices(M&,u32,u32,u16,bool,u32,u32){std::abort();}
namespace unit_actions {
Byte weapon_slot_flagged(const M&,u32,u32){std::abort();}
}
namespace device_animation {
void basis_matrix(M&,u32,u32,u32,u32,const Fp&){std::abort();}
u32 channel_seconds(const M&,u32,const Fp&){std::abort();}
const M& position_track_backing(const M&)noexcept{std::abort();}
void matrix_inverse(M&,u32,u32,const Fp&){std::abort();}
void matrix_orientation(M&,u32,u32,const Fp&){std::abort();}
void orientation_compose(M&,u32,u32,u32,const Fp&){std::abort();}
void overlay_lookup(const M&,u32,u32,u32,u32,u32,FrameWord*,FrameWord*,FrameWord*,FrameWord&){std::abort();}
}
namespace weapon_animation {
QueryScope::QueryScope(QueryOrigin,u32){std::abort();}
QueryScope::~QueryScope(){std::abort();}
u32 channel_animation(const M&,u32){std::abort();}
u32 channel_valid(const M&,u32){std::abort();}
u32 graph_animation(const M&,u32,u32){std::abort();}
bool manager_set_state(M&,u32,u32,u32,u32,u32,u32,u32,const Fp&,QueryOrigin,u32*){std::abort();}
void manager_variant(M&,u32,FrameWord&,u32,const Fp&){std::abort();}
void channel_set_frame(M&,u32,u32,const Fp&){std::abort();}
bool channel_start(M&,u32,u32,u32,u32,u32,Byte,Byte,Byte){std::abort();}
bool channel_stopped(const M&,u32){std::abort();}
bool manager_start_channel(M&,u32,u32,u32,u32,u32,Byte,Byte,Byte,const Fp&){std::abort();}
}
namespace {
void check(bool ok,const char* message){if(!ok)throw std::logic_error(message);}
constexpr u32 pool=0x510000,rows=0x511000,body=0x512000,tags=0x513000,definition=0x514000;
constexpr u32 object=0x80000000,nodes=body+0x580;
struct Event {
  u32 address,width;
  bool store;
  std::array<std::byte,16> data{};
  bool operator==(const Event&)const=default;
};
struct Bank final : M {
  static constexpr u32 begin=0x470000,end=0x570000;
  std::vector<std::byte> data=std::vector<std::byte>(end-begin);
  SourceDirectPageIndex index;
  mutable std::vector<Event> events;
  bool recording=true,views=false;
  u32 stop{};
  Bank()=default;
  Bank(const Bank&)=delete;
  void expose(u32 at,u32 backing) {
    auto& block=index.blocks[at>>22];
    if(!block)block=std::make_unique<SourceDirectPageIndex::Block>();
    (*block)[(at>>12)&1023]={data.data()+(backing-begin),false};
  }
  void fast(bool enabled) {
    if(enabled)for(u32 at=begin;at<end;at+=4096)expose(at,at);
    direct_pages_=enabled?&index:nullptr;
  }
  static bool valid(u32 a,std::size_t n){return a>=begin && a<=end && n<=end-a;}
  std::optional<std::span<const std::byte>> try_read_view(u32 a,std::size_t n)const noexcept override {
    if(!views || !valid(a,n))return {};
    return std::span(data).subspan(a-begin,n);
  }
  void event(u32 a,bool store,std::span<const std::byte> b)const {
    if(!recording)return;
    check(b.size()<=16,"invalid event width");
    Event e{a,u32(b.size()),store};
    if(!b.empty())std::memcpy(e.data.data(),b.data(),b.size());
    events.push_back(e);
    if(stop && events.size()==stop)throw std::runtime_error("test access fault");
  }
  void read(u32 a,std::span<std::byte> out)const override {
    if(!valid(a,out.size()))throw std::runtime_error("unmapped test read");
    auto bytes=std::span(data).subspan(a-begin,out.size());
    event(a,false,bytes);
    if(!out.empty())std::memcpy(out.data(),bytes.data(),out.size());
  }
  void write(u32 a,std::span<const std::byte> b)override {
    if(!valid(a,b.size()))throw std::runtime_error("unmapped test write");
    event(a,true,b);
    if(!b.empty())std::memcpy(data.data()+(a-begin),b.data(),b.size());
  }
  void put(u32 a,u32 value,u32 bytes=4) {
    check(bytes<=4 && valid(a,bytes),"invalid test input");
    std::memcpy(data.data()+(a-begin),&value,bytes);
  }
  void children(u32 count) {
    constexpr u32 first=0x518000;
    put(body+0x10u,count?1u:none);
    for(u32 j=1;j<=count;++j) {
      const u32 addr=first+0x800u*(j-1);
      std::memcpy(data.data()+(addr-begin),data.data()+(body-begin),0x800);
      put(rows+j*12u+8u,addr);
      put(addr+0x10u,none);
      put(addr+0xcu,j<count?j+1u:none);
      put(addr+0x14u,object);
      put(addr+0x18u,0,1);
    }
  }
  void init(u32 seed) {
    put(object_pool,pool);put(pool+0x44,rows);put(rows+8,body);put(tag_instances,tags);put(tags+8,definition);
    put(body,0x82000000);put(body+4,0x40000000u|((seed&1u)<<10));put(body+0x14,none);put(body+0xb4,none);
    put(body+0x114,52,2);put(body+0x116,nodes-body,2);put(body+0x112,0xffff,2);
    put(body+0x64,bits(float(seed)));put(body+0x68,0xbf000000);put(body+0x6c,0x3f000000);
    put(body+0x70,one);put(body+0x84,one);put(body+0xa0,seed&2u?one:0x3f000000);
    put(definition,seed&4u?0x10000001:1);put(definition+4,one);put(definition+0x38,none);
    put(definition+8,0x3f000000);put(definition+0x20,seed&8u?one:0);put(definition+0x28,one);
    put(nodes,one);for(u32 i:{1,5,9})put(nodes+4*i,one);
  }
};

struct Proof {
  u32 samples{},faults{},nested{},accesses{},stores{},owners{};
  bool trace{};
  void record(const Bank& bank,std::span<const u32> result) {
    ++owners;
    accesses+=bank.events.size();
    // The optional comparison against a separately compiled prior factory
    // uses only defined fields. Never serialize native struct padding.
    if(trace) {
      const std::array header{u32(result.size()),u32(bank.events.size())};
      std::fwrite(header.data(),sizeof(u32),header.size(),stdout);
      std::fwrite(result.data(),sizeof(u32),result.size(),stdout);
    }
    for(const auto& e:bank.events) {
      stores+=e.store;
      if(trace) {
        const std::array header{e.address,e.width,u32(e.store)};
        std::fwrite(header.data(),sizeof(u32),header.size(),stdout);
        std::fwrite(e.data.data(),1,e.width,stdout);
      }
    }
  }
};
#ifndef LEGACY_NODE_FACTORY
using Storage=Frame::Storage;
constexpr u32 start=Frame::base,extent=Frame::size;
struct Reuse {
  alignas(Frame) std::array<std::byte,sizeof(Frame)> bytes;
  template<class Work> void run(M& m,Storage policy,Work work) {
    NodeRebuildFp fp{0x27f,0,0x1f80};
    auto* f=std::construct_at(reinterpret_cast<Frame*>(bytes.data()),m,fp,policy);
    try {work(*f);} catch(...) {std::destroy_at(f);throw;}
    std::destroy_at(f);
  }
};
template<class F> void fault(Proof& proof,F operation) {
  try {operation();} catch(const std::runtime_error&) {++proof.faults;return;}
  throw std::logic_error("missing frame fault");
}
void check_frame(Proof& proof,Storage storage) {
  Bank bank;
  Reuse cell;
  cell.bytes.fill(std::byte{0xa5});
  const auto lazy=storage==Storage::on_access;
  cell.run(bank,storage,[&](Frame& f) {
    const auto empty=lazy?0u:extent;
    check(f.initialized()==empty && f.mark()==0,"wrong entry");
    std::span<std::byte,0> none;
    check(f.try_read_words(start,none) && f.try_read_words(start+extent,none) &&
          !f.try_read_words(start+extent+1,none),"zero size view");
    std::array<std::byte,4> b;
    b.fill(std::byte{0x77});
    for(u32 a:{start-2,start+extent-3,start+extent,0xffffffffu}) {
      check(!f.try_read_words(a,std::span(b)),"escaped view");
      check(b[0]==std::byte{0x77} && b[3]==b[0],"refusal copied data");
      fault(proof,[&]{f.r32(a);});
      fault(proof,[&]{f.w32(a,1);});
    }
    fault(proof,[&]{f.w128(0xffffffffu,{one,2,3,4});});
    fault(proof,[&]{f.w64(start+extent-7,one,2);});
    check(f.initialized()==empty,"fault or view refusal initialized data");
    bank.put(body,0x12345678);
    check(!f.try_read_words(body,std::span(b)),"unexpected host view");
    bank.views=true;
    check(f.try_read_words(body,std::span(b)) && std::bit_cast<u32>(b)==0x12345678,"host view");
    bank.views=false;
    bank.fast(true);
    check(f.try_read_words(body,std::span(b)) && std::bit_cast<u32>(b)==0x12345678,"host page");
    check(!f.try_read_words(body+4094,std::span(b)),"split host page");
    check(f.initialized()==empty,"host read touched private storage");
    bank.expose(start,body);
    check(f.try_read_words(start,std::span(b)) && !std::bit_cast<u32>(b) && !f.r32(start),
          "private bytes escaped to host page");
    f.w8(start+255,0x41);
    check(f.initialized()==(lazy?256u:extent),"wrong first block");
    f.w16(start+511,0x1234);
    check(f.initialized()==(lazy?768u:extent),"wrong split block");
    check(f.r32(start+254)==0x4100 && f.r32(start+510)==0x123400,"partial store");
    check(f.r8(start+351)==0 && f.r16(start+477)==0,"hole not zeroed");
    f.w64(start+251,0x44332211,0xaa998877);
    check(f.r32(start+253)==0x88774433,"overlap");
    const auto before=f.initialized();
    {
      Locals saved(f);
      const auto p=saved(63);
      check(p==start && f.mark()==64,"allocation alignment");
      f.w32(p+60,0x44332211);
      FrameMemory parent(f);
      Reuse second;
      second.bytes.fill(std::byte{0xb4});
      second.run(parent,storage,[&](Frame& child){
        check(child.mark()==64 && child.r32(p+60)==0x44332211,"lower parent read");
        check(!child.try_read_words(p+62,std::span(b)),"cross-floor view");
        bank.events.clear();
        child.w32(body,0xdeadbeefu);
        check(child.r32(body)==0xdeadbeefu && child.initialized()==empty &&
              bank.events.size()==2 && bank.events[0].store && bank.events[0].width==4 &&
              !bank.events[1].store && bank.events[1].width==4,"world forwarding");
        child.w16(p+61,0x7879);
        check(f.r32(p+60)==0x44787911 && child.r32(p+62)==0x4478,"cross-floor forwarding");
        check(child.r32(p+253)==0,"child inherited a parent local");
        child.w32(p+253,0xffffffffu);
        check(f.r32(p+253)==0x88774433,"child overwrote a parent local");
        auto at=child.allocate(261);
        check(at==p+64 && child.mark()==328,"nested allocation");
        FrameMemory middle(child);
        NodeRebuildFp fp{0x27f,0,0x1f80};
        Frame inner(middle,fp,storage);
        inner.w8(p+254,0x42);
        check(child.r32(p+253)==0xffff42ff && f.r32(p+253)==0x88774433,"grandchild routing");
        ++proof.nested;
      });
    }
    check(f.mark()==0 && f.initialized()==before,"release dropped local state");
    check(f.allocate(64)==start && f.r32(start+60)==0x44787911,"reused bytes");
    check(f.allocate(extent-64)==start+64 && f.allocate(0)==start+extent,"full allocation");
    check(f.try_read_words(start+extent,none) && f.initialized()==before,"empty final extent");
    f.w128(start+extent-16,{one,2,3,4});
    check(f.r32(start+extent-4)==4 && f.r8(start+extent-19)==0,"last local");
    fault(proof,[&]{f.w128(start+extent-15,{one,2,3,4});});
    fault(proof,[&]{f.r8(start+extent);});
    fault(proof,[&]{f.w16(start+extent-1,0xffffu);});
    fault(proof,[&]{f.r32(0xffffffffu);});
    check(f.r32(start+extent-4)==4,"partial failed store");
    // FrameMemory forwards bytewise. A split fault commits the prefix,
    // unlike a single scalar store that failed its complete-width check.
    FrameMemory alias(f);
    b.fill(std::byte{0x91});
    fault(proof,[&]{alias.write(start+extent-1,b);});
    check(f.r32(start+extent-4)==0x91000004u,"split write prefix");
    b.fill(std::byte{0x31});
    fault(proof,[&]{alias.read(start+extent-1,b);});
    check(b[0]==std::byte{0x91} && b[1]==std::byte{0x31},"split read prefix");
    for(u32 i=0;i<extent;i+=4)f.w32(start+i,0x5c5c5c5cu);
  });
  for(u32 trial=0;trial<12;++trial)cell.run(bank,storage,[&](Frame& f) {
    std::mt19937 rng(0xbe850u+trial);
    std::array<std::byte,extent> expected{};
    std::array<std::byte,32> row;
    const auto read=[&](u32 a) {
      check(f.try_read_words(start+a,std::span(row)) &&
            !std::memcmp(row.data(),expected.data()+a,row.size()),"local row differs");
      ++proof.samples;
    };
    read(trial*253);
    for(unsigned i=0;i<1024;++i) {
      const u32 a=rng()%(extent-32);
      const std::array<u32,4> words{u32(rng()),u32(rng()),u32(rng()),u32(rng())};
      const auto width=1u<<(rng()%5);
      switch(width) {
        case 1:f.w8(start+a,words[0]);break;
        case 2:f.w16(start+a,words[0]);break;
        case 4:f.w32(start+a,words[0]);break;
        case 8:f.w64(start+a,words[0],words[1]);break;
        case 16:f.w128(start+a,words);break;
      }
      std::memcpy(expected.data()+a,words.data(),width);
      read(a);
    }
    for(u32 p=0;p<extent;p+=32)read(p);
    fault(proof,[&]{f.allocate(extent+1);});
  });
}
#endif

void check_owners(Proof& proof) {
  Bank control,test;
  const auto sample=[&](Bank& bank,u32 seed,bool bounds,bool original,u32 stop) {
    std::fill(bank.data.begin(),bank.data.end(),std::byte{});
    bank.init(seed);
    bank.fast(seed&16u);
    bank.views=(seed&32u)!=0;
    if(seed&64u) {
      if(bounds)bank.put(body+4,0x100); // Connected, unchanged, no relink.
      else {
        bank.put(definition,0);
        bank.put(body+0x34b,2,1); // Early biped exit after clearing the flag.
      }
    }
    if(bounds && (seed&64u)) {
      bank.put(definition+8,0);bank.put(definition+0x20,0);
      bank.put(body+0x4c,seed&2u?one:0x3f000000);
    }
    if(!bounds && (seed&128u)) {
      // Root plus two child matrices, no animation or type hooks.
      constexpr u32 model=0x515000,mode=0x516000,records=0x517000;
      bank.put(body+4,0x60000000);bank.put(body+0x114,3*52,2);
      bank.put(body+0x112,0x380,2);bank.put(body+0xd4,none);
      bank.put(definition+0x38,1);bank.put(tags+24,model);bank.put(model+4,2);bank.put(tags+40,mode);
      bank.put(mode+0x48,3);bank.put(mode+0x4c,records);bank.put(type_table,0x518000);
      for(u32 i=0;i<3;++i) {
        bank.put(body+0x380+32*i+12,one);bank.put(body+0x380+32*i+28,one);
        bank.put(body+0x380+32*i+16,bits(float(i+1)));bank.put(records+0x60*i+4,i?i-1:0,2);
      }
    }
    bank.events.clear();
    bank.stop=stop;
    NodeRebuildFp fp{0x27f,std::uint16_t(seed%16),0x1f80u|((seed%4)<<13)};
    int result=0;
    try {
      if(original) {
        Frame frame(bank,fp); // Default remains eager in both factory versions.
        if(bounds)result=update_bounds(frame,object);
        else update_node_matrices(frame,object);
      } else {
        if(bounds)result=object_update_bounds(bank,object,fp);
        else object_update_node_matrices(bank,object,fp);
      }
    } catch(const std::runtime_error& error) {
      if(!stop || std::strcmp(error.what(),"test access fault"))throw;
      result=-1;
    }
    return std::array<u32,4>{u32(result),fp.control_word,fp.status,fp.mxcsr};
  };
  for(u32 seed=0;seed<256;++seed)for(bool bounds:{false,true}) {
    auto run=[&](u32 stop) {
      const auto expected=sample(control,seed,bounds,true,stop);
      const auto actual=sample(test,seed,bounds,false,stop);
      check(expected==actual && control.data==test.data && control.events==test.events,"owner changed");
      if(stop) {
        check(expected[0]==0xffffffffu,"access fault not exercised");
        ++proof.faults;
      } else if(bounds)check(expected[0]==unsigned(!(seed&64u)),"unexpected bounds response");
      proof.record(test,actual);
      return test.events.size();
    };
    const auto accesses=run(0);
    check(accesses>0,"owner empty");
    run(1+seed%accesses);
    if(seed==0 || seed==128)for(u32 i=1;i<=accesses;++i)run(i);
  }
}
// BF050 holds one private extent for the entire tree. Siblings and
// descendants may reuse released offsets, including on the fault path.
void check_rebuild(Proof& proof) {
  Bank control,test;
  const auto sample=[&](Bank& bank,u32 seed,bool original,u32 stop) {
    std::fill(bank.data.begin(),bank.data.end(),std::byte{});
    bank.init(seed);
    bank.fast(seed&1u);
    bank.views=(seed&2u)!=0;
    const u32 count=seed&4u?4u:0u;
    bank.children(count);
    if(count) {
      constexpr u32 first=0x518000;
      if(seed&8u) {
        // The second child descends from the first.
        bank.put(first+0x10u,2);
        bank.put(first+0xcu,3);
        bank.put(first+0x800+0x14u,1);
        bank.put(first+0x800+0xcu,none);
      }
      if(seed&16u)bank.put(first+2*0x800+0xaau,7,1);
    }
    bank.events.clear();
    bank.stop=stop;
    NodeRebuildFp fp{0x27f,std::uint16_t(seed%16),0x1f80u|((seed%4)<<13)};
    bool failed=false;
    try {
      if(original) {
        Frame frame(bank,fp);
        rebuild(frame,object);
      } else object_rebuild_nodes(bank,object,fp);
    } catch(const std::runtime_error& error) {
      if(!stop || std::strcmp(error.what(),"test access fault"))throw;
      failed=true;
    }
    check(failed==(stop!=0),"missing BF050 fault");
    return std::array<u32,3>{fp.control_word,fp.status,fp.mxcsr};
  };
  for(u32 seed=0;seed<32;++seed) {
    const auto run=[&](u32 stop) {
      const auto expected=sample(control,seed,true,stop);
      const auto actual=sample(test,seed,false,stop);
      check(expected==actual && control.data==test.data && control.events==test.events,"BF050 changed");
      if(stop) ++proof.faults;
      proof.record(test,actual);
      return u32(test.events.size());
    };
    const auto accesses=run(0);
    check(accesses>0 && r32(test,body+0x3c)==(seed&2u?one:0x3f000000u),"BF050 root drift");
    if(seed&4u)for(u32 j=1;j<=4;++j) {
      const u32 addr=r32(test,rows+j*12u+8u);
      const auto radius=j==3 && (seed&16u)?0u:(seed&2u?one:0x3f000000u);
      check(r32(test,addr+0x3c)==radius,"BF050 child drift");
    }
    if(seed==12u)for(u32 n=1;n<=accesses;++n)run(n);
    else {run(1);run(1+seed*139u%accesses);run(accesses);}
  }
}
#ifndef LEGACY_NODE_FACTORY
// Compare the five public consumers with the same operation in an eager
// frame. Exercise exits both before and after the first private mask,
// product aliases, the first-person reset stores and each interruption.
void check_consumers() {
  Bank prior,live;
  constexpr u32 view=0x530000u,model=0x515000u,render=0x516000u,selected=0x517000u;
  u32 compared=0,faults=0;
  const auto sample=[](Bank& bank,u32 seed,u32 kind,bool eager,u32 stop) {
    std::fill(bank.data.begin(),bank.data.end(),std::byte{});
    bank.init(seed);
    bank.fast(seed&2u);
    bank.views=(seed&4u)!=0;
    bank.put(fp_views,view);
    bank.put(view+4,none);
    bank.put(view+0x10,none);
    bank.put(view+0x1020,none);
    if(!(seed&1u)) {
      bank.put(body+0x110u,32,2);
      bank.put(body+0x112u,0x380u,2);
      bank.put(rows+3u,3,1); // no unit overlays
      bank.put(definition+0x38,1);bank.put(tags+24,model);bank.put(model+4,2);bank.put(tags+40,render);
      for(u32 i=0;i!=8;++i)bank.put(model+0xa4+4*i,seed+i);
    }
    bank.events.clear();
    bank.stop=stop;
    NodeRebuildFp fp{0x27f,std::uint16_t(seed%16),0x1f80u|((seed%4)<<13)};
    u32 result=0;
    const auto output=nodes+((seed&1u)?0u:64u);
    const auto slot=seed&1u;
    try {
      if(eager) {
        Frame f(bank,fp);
        switch(kind) {
        case 0:result=deferred_node_matrices(f,object,selected,nodes);break;
        case 1:first_person_update(f,0);break;
        case 2:first_person_rebuild(f,0,slot);break;
        case 3:first_person_state(f,0x400000cu,0,slot,true);break;
        case 4:result=product(f,nodes,nodes,output);break;
        }
      } else {
        switch(kind) {
        case 0:result=object_deferred_node_matrices(bank,object,selected,nodes,fp);break;
        case 1:native_object_factory_tu15::first_person_update(bank,0,fp);break;
        case 2:native_object_factory_tu15::first_person_rebuild(bank,0,slot,fp);break;
        case 3:native_object_factory_tu15::first_person_state(bank,0x400000cu,0,slot,true,fp);break;
        case 4:result=matrix_product(bank,nodes,nodes,output,fp.mxcsr);break;
        }
      }
    } catch(const std::runtime_error& e) {
      if(!stop || std::strcmp(e.what(),"test access fault"))throw;
      result=none;
    }
    return std::array<u32,4>{result,fp.control_word,fp.status,fp.mxcsr};
  };
  for(u32 seed=0;seed<8;++seed)for(u32 kind=0;kind<5;++kind) {
    auto run=[&](u32 stop) {
      const auto expected=sample(prior,seed,kind,true,stop);
      const auto actual=sample(live,seed,kind,false,stop);
      check(expected==actual && prior.data==live.data && prior.events==live.events,"node consumer changed");
      check(!stop || (expected[0]==none && prior.events.size()==stop),"consumer failed to stop");
      ++compared;
      faults+=bool(stop);
      return u32(prior.events.size());
    };
    const auto size=run(0);
    // A fully mapped direct-page read does not call the scalar bank.
    if(!size) {check(seed&2u,"scalar consumer made no reads");continue;}
    if(!seed)for(u32 stop=1;stop<=size;++stop)run(stop);
    else {run(1);run(size);}
  }
  std::cout<<compared<<' '<<faults<<' ';
}
#endif
void checks(bool trace) {
  Proof proof;
  proof.trace=trace;
#ifndef LEGACY_NODE_FACTORY
  if(!trace) {
    check_frame(proof,Storage::eager);
    check_frame(proof,Storage::on_access);
    check_consumers();
  }
#endif
  check_owners(proof);
  check_rebuild(proof);
  if(trace) {
    check(!std::fflush(stdout) && !std::ferror(stdout),"incomplete owner trace");
    return;
  }
  std::cout<<proof.samples<<' '<<proof.faults<<' '<<proof.nested<<' '
           <<proof.owners<<' '<<proof.accesses<<' '<<proof.stores<<'\n';
}
std::int64_t now() {
  timespec ts{};
  check(!clock_gettime(CLOCK_THREAD_CPUTIME_ID,&ts),"clock");
  return std::int64_t(ts.tv_sec)*1000000000+ts.tv_nsec;
}
void timing() {
  Bank bank;
  bank.fast(true);bank.recording=false;
  NodeRebuildFp fp{0x27f,0,0x1f80};
  u32 count,site;
  while(std::cin>>count>>site) {
    bank.init(3);
    const u32 children=site==3?4u:0u;
    bank.children(children);
    const auto start=now();
    u32 changed=0;
    if(site==0)for(u32 i=0;i<count;++i)object_update_node_matrices(bank,object,fp);
    else if(site==1)for(u32 i=0;i<count;++i)changed+=object_update_bounds(bank,object,fp);
    else for(u32 i=0;i<count;++i)object_rebuild_nodes(bank,object,fp);
    const auto elapsed=now()-start;
    check(changed==(site==1?count:0) && r32(bank,nodes)==one,"timed owner drift");
    if(site)check(r32(bank,body+0x3c)==one,"timed bounds drift");
    for(u32 j=1;j<=children;++j) {
      const u32 addr=r32(bank,rows+j*12u+8u);
      check(r32(bank,addr+0x580u)==one && r32(bank,addr+0x3cu)==one,"timed child drift");
    }
    std::cout<<elapsed<<std::endl;
  }
}
} // namespace
} // namespace native_object_factory_tu15
} // namespace halo2
int main(int argc,char** argv) try {
  if(argc==2 && !std::strcmp(argv[1],"time"))halo2::native_object_factory_tu15::timing();
  else halo2::native_object_factory_tu15::checks(argc==2 && !std::strcmp(argv[1],"trace"));
} catch(const std::exception& e) {
  std::cerr<<e.what()<<'\n';
  return 1;
}
