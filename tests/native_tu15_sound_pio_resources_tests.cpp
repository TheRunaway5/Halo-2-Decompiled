#include "halo2/source_runtime_sound_pio_resources.hpp"
#include "halo2/source_runtime_write_protection.hpp"
#include "halo2/native_tu15_audio_preference.hpp"
#include "halo2/native_tu15_sound_sdk_prefix_data.hpp"
#include "halo2/source_runtime_sound_sdk_resources.hpp"
#include "halo2/source_sound_sdk_tu15.hpp"
#include "halo2/source_sound_hardware_storage_tu15.hpp"
#include "halo2/source_sound_dma_storage_tu15.hpp"
#include <SDL.h>
#include <nlohmann/json.hpp>
#include <algorithm>
#include <fstream>
#include <iostream>
#include <thread>
using namespace halo2;
namespace {
using Json=nlohmann::json;
void check(bool b,const char* text){if(!b)throw std::runtime_error(text);}
template<class F>void rejected(F action){bool caught=false;try{action();}catch(const std::exception&){caught=true;}check(caught,"Unsupported native PIO operation was accepted");}
void put(SourceRuntimeMemory& m,std::uint32_t p,std::uint32_t v){std::array<std::byte,4> b{};for(unsigned i=0;i<4;++i)b[i]=std::byte(v>>(8*i));m.write(p,b);}
std::uint32_t word(const SourceRuntimeMemory& m,std::uint32_t p){const auto b=m.view(p,4);std::uint32_t v{};for(unsigned i=0;i<4;++i)v|=std::to_integer<unsigned>(b[i])<<(8*i);return v;}
std::vector<std::byte> unhex(const std::string& s){std::vector<std::byte> b(s.size()/2);for(std::size_t i=0;i<b.size();++i)b[i]=std::byte(std::stoul(s.substr(i*2,2),nullptr,16));return b;}
void equal(const SourceRuntimeMemory& m,std::uint32_t p,const Json& hex,const char* text){const auto b=unhex(hex.get<std::string>());check(std::ranges::equal(m.view(p,b.size()),b),text);}
struct WriteAudit {
 SourceRuntimeMemory& memory;std::uint32_t target;unsigned observed{};bool protected_range{},throw_observer{};const std::thread::id thread=std::this_thread::get_id();
 WriteAudit(SourceRuntimeMemory& m,std::uint32_t p):memory(m),target(p){source_runtime_register_write_guard(memory,this,[this](auto address,auto bytes){if(protected_range&&address<target+8&&std::uint64_t(address)+bytes>target)throw std::runtime_error("Actual native PIO source range permission rejects mutable borrow");});source_runtime_register_write_observer(memory,this,[this](auto address,auto bytes){if(address<target+8&&std::uint64_t(address)+bytes>target){check(std::this_thread::get_id()==thread&&address==target&&bytes==8,"Native PIO mutable borrow escaped its exact creator-thread8-byte audit");++observed;if(throw_observer)throw std::runtime_error("Actual native PIO mutable-borrow observer interrupts before worker publication");}});}
 ~WriteAudit(){source_runtime_unregister_write_observer(memory,this);source_runtime_unregister_write_guard(memory,this);}
};
struct Frontier{};
using Inspect=std::function<void(SourceRuntimeMemory&,const std::shared_ptr<SourceRuntimeSoundDmaResources>&,
 const std::shared_ptr<SourceRuntimeSoundEpOutputResources>&,SourceRuntimeSoundResetResources&,const SourcePhysicsWorldRuntimeAbi&)>;
void prefix(const std::shared_ptr<SdlSoundPlatform>& output,const std::filesystem::path& config,const Inspect& inspect){
 constexpr std::uint32_t fs=0x60200000,stack=0x2008000;
 SourceRuntimeMemory memory;mount_native_tu15_sound_sdk_prefix_data(memory);mount_native_tu15_sound_dma_imports(memory);
 memory.mount(0x2000000,std::vector<std::byte>(0x20000),SourceRuntimeMemory::Access::ReadWrite,"native PIO caller stack");
 memory.mount(fs,std::vector<std::byte>(4096),SourceRuntimeMemory::Access::ReadWrite,"native PIO passive source executor");
 NativeTu15AudioPreference preference(memory,output,native_tu15_load_audio_preference(config));preference.publish();
 SourceRuntimeSoundSdkResources sdk(memory,fs);auto dma=std::make_shared<SourceRuntimeSoundDmaResources>(memory,output);SourceRuntimeSoundResetResources reset(memory,output,fs);
 SourcePhysicsWorldRuntimeAbi abi{};abi.fs_base=fs;abi.gp[4]=stack;abi.eflags=0x202;abi.floating_point=SourcePhysicsFactoryFloatingPoint{0x27f,0x1f80};SourcePhysicsWorldRuntimeServices services;
 for(auto entry:{0x387baau,0x387bb5u,0x38a988u,0x38a993u}){put(memory,stack,0x2100000);abi.gp[4]=stack;source_run_sound_sdk_tu15(memory,entry,abi,*abi.floating_point,services);}
 services.required_owner=[&](auto& bank,const auto& call,auto& state,const auto& observer){
  if(call.target==0x38e8c9){check(call.instruction==0x38eca3&&!call.tail&&word(memory,state.gp[4])==0x38eca8&&dma->allocations().size()==16,"PIO prerequisite lacks genuine prior SDK/reset/storage");auto ep=std::make_shared<SourceRuntimeSoundEpOutputResources>(memory,dma,output);inspect(memory,dma,ep,reset,state);throw Frontier{};}
  if(reset.try_call(bank,call,state,*state.floating_point,services,observer)||dma->dispatch(bank,call,state)||sdk.dispatch(bank,call,state,observer))return;
  if(source_sound_hardware_storage_tu15_owns_entry(call.target)){source_run_sound_hardware_storage_tu15(bank,call.target,state,*state.floating_point,services,observer);return;}
  if(source_sound_dma_storage_tu15_owns_entry(call.target)){source_run_sound_dma_storage_tu15(bank,call.target,state,*state.floating_point,services,observer);return;}
  if(source_sound_sdk_tu15_owns_entry(call.target)){source_run_sound_sdk_tu15(bank,call.target,state,*state.floating_point,services,observer);return;}
  throw std::runtime_error("Unowned genuine SDK prerequisite before PIO component");
 };
 put(memory,stack,0x2100000);put(memory,stack+4,0);put(memory,stack+8,0x2001000);put(memory,stack+12,0);abi.gp[4]=stack;
 bool stopped=false;try{SourceRuntimeSoundSdkResources::CallScope s(&sdk);SourceRuntimeSoundDmaResources::CallScope d(dma.get());SourceRuntimeSoundResetResources::CallScope r(&reset);source_run_sound_sdk_tu15(memory,0x387877,abi,*abi.floating_point,services);}catch(const Frontier&){stopped=true;}
 check(stopped&&word(memory,0x2001000)==0,"PIO component invented cold configuration/factory success");preference.retire();
}
void prepare(SourceRuntimeSoundTableLimits& owner){
 const std::array<std::array<unsigned,3>,5> limits{{{0x38e90d,0xfe801104,0xff},{0x38e917,0xfe801108,0x3f},{0x38e921,0xfe80111c,0x7f},{0x38e92b,0xfe801124,0x1fff},{0x38e935,0xfe801138,0x7ff}}};
 const std::array<std::array<unsigned,3>,6> contexts{{{0x38e949,0xfe80112c,0},{0x38e954,0xfe801130,0x8000000},{0x38e959,0xfe801140,0},{0x38e95f,0xfe801144,0x8000000},{0x38e964,0xfe801150,0},{0x38e96d,0xfe801154,0x8000000}}};
 for(const auto& r:limits)check(owner.apply_limit(r[0],r[1],r[2]),"PIO actual table limit missing");for(const auto& r:contexts)check(owner.apply_context_bound(r[0],r[1],r[2]),"PIO actual physical context missing");
}
Json compare_routing(const Json& expected,SourceRuntimeMemory& memory,SourceRuntimeSoundPioResources& owner,
                     SourceRuntimeSoundResetResources& reset,SourcePhysicsWorldRuntimeAbi& abi,unsigned interruption) {
 const auto initial=abi;
 const auto checkpoint=memory.checkpoint();
 rejected([&]{owner.hrtf_submixes();});
 check(abi.gp==expected.at("initial_gp").get<decltype(abi.gp)>()&&
       (abi.eflags&0xcc5)==(expected.at("initial_eflags").get<unsigned>()&0xcc5),"HRTF route lacks its reached input state");
 for(const auto& operand:expected.at("operands")) {
  const auto p=operand.at("source").get<std::uint32_t>();
  const auto n=operand.at("hex").get<std::string>().size()/2;
  equal(memory,p,operand.at("hex"),"Stock HRTF routing operand lost its original bytes");
  check(memory.is_read_only(p,n),"Stock HRTF routing operand is writable");
 }
 auto wrong_frame=abi;wrong_frame.gp[6]^=128u;
 rejected([&]{owner.run_hrtf_routing_component(wrong_frame,*abi.floating_point,{});});
 auto wrong_fs=abi;wrong_fs.fs_base+=0x1000u;
 rejected([&]{owner.run_hrtf_routing_component(wrong_fs,*abi.floating_point,{});});
 check(checkpoint==memory.checkpoint()&&!owner.diagnostics().faulted,"Rejected HRTF entry changed retained state");
 Json instructions=Json::array(),stores=Json::array();
 SourcePhysicsWorldRuntimeServices services;
 services.instruction=[&](auto pc){
  instructions.push_back(pc);
  if(interruption==9&&pc==0x38e1a0u)put(memory,initial.gp[4]+4u,0x12345678u);
 };
 bool saw_pending=false;
 SourcePhysicsContactRecordObserver observe=[&](const auto& row){
  std::uint32_t value{};
  for(unsigned i=0;i<row.written.size();++i)value|=std::to_integer<std::uint32_t>(row.written[i])<<(8u*i);
  stores.push_back({row.instruction,row.address,row.written.size(),value});
  if(row.instruction!=0x38e197u)return;
  const auto queued=owner.diagnostics();
  check(row.before.empty()&&queued.queued_commands==1&&queued.completed_commands==2&&
        queued.available_payload_bytes==28&&!queued.hrtf_submixes,"HRTF action bypassed its pending queue or observed MMIO preimage");
  saw_pending=true;
  if(interruption==7)throw std::runtime_error("Declared HRTF method observation interruption");
  if(interruption==8)owner.drain();
 };
 const auto execute=[&]{owner.run_hrtf_routing_component(abi,*abi.floating_point,services,observe);};
 if(interruption>6) {
  rejected(execute);
  const auto status=owner.diagnostics();
  check(saw_pending&&status.cancelled_commands==1&&status.completed_commands==2&&status.queued_commands==0&&
        status.faulted&&reset.state().faulted&&!status.hrtf_submixes&&status.input_page_bound,
        "Interrupted HRTF write lost its queue cancellation or published a route");
  return {{"interruption",interruption},{"cancelled_routing_commands",1},{"completed_input_commands",2},
          {"routing_published",false},{"shared_control_faulted",true}};
 }
 execute();
 const auto status=owner.diagnostics();
 const auto submixes=expected.at("submixes").get<std::array<std::uint8_t,4>>();
 check(saw_pending&&status.hrtf_submixes==submixes&&owner.hrtf_submixes()==submixes&&status.completed_commands==3&&status.queued_commands==0&&
       status.available_payload_bytes==32&&!status.full_configuration_ready,"Native worker failed to commit the original HRTF submixes");
 check(instructions==expected.at("instructions")&&stores==expected.at("stores")&&
       abi.gp==expected.at("returned_gp").get<decltype(abi.gp)>()&&
       (abi.eflags&0xcc5)==(expected.at("returned_eflags").get<unsigned>()&0xcc5)&&
       abi.xmm==initial.xmm&&abi.fs_base==initial.fs_base&&abi.x87_status==initial.x87_status&&abi.x87_depth==initial.x87_depth,
       "Original/native bounded HRTF routing instructions, stores or returned ABI differ");
 equal(memory,0x2010000,expected.at("stack_hex"),"Native HRTF routing changed other original stack bytes");
 const auto finished=memory.checkpoint();
 auto replay=initial;
 rejected([&]{owner.run_hrtf_routing_component(replay,*abi.floating_point,{});});
 check(finished==memory.checkpoint()&&owner.diagnostics().hrtf_submixes==submixes,"HRTF duplicate request changed the committed route");
 auto reset_abi=initial;
 reset_abi.gp[1]=reset.control_lease().source_apu()+8u;reset_abi.gp[6]=reset_abi.gp[1];
 reset_abi.gp[4]=0x201a000u;put(memory,reset_abi.gp[4],0x38ec94u);put(memory,reset_abi.gp[4]+12u,0x389389u);
 check(reset.try_call(memory,{0x38ec8fu,0x38ec0eu,false},reset_abi,*reset_abi.floating_point,{})&&
       reset.control_lease().generation()!=status.generation&&!owner.diagnostics().hrtf_submixes,
       "The reset worker's next generation exposed a stale HRTF route");
 rejected([&]{owner.hrtf_submixes();});
 owner.retire();
 check(owner.diagnostics().retired&&!owner.diagnostics().hrtf_submixes,"Retired PIO generation exposed a live HRTF route");
 return {{"submixes",submixes},{"instructions",instructions.size()},{"stores",stores.size()},
         {"source_return",expected.at("returned_to")},{"routed_worker_commands",1},
         {"nonmutating_admission_rejections",3},{"routing_invalidated_by_reset",true},
         {"routing_retired",true},{"route_consumed_by_dsp",false}};
}
Json run_case(const Json& reference,const std::shared_ptr<SdlSoundPlatform>& output,const std::filesystem::path& config,unsigned interruption){
 Json result;prefix(output,config,[&](auto& memory,const auto& dma,const auto& ep,auto& reset,const auto& frontier){
  auto tables=std::make_shared<SourceRuntimeSoundTableLimits>(memory,dma,ep,reset.control_lease());prepare(*tables);
  auto owned=std::make_unique<SourceRuntimeSoundPioResources>(memory,dma,ep,tables,output,reset.control_lease());auto& owner=*owned;
  auto duplicate=[&]{const auto checkpoint=memory.checkpoint();std::string error;try{SourceRuntimeSoundPioResources second(memory,dma,ep,tables,output,reset.control_lease());}catch(const std::exception& e){error=e.what();}check(error.find("already has an owner")!=std::string::npos&&checkpoint==memory.checkpoint(),"Duplicate PIO domain was admitted or changed source");};duplicate();
  unsigned foreign_bank{};prefix(output,config,[&](auto& foreign_memory,const auto& foreign_dma,const auto& foreign_ep,auto& foreign_reset,const auto&){
   auto other_tables=std::make_shared<SourceRuntimeSoundTableLimits>(foreign_memory,foreign_dma,foreign_ep,foreign_reset.control_lease());prepare(*other_tables);const auto checkpoint=memory.checkpoint();
   rejected([&]{SourceRuntimeSoundPioResources invalid(memory,foreign_dma,foreign_ep,other_tables,output,reset.control_lease());});++foreign_bank;
   rejected([&]{SourceRuntimeSoundPioResources invalid(memory,dma,foreign_ep,tables,output,reset.control_lease());});++foreign_bank;
   rejected([&]{owner.require_control(foreign_memory,reset.control_lease());});++foreign_bank;check(memory.checkpoint()==checkpoint,"Foreign PIO bank mutated current storage");
  });
  unsigned distinct_worker{};
  {SourceRuntimeSoundResetResources other(memory,output,frontier.fs_base);auto repeated=frontier;repeated.gp[4]=0x201a000;repeated.gp[6]=repeated.gp[1];put(memory,repeated.gp[4],0x38ec94);put(memory,repeated.gp[4]+12,0x389389);
   check(other.try_call(memory,{0x38ec8f,0x38ec0e,false},repeated,*repeated.floating_point,{}),"Genuine distinct-worker reset was not owned");const auto other_control=other.control_lease();check(other_control.generation()==reset.control_lease().generation()&&!other_control.same_owner(reset.control_lease()),"Distinct-worker PIO fixture lacks equal genuine generations");const auto checkpoint=memory.checkpoint();
   rejected([&]{owner.require_control(memory,other_control);});++distinct_worker;rejected([&]{tables->require_control(memory,other_control);});++distinct_worker;rejected([&]{SourceRuntimeSoundPioResources invalid(memory,dma,ep,tables,output,other_control);});++distinct_worker;check(checkpoint==memory.checkpoint(),"Distinct native PIO worker changed source state");
  }
  {auto other_output=std::make_shared<SdlSoundPlatform>(SdlSoundPlatformConfiguration{SdlSoundPlatformConfiguration::Delivery::DeviceCallback,64,{}});const auto checkpoint=memory.checkpoint();rejected([&]{SourceRuntimeSoundPioResources invalid(memory,dma,ep,tables,other_output,reset.control_lease());});check(checkpoint==memory.checkpoint(),"Foreign actual PIO output changed source state");}
  const auto fill=reference.at("fill").get<unsigned>();for(const auto& row:dma->allocations())std::ranges::fill(memory.mutable_view(row.source,row.capacity),std::byte(fill));std::ranges::fill(memory.mutable_view(0x2010000,0x10000),std::byte(fill));put(memory,0x2018000,0x38ecb5);
  auto abi=frontier;abi.gp=reference.at("prefix").at("initial_gp").get<decltype(abi.gp)>();abi.eflags=0x202;for(unsigned i=0;i<8;++i)for(unsigned lane=0;lane<4;++lane)abi.xmm[i][lane]=0x3f800000u+i*0x1000u+lane;const auto shadow=abi;check(abi.gp[1]==reset.control_lease().source_apu()+8,"Declared original PIO source caller differs from genuine native APU");
  Json instructions=Json::array(),stores=Json::array();unsigned unknown{};SourcePhysicsWorldRuntimeServices services;
  services.instruction=[&](auto pc){instructions.push_back(pc);};
  auto observe=[&](const SourcePhysicsContactRecordStore& row){std::uint64_t value{};for(unsigned i=0;i<row.written.size();++i)value|=std::uint64_t(std::to_integer<unsigned>(row.written[i]))<<(8*i);stores.push_back({row.instruction,row.address,row.written.size(),value});if(row.address>=0xfe800000){check(row.before.empty(),"Native PIO MOV invented hardware preimage read");++unknown;}else check(row.before.size()==row.written.size(),"Native PIO ordinary source store lost its known preimage");if(interruption==1&&row.instruction==0x38e136)throw std::runtime_error("declared observer interruption after real notifier publication");if(interruption==2&&row.instruction==0x38e159)throw std::runtime_error("declared observer interruption after real native queue insertion");};
  if(interruption==1){rejected([&]{SourceRuntimeSoundEpOutputResources::CallScope e(ep.get());owner.run_prefix(abi,*abi.floating_point,services,observe);});check(owner.diagnostics().faulted&&reset.state().faulted&&owner.diagnostics().notifier_published,"PIO post-publication failure failed to abort actual shared control");result={{"interruption",interruption},{"shared_control_faulted",true},{"actual_notifier_publication_retained",true}};return;}
  {SourceRuntimeSoundEpOutputResources::CallScope e(ep.get());check(owner.run_prefix(abi,*abi.floating_point,services,observe)==0x38e140,"PIO prefix crossed tracking boundary");}
  const auto& expected=reference.at("prefix");check(instructions==expected.at("instructions")&&stores==expected.at("stores")&&abi.gp==expected.at("returned_gp").get<decltype(abi.gp)>()&&(abi.eflags&0xcc5)==(expected.at("returned_eflags").get<unsigned>()&0xcc5),"Original/native PIO prefix instructions/stores/GP/defined flags differ");equal(memory,0x2010000,expected.at("stack_hex"),"Original PIO complete caller stack differs");for(const auto& row:expected.at("dma_regions"))equal(memory,row.at("source"),row.at("hex"),"Original PIO retained16 DMA bytes differ");
  check(abi.xmm==shadow.xmm&&abi.fs_base==shadow.fs_base&&abi.x87_depth==shadow.x87_depth&&abi.x87_status==shadow.x87_status&&abi.active_mmx.has_value()==shadow.active_mmx.has_value(),"Native integer PIO prefix changed its retained shadow ABI");
  check(unknown==6&&owner.available_payload_bytes()==32&&owner.diagnostics().notifier_published&&!owner.diagnostics().full_configuration_ready,"PIO prefix fake capacity/configuration result");
  for(unsigned voice:{0u,255u}){const auto row=owner.notifier(voice);check(row.bytes.size()==64&&row.source==word(memory,0x3913a0)+32+voice*64&&row.native==memory.native_address(row.source,64),"Published native notifier domain is not actual source callback row backing");}rejected([&]{owner.notifier(256);});duplicate();
  const auto prefix_instructions=instructions.size(),prefix_stores=stores.size();instructions=Json::array();stores=Json::array();unknown=0;abi.gp=reference.at("input_component").at("initial_gp").get<decltype(abi.gp)>();
  const auto admitted_record=tables->bound_record(SourceRuntimeSoundTableLimits::Table::InputScatterGather,0x7ff);WriteAudit audit(memory,admitted_record.source);
  std::vector<unsigned> free_after_actions;auto input_observe=[&](const auto& row){observe(row);free_after_actions.push_back(owner.available_payload_bytes());if(row.instruction==0x38e168){audit.protected_range=interruption==3;audit.throw_observer=interruption==4;}};
  if(interruption==2){rejected([&]{SourceRuntimeSoundEpOutputResources::CallScope e(ep.get());owner.run_input_component(abi,*abi.floating_point,services,input_observe);});const auto state=owner.diagnostics();check(state.faulted&&reset.state().faulted&&state.cancelled_commands==1&&!state.input_page_bound,"PIO queued-action failure lost real cancellation/shared fault");result={{"interruption",interruption},{"shared_control_faulted",true},{"actual_pending_commands_cancelled",1}};return;}
  if(interruption==3||interruption==4){const auto checkpoint=memory.checkpoint();rejected([&]{SourceRuntimeSoundEpOutputResources::CallScope e(ep.get());owner.run_input_component(abi,*abi.floating_point,services,input_observe);});const auto state=owner.diagnostics();const auto cancelled=interruption==3?2u:1u,completed=interruption==3?0u:1u;check(state.faulted&&reset.state().faulted&&state.cancelled_commands==cancelled&&state.completed_commands==completed&&!state.input_page_bound&&checkpoint==memory.checkpoint()&&audit.observed==(interruption==4?1u:0u),"Rejected native PIO permission/mutable borrow published SGE bytes or bypassed audit/shared fault");result={{"interruption",interruption},{"permission_installed_after_source_queue_admission",interruption==3},{"permission_rejected_before_queue_consumption",interruption==3},{"actual_mutation_observer_interrupted",interruption==4},{"record_bytes_unchanged",true},{"shared_control_faulted",true},{"actual_pending_commands_cancelled",cancelled}};return;}
  {SourceRuntimeSoundEpOutputResources::CallScope e(ep.get());check(owner.run_input_component(abi,*abi.floating_point,services,input_observe)==0x38e16d,"PIO bounded input CPU crossed its source frontier");}
  const auto& component=reference.at("input_component");check(instructions==component.at("instructions")&&stores==component.at("stores")&&abi.gp==component.at("returned_gp").get<decltype(abi.gp)>()&&(abi.eflags&0xcc5)==(component.at("returned_eflags").get<unsigned>()&0xcc5)&&free_after_actions==std::vector<unsigned>{28,24}&&unknown==2,"Original/native bounded input PIO component differs");equal(memory,0x2010000,component.at("stack_hex"),"Original bounded input PIO complete stack differs");
  check(abi.xmm==shadow.xmm&&abi.fs_base==shadow.fs_base&&abi.x87_depth==shadow.x87_depth&&abi.x87_status==shadow.x87_status&&abi.active_mmx.has_value()==shadow.active_mmx.has_value(),"Native integer PIO input component changed retained shadow ABI");
  const auto record=tables->bound_record(SourceRuntimeSoundTableLimits::Table::InputScatterGather,0x7ff);check(word(memory,record.source)==word(memory,0x391414)&&word(memory,record.source+4)==0&&owner.diagnostics().input_page_bound&&owner.diagnostics().completed_commands==2,"Native worker did not perform actual retained8-byte input SGE binding");
  if(interruption==5){check(owner.diagnostics().input_page_bound&&owner.diagnostics().completed_commands==2,"Foreign PIO destructor probe lacks actual executed queue/SGE resources");std::set_terminate([]{std::_Exit(77);});std::thread other([resource=std::move(owned)]()mutable{resource.reset();});other.join();throw std::runtime_error("Foreign native PIO destruction bypassed creator guard");}
  check(audit.observed==1,"Real input SGE mutation did not acquire exactly one audited mutable view");
  for(const auto& row:component.at("dma_regions")){auto expected_bytes=unhex(row.at("hex").get<std::string>());const auto base=row.at("source").get<unsigned>();if(admitted_record.source>=base&&std::uint64_t(admitted_record.source)+8<=std::uint64_t(base)+expected_bytes.size()){const auto offset=admitted_record.source-base;const auto physical=word(memory,0x391414);for(unsigned i=0;i<8;++i)expected_bytes[offset+i]=i<4?std::byte(physical>>(8*i)):std::byte{};}check(std::ranges::equal(memory.view(base,expected_bytes.size()),expected_bytes),"Native PIO input binding changed bytes outside its actual8-byte record");}
  if(interruption>=6){
   result=compare_routing(reference.at("routing_component"),memory,owner,reset,abi,interruption);
   check(audit.observed==1&&word(memory,record.source)==word(memory,0x391414)&&word(memory,record.source+4)==0,
         "HRTF route changed the retained input scatter-gather record");
   result["fill"]=fill;
   return;
  }
  for(unsigned i=0;i<8;++i)check(owner.queue_native_input_page(),"Actual native PIO payload queue filled early");check(owner.available_payload_bytes()==0&&!owner.queue_native_input_page()&&owner.diagnostics().queued_commands==8,"Actual native PIO full queue lacked real backpressure");owner.drain();check(owner.available_payload_bytes()==32&&owner.diagnostics().completed_commands==10&&word(memory,record.source)==word(memory,0x391414),"Actual native PIO drain did not execute/restore bounded slots");check(audit.observed==9,"Real queued native SGE writes bypassed mutable-borrow observers");
  const auto captured_control=reset.control_lease();
  unsigned foreign{};std::thread worker([&]{auto guard=[&](auto f){try{f();}catch(const std::exception& e){if(std::string(e.what()).find("owner thread")!=std::string::npos)++foreign;}};guard([&]{owner.available_payload_bytes();});guard([&]{owner.notifier(0);});guard([&]{owner.diagnostics();});guard([&]{owner.queue_native_input_page();});guard([&]{owner.drain();});guard([&]{owner.retire();});SourcePhysicsWorldRuntimeAbi invalid{};invalid.gp[4]=0xffffffff;guard([&]{owner.run_prefix(invalid,{0x27f,0x1f80},{},{});});guard([&]{owner.require_control(memory,reset.control_lease());});});worker.join();check(foreign==8,"Foreign PIO APIs reached mutable source/native state");
  for(unsigned i=0;i<3;++i)check(owner.queue_native_input_page(),"Actual PIO retirement test queue failed");
  {auto repeated=frontier;repeated.gp[4]=0x201a000;repeated.gp[6]=repeated.gp[1];put(memory,repeated.gp[4],0x38ec94);put(memory,repeated.gp[4]+12,0x389389);check(reset.try_call(memory,{0x38ec8f,0x38ec0e,false},repeated,*repeated.floating_point,{}),"Genuine repeated native PIO reset was not owned");const auto checkpoint=memory.checkpoint();rejected([&]{owner.drain();});rejected([&]{owner.notifier(0);});rejected([&]{owner.available_payload_bytes();});check(checkpoint==memory.checkpoint()&&owner.diagnostics().queued_commands==3,"Retired generation PIO executed pending work or lost explicit cancellation receipts");}
  owner.retire();check(owner.diagnostics().retired&&owner.diagnostics().cancelled_commands==3&&!owner.diagnostics().full_configuration_ready,"Native PIO retirement lost pending cancellation");rejected([&]{owner.available_payload_bytes();});
  result={{"fill",fill},{"prefix_instructions",prefix_instructions},{"prefix_stores",prefix_stores},{"prefix_unknown_action_preimages",6},{"retained_xmm_fs_x87_status_and_depth_preserved",true},{"bounded_input_instructions",instructions.size()},{"bounded_input_stores",stores.size()},{"input_unknown_action_preimages",2},{"actual_payload_queue_slots",8},{"actual_payload_capacity_bytes",32},{"actual_completed_commands",10},{"actual_cancelled_commands",3},{"actual_input_sge_bytes",8},{"audited_native_sge_mutable_borrows",audit.observed},{"all16_dma_bytes_compared_after_actual_sge_write",true},{"foreign_bank_rejections",foreign_bank},{"foreign_thread_rejections",foreign},{"duplicate_same_domain_rejections",2},{"tracking_method_admitted",false},{"same_bank_equal_generation_distinct_worker_rejections",distinct_worker},{"distinct_actual_output_rejected",true},{"genuine_repeated_reset_rejects_pending_work",true},{"full_configuration_ready",false}};
 });return result;
}
}
int main(int argc,char** argv){try{const bool foreign_destructor=argc==5&&std::string(argv[1])=="--foreign-destructor-probe";if(foreign_destructor){--argc;++argv;}check(argc==4,"Supply original report, private dir and output report");std::ifstream in(argv[1]);Json reference;in>>reference;check(reference.at("passed")==true&&reference.at("original_xbe_sha256")=="21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd","Wrong PIO reference");std::filesystem::create_directories(argv[2]);const auto config=std::filesystem::path(argv[2])/"menu.cfg";{std::ofstream o(config);o<<"pc_speakers 0\n";}
 auto output=std::make_shared<SdlSoundPlatform>(SdlSoundPlatformConfiguration{SdlSoundPlatformConfiguration::Delivery::DeviceCallback,64,{}});if(foreign_destructor){run_case(reference.at("cases").at(0),output,config,5);throw std::runtime_error("Foreign PIO destructor probe returned normally");}Json cases=Json::array(),failures=Json::array();for(const auto& c:reference.at("cases"))cases.push_back(run_case(c,output,config,0));for(unsigned i:{1u,2u,3u,4u})failures.push_back(run_case(reference.at("cases").at(0),output,config,i));Json report={{"passed",true},{"native_backend",SDL_GetCurrentAudioDriver()},{"actual_output_device",output->device_id()},{"cases",cases},{"failure_cases",failures},{"cold38e8c9_bypassed",false},{"whole38e0ce_returned",false},{"whole38e8c9_returned",false},{"initializer45_complete",false},{"source_pcm_or_dsp_ready",false}};
 if(reference.at("cases").at(0).contains("routing_component")) {
  Json routes=Json::array(),rejected_routes=Json::array();
  for(const auto& row:reference.at("cases"))routes.push_back(run_case(row,output,config,6));
  for(unsigned interruption:{7u,8u,9u})rejected_routes.push_back(run_case(reference.at("cases").at(0),output,config,interruption));
  report["routing_cases"]=std::move(routes);
  report["routing_interruption_cases"]=std::move(rejected_routes);
 }
 std::ofstream(argv[3])<<report.dump(2)<<'\n';std::cout<<report.dump(2)<<'\n';return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
