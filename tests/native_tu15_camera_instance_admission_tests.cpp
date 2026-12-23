#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_camera_instance_admission.hpp"
#include "halo2/native_tu15_camera_instance_admission_value.hpp"
#include "halo2/native_tu15_retained_store_observation.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
using J=nlohmann::json;
struct InstrumentedState:WorldState {
 using WorldState::WorldState;unsigned literal_calls{};
 void instruction_literal(std::uint32_t pc){++literal_calls;WorldState::instruction_literal(pc);}
};
namespace copies {using WorldState=InstrumentedState;
#include "camera_admission_bodies.inc"
}

namespace {
struct Boundary {};
void check(bool ok,const std::string&message){if(!ok)throw std::runtime_error(message);}
std::vector<std::byte>bytes(const std::string&s){std::vector<std::byte>out;for(std::size_t n=0;n<s.size();n+=2)out.push_back(std::byte(std::stoul(s.substr(n,2),nullptr,16)));return out;}
std::string hex(std::span<const std::byte>data){constexpr char digits[]="0123456789abcdef";std::string out;for(auto b:data){const auto value=std::to_integer<unsigned>(b);out+=digits[value>>4];out+=digits[value&15];}return out;}
void clobber_fp(){
    asm volatile("fninit; fld1; fldz; fdivp; fld1;pxor %%mm0,%%mm0;pxor %%mm1,%%mm1;pxor %%mm2,%%mm2;pxor %%mm3,%%mm3;pxor %%mm4,%%mm4;pxor %%mm5,%%mm5;pxor %%mm6,%%mm6;pxor %%mm7,%%mm7":::"memory","st","st(1)","mm0","mm1","mm2","mm3","mm4","mm5","mm6","mm7");
    const std::uint16_t cw=0x0740;asm volatile("fldcw %0"::"m"(cw));_mm_setcsr(0x8065);
}
J packet(const WorldState&s,std::uint32_t pc){
    const auto a=s.save();J live=J::array();
    for(unsigned n=0;n<a.x87_depth;++n)live.push_back(hex(std::span(reinterpret_cast<const std::byte*>(&a.x87[n]),10)));
    J result{{"entry",pc},{"gp",a.gp},{"eflags",a.eflags},{"xmm",a.xmm},{"fp",J::array({a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr})},{"live_x87",live}};if(a.active_mmx){J physical=J::array();unsigned tag{};for(unsigned n=0;n<8;++n){const auto&raw=a.active_mmx->physical[n];physical.push_back(hex(raw));tag|=native_raw_x87_detail::value_tag(raw.data())<<(n*2u);}result["active_mmx"]=J{{"tag_word",tag},{"physical",physical},{"known_mask",a.active_mmx->known_mask}};}return result;
}
struct Memory:SourcePhysicsContactMemory {
    std::map<std::uint32_t,std::vector<std::byte>>banks;
    std::uint32_t pc{};std::function<void()>before_read;mutable J operations=J::array();J writes=J::array();
    int read_fault{-1},write_fault{-1};mutable unsigned read_count{};unsigned write_count{};bool observer_preimages{},hostile_fp{};
    auto at(std::uint32_t address,std::size_t size)const{
        auto i=banks.upper_bound(address);check(i!=banks.begin(),"Missing ray caller bank");--i;
        check(std::uint64_t(address-i->first)+size<=i->second.size(),"Ray caller bank extent");return i;
    }
    void read(std::uint32_t address,std::span<std::byte>out)const override{
        if(before_read)before_read();
        if(int(read_count++)==read_fault){if(hostile_fp)clobber_fp();throw Boundary{};}
        operations.push_back(J{{"kind","read"},{"instruction",pc},{"address",address},{"bytes",out.size()}});
        auto i=at(address,out.size());std::copy_n(i->second.begin()+address-i->first,out.size(),out.begin());
        if(hostile_fp)clobber_fp();
    }
    // This fixture owns committed ordinary banks. The independent CPU oracle
    // records one sixteen-byte vector operand; device adapters retain their
    // separate four-scalar policy and need their own provider proof.
    void read_vector(std::uint32_t address,std::span<std::byte,16>out)const override{read(address,out);}
    void write(std::uint32_t address,std::span<const std::byte>data)override{
        if(int(write_count++)==write_fault){if(hostile_fp)clobber_fp();throw Boundary{};}
        auto i=at(address,data.size());auto&bank=banks.at(i->first);
        writes.push_back(J{{"instruction",pc},{"address",address},{"before",hex(std::span(bank).subspan(address-i->first,data.size()))},{"written",hex(data)}});
        operations.push_back(J{{"kind","write"},{"instruction",pc},{"address",address},{"bytes",data.size()}});
        std::copy(data.begin(),data.end(),bank.begin()+address-i->first);
        if(hostile_fp)clobber_fp();
    }
    J architectural_reads()const{
        J out=J::array();
        for(std::size_t n=0;n<operations.size();++n){
            auto event=operations[n];if(event.at("kind")!="read")continue;
            if(observer_preimages&&n+1<operations.size()){
                const auto&next=operations[n+1];
                if(next.at("kind")=="write"&&event.at("instruction")==next.at("instruction")&&
                   event.at("address")==next.at("address")&&event.at("bytes")==next.at("bytes"))continue;
            }
            event.erase("kind");out.push_back(event);
        }
        return out;
    }
};

// Count parks separately from reads. An ordinary-page read has no provider
// callback. A real hook still needs its own FP protection on that same page.
struct Pages : Memory {
    SourceDirectPageIndex index;
    explicit Pages(const J &row) {
        for (const auto &bank : row.at("banks")) {
            const std::uint32_t base = bank.at("address");
            auto &data = banks[base] = bytes(bank.at("before"));
            check(!(base & 4095u) && !(data.size() & 4095u), "Partial test page");
            for (std::size_t at = 0; at < data.size(); at += 4096) {
                const auto p = base + at;
                auto &block = index.blocks[p >> 22];
                if (!block) block = std::make_unique<SourceDirectPageIndex::Block>();
                (*block)[(p >> 12) & 1023u].bytes = data.data() + at;
            }
        }
        direct_pages_ = &index;
    }
};

template<class Scope> struct CountingIo {
    Scope &scope;
    unsigned &parks;
    template<class Callback> void io(Callback &&callback) {
        ++parks;
        scope.io(std::forward<Callback>(callback));
    }
};

struct HookChecks {
    unsigned ordinary{}, throwing{}, real_hooks{}, empty_parks{}, reads{};
    void verify(const J &row, const SourcePhysicsWorldRuntimeAbi &input, const J &expected) {
        namespace admission = native_camera_instance_admission_detail;
        const bool done = row.at("returned");
        const bool scoped = native_raw_x87_detail::scoped_access_reference();
        const unsigned steps = row.at("calls").size();
        // Prefix rows interrupt just before the original read. Throw at
        // that same PC from the hook, before the provider can be entered.
        for (unsigned method = done ? 0 : 2; method < 3; ++method) {
            Pages memory(row);
            SourcePhysicsWorldRuntimeServices services;
            bool first{}, second{};
            constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
            services.instruction=[](auto){throw std::runtime_error("Unexpected callback");};
            services.instruction_cursor={&memory.pc,&first,&second,sites,std::this_thread::get_id(),
                                         &services.instruction.target_type(),true,true};
            SourcePhysicsContactRecordObserver observer=[](const auto&){throw std::runtime_error("Unexpected store");};
            InstrumentedState state(memory,observer,services,SourcePhysicsContactImage::TitleUpdate15);
            state.load(input);
            unsigned hooks{}, parks{};
            const auto before = [&](auto &s, std::uint32_t pc) {
                check(memory.pc == pc && packet(s,pc) == row.at("calls").at(hooks), "Wrong before-hook state");
                ++hooks;
                clobber_fp();
                if (!done && hooks == steps) throw Boundary{};
            };
            const auto run = [&](auto &scope, auto hook) {
                CountingIo counted{scope,parks};
                admission::Frame frame{state,hook,counted};
                admission::Progress d;
                frame.finish(admission::admit(frame,d));
            };
            const auto with_scope = [&](auto &scope) {
                if (method == 1) run(scope,admission::Noop{});
                else run(scope,before);
            };
            bool stopped{};
            try {
                if (!method) {
                    check(admission::bridge(state),"Ordinary admission declined");
                } else if (state.active_mmx) {
                    native_sse_mmx_detail::Scope scope{state};
                    with_scope(scope);
                } else {
                    native_raw_x87_detail::Scope scope{state};
                    with_scope(scope);
                }
            } catch (const Boundary &) { stopped=true; }
            check(stopped == !done && packet(state,memory.pc) == expected,"Direct admission state or exception");
            check(!state.literal_calls && memory.writes.empty() &&
                  memory.read_count == (scoped ? steps - !done : 0), "Direct admission provider calls");
            if (method) {
                check(hooks == (method == 2 ? steps : 0), "Real hook was lost");
                check(parks == memory.read_count + (method == 2 || scoped ? steps : 0), "Incorrect FP parks");
            }
            if (!method) ++ordinary;
            if (method == 1) empty_parks += parks - memory.read_count;
            real_hooks += hooks;
            reads += memory.read_count;
            throwing += stopped;
        }
    }
};

struct GuardState:WorldState {using Base=physics_world_runtime_detail::WorldState;using Base::Base;bool selected_observation_pcs{true};};
unsigned refusals(bool reference_only){
 unsigned count{};constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u},changed{0x38846eu,0x16b810u,0x33b595u};
 for(unsigned kind=0;kind<(reference_only?1u:24u);++kind){
  Memory memory;unsigned instructions{};bool first{},second{};SourcePhysicsWorldRuntimeServices services;
  services.instruction=[&](auto){++instructions;};auto&cursor=services.instruction_cursor;
  cursor={&memory.pc,&first,&second,sites,std::this_thread::get_id(),&services.instruction.target_type(),true,true};
  SourcePhysicsContactRecordObserver observe;if(kind==14||kind==15)observe=[](const auto&){};
  if(!reference_only&&kind==14)cursor={};
  if(!reference_only&&kind==21)cursor.literal_service_sites=false;
  GuardState state{memory,observe,services,!reference_only&&kind==0?SourcePhysicsContactImage::MapPack11:SourcePhysicsContactImage::TitleUpdate15};SourcePhysicsWorldRuntimeAbi input{};input.floating_point=SourcePhysicsFactoryFloatingPoint{0x37f,0x1f80};state.load(input);
  if(!reference_only){
   if(kind==1){state.active_mmx=SourcePhysicsMmxAlias{};state.fp.count=1;}
   if(kind==2)state.fp.count=9;if(kind==3)state.fp.top=8;
   if(kind==4){const std::uint16_t cw=0x37e;asm volatile("fldcw %0"::"m"(cw));}
   if(kind==5)_mm_setcsr(0x1f00);
   if(kind==6)cursor={};if(kind==7)cursor.position=nullptr;
   if(kind==8)cursor.executor={};if(kind==9)cursor.callback_type=&typeid(int);
   if(kind==10)first=true;if(kind==11)second=true;
   if(kind==12)cursor.service_sites=changed;if(kind==13)cursor.literal_service_sites=false;
   if(kind==15)cursor.callback_type=&typeid(int);
   if(kind==16){const auto original=services.instruction;services.instruction=[original](auto pc){original(pc);};}
   if(kind==17)state.selected_observation_pcs=false;
   if(kind==18)state.fp.status=0x80;if(kind==19)state.fp.status=0x8000;
   if(kind==20)state.instruction_cursor=nullptr;
   
   if(kind==22)cursor.service_sites={};
   if(kind==23)services.instruction={};
  }
  const auto hardware=native_raw_x87_detail::capture();const auto gp=state.gp;const auto flags=state.flags.bits();const auto depth=state.fp.count,top=state.fp.top;const auto status=state.fp.status;std::array<std::byte,128>xmm{};std::memcpy(xmm.data(),state.xmm,128);memory.pc=0xdeadbeefu;
  check(!native_camera_instance_admission_detail::bridge(state),"Unqualified sphere view admitted");check(gp==state.gp&&flags==state.flags.bits()&&depth==state.fp.count&&top==state.fp.top&&status==state.fp.status&&!std::memcmp(xmm.data(),state.xmm,128),"Sphere refusal changed retained state");check(memory.pc==0xdeadbeefu&&memory.operations.empty()&&!instructions&&native_raw_x87_detail::equivalent(hardware,native_raw_x87_detail::capture()),"Sphere refusal changed hardware/protocol");++count;
  asm volatile("fninit":::"memory","st","st(1)","st(2)","st(3)","st(4)","st(5)","st(6)","st(7)");_mm_setcsr(0x1f80);
 }
 return count;
}
}
int main(int argc,char**argv)try{
    if(argc==2&&std::string_view(argv[1])=="--refusals"){std::cout<<J{{"refusals",refusals(false)}}.dump()<<'\n';return 0;}
    if(argc==2&&std::string_view(argv[1])=="--reference-guard"){std::cout<<J{{"reference_refusals",refusals(true)}}.dump()<<'\n';return 0;}
    check(argc==2||argc==3,"Supply physical camera admission fixture");std::ifstream stream(argv[1]);const auto fixture=J::parse(stream);
    check(fixture.at("image_sha256")=="21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd","Wrong admission original");
    const auto sites=fixture.at("io_sites").get<std::set<std::uint32_t>>();unsigned comparisons{},packets{},default_calls{},reference_calls{},reference_callbacks{},reference_literals{},value_checks{};
    const bool forced=std::getenv("HALO2_CAMERA_INSTANCE_REFERENCE_TEST");
    HookChecks hooks;
    const auto guard_checks=refusals(forced);
    for(const auto&row:fixture.at("cases"))for(unsigned route=forced?2u:0u;route<8;++route)for(bool hostile:{false,true}){
        if(forced&&(hostile||row.at("name")!="family14_variant0"&&row.at("name")!="mmx-family14_variant0"))continue;
        const bool production=route!=0;
        const auto phase=row.at("phase").get<std::string>();

        Memory memory;for(const auto&bank:row.at("banks"))memory.banks.emplace(bank.at("address"),bytes(bank.at("before")));
        memory.hostile_fp=hostile;
        if(phase=="before_read")memory.read_fault=row.at("native_fault_ordinal");
        if(phase=="before_write")memory.write_fault=row.at("native_fault_ordinal");
        SourcePhysicsWorldRuntimeServices services;SourcePhysicsContactRecordObserver observer=[](const auto&){throw std::runtime_error("Store-free admission invoked an observer");};
        unsigned admissions{};bool trace{},trace2{};constexpr std::array service_sites{0x38846eu,0x21f590u,0x33b595u};
        if(production){services.instruction=[&](std::uint32_t pc){memory.pc=pc;++admissions;};services.instruction_cursor={&memory.pc,&trace,&trace2,service_sites,std::this_thread::get_id(),&services.instruction.target_type(),true,true};}
        InstrumentedState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};SourcePhysicsWorldRuntimeAbi incoming{};
        incoming.gp=row.at("gp");incoming.eflags=row.at("eflags");incoming.xmm=row.at("xmm");
        incoming.floating_point=SourcePhysicsFactoryFloatingPoint{row.at("before_fp")[0],row.at("before_fp")[2]};
        incoming.x87_status=row.at("before_fp")[1];incoming.x87_depth=row.at("live_x87").size();
        for(unsigned n=0;n<incoming.x87_depth;++n){const auto v=bytes(row.at("live_x87")[n]);std::memcpy(&incoming.x87[n],v.data(),10);}if(row.contains("active_mmx")){SourcePhysicsMmxAlias alias{};alias.known_mask=row.at("active_mmx").at("known_mask");for(unsigned n=0;n<8;++n){const auto v=bytes(row.at("active_mmx").at("physical")[n]);std::memcpy(alias.physical[n].data(),v.data(),10);}incoming.active_mmx=alias;}state.load(incoming);
        J observed=J::array();memory.before_read=[&]{if(sites.contains(memory.pc))observed.push_back(packet(state,memory.pc));};
        auto before=[&](auto&,std::uint32_t pc){memory.pc=pc;if(hostile)clobber_fp();};
        bool interrupted{};
        try{
            switch(route){
            case 0:native_camera_instance_admission_detail::run_private(state,before);break;
            case 1:check(native_camera_instance_admission_detail::bridge(state),"Production admission refused supported input");break;
            case 2:copies::primary_bound::run_16b810(state);break;
            case 3:copies::primary_prepared::run_16b810(state);break;
            case 4:copies::ai_bound::run_16b810(state);break;
            case 5:copies::ai_prepared::run_16b810(state);break;
            case 6:copies::death_bound::run_16b810(state);break;
            case 7:copies::death_prepared::run_16b810(state);break;
            }
        }catch(const Boundary&){interrupted=true;}
        if(forced){check(admissions+state.literal_calls>0,"Reference control skipped retained source");if(route&1u)check(state.literal_calls>0,"Prepared reference skipped literal source");reference_callbacks+=admissions;reference_literals+=state.literal_calls;++reference_calls;}
        else{check(!admissions&&!state.literal_calls,"Native admission evaluated callbacks/literals");if(route>=2)++default_calls;}
        
        check(interrupted==!row.value("returned",false),"Admission return/boundary differs");
        const auto name=row.at("name").get<std::string>();
        check(observed==row.at("calls"),name+": admission complete packets differ actual="+observed.dump()+" expected="+row.at("calls").dump());
        auto expected=J{{"entry",row.at("expected_pc")},{"gp",row.at("boundary_gp")},{"eflags",row.at("boundary_eflags")},{"xmm",row.at("boundary_xmm")},{"fp",row.at("after_fp")},{"live_x87",row.at("boundary_live_x87")}};
        if(row.contains("active_mmx"))expected["active_mmx"]=row.at("boundary_active_mmx");
        auto actual=packet(state,memory.pc);
        check(actual==expected,name+": admission boundary ABI differs actual="+actual.dump()+" expected="+expected.dump());
        check(memory.architectural_reads()==row.at("reads")&&memory.writes==row.at("writes"),name+": admission ordered IO differs");
        for(const auto&bank:row.at("banks"))check(hex(memory.banks.at(bank.at("address")))==bank.at("after").get<std::string>(),name+": admission bank differs");
        ++comparisons;packets+=observed.size();
        if (!forced && route==1 && !hostile) hooks.verify(row,incoming,expected);
        if(route==0&&!hostile&&phase=="normal"&&!row.contains("active_mmx")){
            std::vector<J> value_reads;std::vector<bool> values;
            for(unsigned value_route=0;value_route<2;++value_route){
                Memory plain;for(const auto&bank:row.at("banks"))plain.banks.emplace(bank.at("address"),bytes(bank.at("before")));
                const auto gp=row.at("gp").get<std::array<std::uint32_t,8>>();
                const auto value=value_route?copies::public_shared::native_tu15_admit_camera_query_instance(plain,gp[6],gp[2],row.at("matrix")):copies::public_reference::native_tu15_admit_camera_query_instance(plain,gp[6],gp[2],row.at("matrix"));
                value_reads.push_back(plain.architectural_reads());values.push_back(value);
            }
            check(value_reads[0]==value_reads[1]&&values[0]==values[1]&&values[1]==bool(row.at("boundary_gp")[0].get<unsigned>()&255u),"Public admission DATA regression");++value_checks;
        }
    }
    const auto report=J{{"passed",true},{"comparisons",comparisons},{"complete_pre_io_packets",packets},
        {"guard_checks",guard_checks},{"default_calls",default_calls},{"reference_calls",reference_calls},
        {"reference_callbacks",reference_callbacks},{"reference_literals",reference_literals},
        {"public_value_regressions",value_checks},{"ordinary_returns",hooks.ordinary},
        {"throwing_hooks",hooks.throwing},{"real_hooks",hooks.real_hooks},{"empty_hook_parks",hooks.empty_parks},
        {"ordinary_provider_reads",hooks.reads},{"scope","Native instance admission leaf only"}};
    std::cout<<report.dump()<<'\n';
    if(argc==3){std::ofstream out(argv[2]);out<<report.dump()<<'\n';check(bool(out),"Callback native report write failed");}
    return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
