#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_affine_inverse.hpp"
#include "halo2/native_tu15_affine_inverse_value.hpp"
#include "halo2/native_tu15_camera_projection.hpp"
#include <emmintrin.h>
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
using J=nlohmann::json;
struct InstrumentedState:WorldState {
 using WorldState::WorldState;unsigned literal_calls{};std::function<void(std::uint32_t)>literal_probe;
 bool selected_observation_pcs{true};
 void instruction_literal(std::uint32_t pc){++literal_calls;WorldState::instruction_literal(pc);if(literal_probe)literal_probe(pc);}
};
#ifdef HALO2_AFFINE_INVERSE_SOURCE_COPIES
namespace copies {
#include "inverse_bodies.inc"
}
#endif
#ifdef HALO2_AFFINE_INVERSE_VALUES
namespace inverse_values {
#include "inverse_values.inc"
}
#endif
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
    std::uint32_t pc{};std::function<void()>before_read,before_write;mutable J operations=J::array();J writes=J::array();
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
        if(before_write)before_write();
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
// Drive the callback-free path with the original store addresses. Allocate
// the log before entry so a successful grant only copies bytes. The mixed
// case forces an ordinary provider write to install an observer at word 2
// and remove it at word 8, exercising both sides of the write boundary.
struct GrantedMemory final:Memory {
    struct Slot {
        std::uint32_t address{},site{};
        std::byte* target{};
        std::array<std::byte,4> before{},written{};
    };
    std::array<Slot,14> slots{};
    unsigned count{},granted{};
    bool mixed{};
    void prepare(const J&row){
        for(const auto&bank:row.at("banks"))banks.emplace(bank.at("address"),bytes(bank.at("before")));
        check(row.at("writes").size()==slots.size(),"Unexpected inverse store count");
        unsigned n{};
        for(const auto&event:row.at("writes")){
            auto&slot=slots[n++];slot.address=event.at("address");
            auto base=at(slot.address,4)->first;
            slot.target=banks.at(base).data()+(slot.address-base);
        }
    }
    void record(std::span<const std::byte>data) noexcept {
        auto&slot=slots[count++];
        slot.site=pc;
        std::memcpy(slot.before.data(),slot.target,4);
        std::memcpy(slot.written.data(),data.data(),4);
    }
    bool try_callback_free_write(std::uint32_t address,std::span<const std::byte>data) noexcept override {
        if(count>=slots.size()||data.size()!=4||slots[count].address!=address||(mixed&&count==2))return false;
        record(data);
        std::memcpy(slots[count-1].target,data.data(),4);
        ++granted;
        return true;
    }
    void write(std::uint32_t address,std::span<const std::byte>data) override {
        check(count<slots.size()&&data.size()==4&&slots[count].address==address,"Inverse fallback address/order");
        record(data);
        Memory::write(address,data);
    }
};

unsigned granted_stores(const J&row,const SourcePhysicsWorldRuntimeAbi&incoming,bool legacy,const J&expected,bool mixed){
    GrantedMemory memory;
    memory.mixed=mixed;memory.prepare(row);memory.hostile_fp=true;
    SourcePhysicsWorldRuntimeServices services;
    SourcePhysicsContactRecordObserver observer;
    bool first{},second{};
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    services.instruction=[](std::uint32_t){throw std::runtime_error("Unexpected inverse service");};
    services.instruction_cursor={&memory.pc,&first,&second,sites,std::this_thread::get_id(),&services.instruction.target_type(),true,true};
    unsigned events{};
    if(mixed)memory.before_write=[&]{
        if(memory.count==3)observer=[&](const auto&event){
            const auto&slot=memory.slots[memory.count-1];
            check(memory.count==3+events++&&event.address==slot.address&&event.instruction==slot.site&&
                  hex(event.written)==hex(slot.written)&&(memory.count==3?event.before.empty():hex(event.before)==hex(slot.before)),
                  "Changed inverse observer event");
            clobber_fp();
        };
        if(memory.count==9)observer={};
    };
    InstrumentedState state{memory,observer,services,legacy?SourcePhysicsContactImage::MapPack11:SourcePhysicsContactImage::TitleUpdate15};
    state.load(incoming);
    using namespace native_affine_inverse_detail;
    run_private(state,Noop{},legacy?Observation::canonical:Observation::actual);
    check(events==(mixed?6u:0u)&&memory.count==14,"Changed inverse publication count");
    check(memory.granted==(native_raw_x87_detail::scoped_access_reference()?0u:mixed?7u:14u),"Wrong callback-free inverse count");
    check(packet(state,memory.pc)==expected,"Callback-free inverse ABI differs");
    unsigned n{};
    for(const auto&slot:memory.slots){
        const auto&event=row.at("writes").at(n++);
        check(slot.site==event.at("instruction")&&hex(slot.before)==event.at("before").get<std::string>()&&
              hex(slot.written)==event.at("written").get<std::string>(),
              "Callback-free inverse store differs");
    }
    for(const auto&bank:row.at("banks"))
        check(hex(memory.banks.at(bank.at("address")))==bank.at("after").get<std::string>(),"Callback-free inverse bank differs");
    return memory.granted;
}

unsigned guards(bool legacy){
    using namespace native_affine_inverse_detail;
    unsigned checks{};
    for(unsigned mode=0;mode<3;++mode)for(unsigned mutation=0;mutation<18;++mutation){
        Memory memory;SourcePhysicsWorldRuntimeServices services;SourcePhysicsContactRecordObserver observe;
        bool first{},second{};std::uint32_t cursor=0x12345678u;unsigned callbacks{};
        constexpr std::array good_sites{0x38846eu,0x21f590u,0x33b595u};constexpr std::array wrong_sites{0x38846eu,0x21f590u,0x33b596u};
        services.instruction=[&](std::uint32_t){++callbacks;};
        services.instruction_cursor={&cursor,&first,&second,good_sites,std::this_thread::get_id(),&services.instruction.target_type(),true,true};
        if(mutation==0){services.instruction_cursor={};observe=[](const auto&){};}
        if(mutation==1)observe=[](const auto&){};
        if(mutation==12)services.instruction_cursor.literal_service_sites=false;
        if(mutation==16){services.instruction={};services.instruction_cursor={};}
        InstrumentedState state{memory,observe,services,legacy?SourcePhysicsContactImage::MapPack11:SourcePhysicsContactImage::TitleUpdate15};
        SourcePhysicsWorldRuntimeAbi initial{};initial.floating_point=SourcePhysicsFactoryFloatingPoint{0x37f,0x1f80};state.load(initial);
        const auto observation=static_cast<Observation>(mode);bool refuse=true;
        switch(mutation){
        case 0:break;
        case 1:services.instruction_cursor.observation_only_stores=false;break;
        case 2:services.instruction={};break;
        case 3:services.instruction=[](std::uint32_t){};break;
        case 4:services.instruction_cursor.executor={};break;
        case 5:services.instruction_cursor.position=nullptr;break;
        case 6:services.instruction_cursor.callback_type=nullptr;break;
        case 7:services.instruction_cursor.literal_service_sites=false;break;
        case 8:services.instruction_cursor.service_sites=wrong_sites;break;
        case 9:first=true;break;
        case 10:second=true;break;
        case 11:state.image=static_cast<SourcePhysicsContactImage>(99);break;
        case 12:services.instruction_cursor.literal_service_sites=true;break;
        case 13:state.instruction_cursor=nullptr;break;
        case 14:services.instruction_cursor.service_sites={};break;
        case 15:services.instruction_cursor.callback_type=&typeid(int);break;
        case 16:refuse=false;break;
        case 17:refuse=false;break;
        }
        if(legacy&&mode==0)refuse=true;
        const auto old=packet(state,cursor);
        check(admitted(state,observation)==!refuse,"Affine inverse live-policy guard differs");
        if(refuse){check(!bridge(state,observation),"Rejected affine inverse entered native code");check(packet(state,cursor)==old&&!callbacks&&memory.operations.empty(),"Affine inverse refusal changed state/provider");}
        ++checks;
    }
    return checks;
}
}
int main(int argc,char**argv)try{
    check(argc==2||argc==3,"Supply actual144090 fixture");std::ifstream stream(argv[1]);const auto fixture=J::parse(stream);
    const bool legacy=fixture.value("code_image",std::string("TitleUpdate15"))=="MapPack11";
    check(fixture.at("image_sha256")== (legacy?"aaea4c9c58ac02cf5f9cc97a16d688318c59b652e92301078e2547a2a5ea5377":"21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd"),"Wrong affine inverse original/profile");
    const auto sites=fixture.at("io_sites").get<std::set<std::uint32_t>>();unsigned comparisons{},packets{},observer_events{},public_checks{},default_calls{},reference_calls{},reference_callbacks{},reference_literals{},reference_precommit_packets{};
    const bool forced=native_affine_inverse_detail::reference();const unsigned guard_checks=forced?0:guards(legacy);
    unsigned granted_cases{},granted_words{};
#ifdef HALO2_AFFINE_INVERSE_ANIMATION_PROOF
    constexpr unsigned reference_first_route=0u;
#else
    constexpr unsigned reference_first_route=2u;
#endif
    for(const auto&row:fixture.at("cases"))for(unsigned route=forced?reference_first_route:0u;route<
#ifdef HALO2_AFFINE_INVERSE_SOURCE_COPIES
12
#else
2
#endif
;++route)for(bool observed:{false,true})for(bool hostile:{false,true}){
        if(forced&&(hostile||row.at("phase")!="normal"))continue;
        if(legacy&&route>=2&&route<6)continue;
        const auto phase=row.at("phase").get<std::string>();if(phase!="normal"&&observed!=(phase=="after_observer"))continue;
        const auto normalize_pc=[&](std::uint32_t pc){return !legacy&&pc>=0x142d00u&&pc<=0x142e2au?pc+0x1390u:pc;};
        Memory memory;for(const auto&bank:row.at("banks"))memory.banks.emplace(bank.at("address"),bytes(bank.at("before")));
        memory.hostile_fp=hostile;memory.observer_preimages=observed;
        if(phase=="before_read")memory.read_fault=row.at("native_fault_ordinal");
        if(phase=="before_write")memory.write_fault=row.at("native_fault_ordinal");unsigned event_count{};
        SourcePhysicsWorldRuntimeServices services;SourcePhysicsContactRecordObserver observer;unsigned callbacks{};
        J observed_packets=J::array();InstrumentedState*current{};
        const auto capture=[&](std::uint32_t pc){pc=normalize_pc(pc);if(current&&sites.contains(pc)){auto value=packet(*current,pc);if(observed_packets.empty()||observed_packets.back()!=value)observed_packets.push_back(std::move(value));}};
        bool first{},second{};constexpr std::array service_sites{0x38846eu,0x21f590u,0x33b595u};
        if(route||forced){services.instruction=[&](std::uint32_t pc){memory.pc=normalize_pc(pc);++callbacks;};services.instruction_cursor={&memory.pc,&first,&second,service_sites,std::this_thread::get_id(),&services.instruction.target_type(),true,true};}
        if(observed)observer=[&](const auto&event){++observer_events;if(phase=="after_observer"&&event_count++==row.at("native_fault_ordinal").get<unsigned>()){if(hostile)clobber_fp();throw Boundary{};}if(hostile)clobber_fp();};
        InstrumentedState state{memory,observer,services,legacy?SourcePhysicsContactImage::MapPack11:SourcePhysicsContactImage::TitleUpdate15};SourcePhysicsWorldRuntimeAbi incoming{};
        incoming.gp=row.at("gp");incoming.eflags=row.at("eflags");incoming.xmm=row.at("xmm");incoming.floating_point=SourcePhysicsFactoryFloatingPoint{row.at("before_fp")[0],row.at("before_fp")[2]};incoming.x87_status=row.at("before_fp")[1];incoming.x87_depth=row.at("live_x87").size();
        for(unsigned n=0;n<incoming.x87_depth;++n){const auto value=bytes(row.at("live_x87")[n]);std::memcpy(&incoming.x87[n],value.data(),10);}
        if(row.contains("active_mmx")){SourcePhysicsMmxAlias alias{};alias.known_mask=row.at("active_mmx").at("known_mask");for(unsigned n=0;n<8;++n){const auto value=bytes(row.at("active_mmx").at("physical")[n]);std::memcpy(alias.physical[n].data(),value.data(),10);}incoming.active_mmx=alias;}
        state.load(incoming);state.selected_observation_pcs=route!=8&&route!=9;current=&state;memory.before_read=[&]{memory.pc=normalize_pc(memory.pc);capture(memory.pc);};memory.before_write=[&]{memory.pc=normalize_pc(memory.pc);capture(memory.pc);};
        auto before=[&](auto&s,std::uint32_t pc){memory.pc=pc;if(hostile)clobber_fp();};
        bool interrupted{};try{switch(route){
        case 0:native_affine_inverse_detail::run_private(state,before,legacy?native_affine_inverse_detail::Observation::canonical:native_affine_inverse_detail::Observation::actual);break;
        case 1:native_affine_inverse_detail::run_private(state,native_affine_inverse_detail::Noop{},legacy?native_affine_inverse_detail::Observation::canonical:native_affine_inverse_detail::Observation::actual);break;
#ifdef HALO2_AFFINE_INVERSE_SOURCE_COPIES
        case 2:copies::copy0::bound::run_144090(state);break;
        case 3:copies::copy0::prepared::run_144090(state);break;
        case 4:copies::copy1::bound::run_144090(state);break;
        case 5:copies::copy1::prepared::run_144090(state);break;
        case 6:case 8:copies::copy2::bound::run_142d00(state);break;
        case 7:case 9:copies::copy2::prepared::run_142d00(state);break;
        case 10:copies::copy3::bound::run_142d00(state);break;
        case 11:copies::copy3::prepared::run_142d00(state);break;
#endif
        }}catch(const Boundary&){interrupted=true;}check(interrupted==!row.at("returned").get<bool>(),"Affine inverse completion/fault differs");
        memory.pc=normalize_pc(memory.pc);
        const auto name=row.at("name").get<std::string>()+" route="+std::to_string(route);
        if(forced){check(callbacks+state.literal_calls>0,"Reference affine inverse skipped source");if(route>=3&&(route&1u)&&route!=7&&route!=9)check(state.literal_calls>0,"Prepared reference skipped literals");++reference_calls;reference_callbacks+=callbacks;reference_literals+=state.literal_calls;}
        else{check(!callbacks&&!state.literal_calls,"Native affine inverse evaluated callbacks/literals");if(route>=2)++default_calls;}
        auto expected_packets=row.at("calls");
        if(forced){
            // Historical State::push commits virtual SP before invoking the
            // provider. Actual PUSH and the native owner commit after success.
            // Preserve that known retained-source contract explicitly; this
            // source-control stream is not physical pre-I/O packet parity.
            for(auto&value:expected_packets)if(value.at("entry")== (legacy?0x142d07u:0x144097u)){
                value["gp"][4]=value["gp"][4].get<std::uint32_t>()-4u;++reference_precommit_packets;
            }
        }
        check(observed_packets==expected_packets,name+": affine inverse complete packets differ actual="+observed_packets.dump()+" expected="+expected_packets.dump());
        auto expected=J{{"entry",row.at("expected_pc")},{"gp",row.at("boundary_gp")},{"eflags",row.at("boundary_eflags")},{"xmm",row.at("boundary_xmm")},{"fp",row.at("after_fp")},{"live_x87",row.at("boundary_live_x87")}};if(row.contains("active_mmx"))expected["active_mmx"]=row.at("boundary_active_mmx");
        check(packet(state,memory.pc)==expected,name+": affine inverse final ABI differs actual="+packet(state,memory.pc).dump()+" expected="+expected.dump());
        check(memory.architectural_reads()==row.at("reads")&&memory.writes==row.at("writes"),name+": affine inverse ordered IO differs");
        for(const auto&bank:row.at("banks"))check(hex(memory.banks.at(bank.at("address")))==bank.at("after").get<std::string>(),name+": affine inverse bank differs");
        ++comparisons;packets+=observed_packets.size();
        if(!forced&&route==1&&!observed&&!hostile&&phase=="normal"){
            for(bool mixed:{false,true}){
                granted_words+=granted_stores(row,incoming,legacy,expected,mixed);
                ++granted_cases;
            }
        }

#ifdef HALO2_AFFINE_INVERSE_VALUES
        if(route==0&&phase=="normal"&&!hostile&&!observed&&!row.contains("active_mmx")){
            for(bool collect:{false,true}){
                std::vector<J>reads,writes,events;std::vector<std::map<std::uint32_t,std::vector<std::byte>>>banks;std::vector<unsigned>mxcsr;
                for(bool shared:{false,true}){
                    Memory plain;for(const auto&bank:row.at("banks"))plain.banks.emplace(bank.at("address"),bytes(bank.at("before")));
                    NativeTu15PhysicsFrameFp fp{row.at("before_fp")[0],row.at("before_fp")[1],row.at("before_fp")[2]};
                    const auto gp=row.at("gp").get<std::array<std::uint32_t,8>>();J stores=J::array();SourcePhysicsContactRecordObserver collector;
                    if(collect){plain.observer_preimages=true;collector=[&](const auto&e){stores.push_back(J{{"instruction",e.instruction},{"address",e.address},{"before",hex(e.before)},{"written",hex(e.written)}});};}
                    if(shared){inverse_values::public_shared::SimdEnvironment environment(fp);inverse_values::public_shared::inverse_frame(plain,gp[1],gp[0],collector);}
                    else{inverse_values::public_reference::SimdEnvironment environment(fp);inverse_values::public_reference::inverse_frame(plain,gp[1],gp[0],collector);}
                    reads.push_back(plain.architectural_reads());writes.push_back(plain.writes);banks.push_back(plain.banks);mxcsr.push_back(fp.mxcsr);events.push_back(stores);
                }
                check(reads[0]==reads[1]&&writes[0]==writes[1]&&banks[0]==banks[1]&&mxcsr[0]==mxcsr[1]&&events[0]==events[1],name+": original-public/shared inverse DATA differs");++public_checks;
            }
        }
#endif

    }
    const auto report=J{{"passed",true},{"comparisons",comparisons},{"complete_pre_io_packets",packets},{"physical_pre_io_packet_parity",!forced},{"retained_source_push_precommit_packets",reference_precommit_packets},{"observer_events",observer_events},{"public_value_regressions",public_checks},{"guard_checks",guard_checks},{"grant_cases",granted_cases},{"granted_words",granted_words},{"default_calls",default_calls},{"reference_calls",reference_calls},{"reference_callbacks",reference_callbacks},{"reference_literals",reference_literals}};
    std::cout<<report.dump()<<'\n';if(argc==3){std::ofstream out(argv[2]);out<<report.dump()<<'\n';check(bool(out),"Affine inverse report failed");}return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
