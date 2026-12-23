#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_mopp_ray_scale_frame.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>
#include <set>
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
using J=nlohmann::json;
namespace {
struct Boundary {};
void check(bool ok,const std::string&message){if(!ok)throw std::runtime_error(message);}
std::vector<std::byte>bytes(const std::string&s){std::vector<std::byte>out;for(std::size_t n=0;n<s.size();n+=2)out.push_back(std::byte(std::stoul(s.substr(n,2),nullptr,16)));return out;}
std::string hex(std::span<const std::byte>data){constexpr char digits[]="0123456789abcdef";std::string out;for(auto b:data){const auto value=std::to_integer<unsigned>(b);out+=digits[value>>4];out+=digits[value&15];}return out;}
void clobber_fp(){
    asm volatile("fninit; fld1; fldz; fdivp; fld1":::"memory","st","st(1)");
    const std::uint16_t cw=0x0740;asm volatile("fldcw %0"::"m"(cw));_mm_setcsr(0x8065);
}
J packet(const WorldState&s,std::uint32_t pc){
    const auto a=s.save();J live=J::array();
    for(unsigned n=0;n<a.x87_depth;++n)live.push_back(hex(std::span(reinterpret_cast<const std::byte*>(&a.x87[n]),10)));
    return J{{"entry",pc},{"gp",a.gp},{"eflags",a.eflags},{"xmm",a.xmm},{"fp",J::array({a.floating_point->x87_control_word,a.x87_status,a.floating_point->mxcsr})},{"live_x87",live}};
}
struct Memory:SourcePhysicsContactMemory {
    std::map<std::uint32_t,std::vector<std::byte>>banks;
    std::uint32_t pc{};mutable J operations=J::array();J writes=J::array();
    int read_fault{-1},write_fault{-1};mutable unsigned read_count{};unsigned write_count{};bool observer_preimages{},hostile_fp{};
    auto at(std::uint32_t address,std::size_t size)const{
        auto i=banks.upper_bound(address);check(i!=banks.begin(),"Missing ray caller bank");--i;
        check(std::uint64_t(address-i->first)+size<=i->second.size(),"Ray caller bank extent");return i;
    }
    void read(std::uint32_t address,std::span<std::byte>out)const override{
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

void check_caller_words(){
    struct PagedMemory : Memory {
        SourceDirectPageIndex pages;
        PagedMemory(){
            auto&bytes=banks[0];
            bytes.resize(8192+8);
            for(unsigned n=0;n<bytes.size();++n)bytes[n]=std::byte((n*173u+91u)&255u);
            pages.blocks[0]=std::make_unique<SourceDirectPageIndex::Block>();
            (*pages.blocks[0])[0].bytes=bytes.data();
            (*pages.blocks[0])[1].bytes=bytes.data()+4096;
            direct_pages_=&pages;
        }
    } memory;
    struct WordState { SourcePhysicsContactMemory&memory; } state{memory};
    struct Hook {} hook;
    struct Probe : native_mopp_ray_caller_detail::Frame<WordState,Hook> {
        using Frame::Frame;
        using Frame::word;
    } frame(state,hook);
    auto&bytes=memory.banks.at(0);
    for(unsigned at : {0u,1u,2u,3u,4092u,4093u,4094u,4095u,4096u,8188u,8190u,8191u,8192u}){
        for(unsigned width=1;width<=4;++width){
            std::uint32_t expected=0;
            for(unsigned j=0;j<width;++j)
                expected|=std::to_integer<std::uint32_t>(bytes[at+j])<<(j*8);
            const unsigned before=memory.read_count;
            check(frame.word(at,width)==expected,"Unaligned caller word or zero extension differs");
            const bool delegated=native_raw_x87_detail::scoped_access_reference()||
                at>=8192||width>4096-(at&4095u);
            check(memory.read_count==before+unsigned(delegated),"Word crossed a page without its owner");
            if(delegated)check(memory.operations.back().at("bytes")==width&&
                memory.operations.back().at("address")==at,"Caller read split its operand");
        }
    }
    memory.read_fault=int(memory.read_count);
    bool rejected=false;
    try{(void)frame.word(4095,2);}catch(const Boundary&){rejected=true;}
    check(rejected,"Caller bypassed a rejected crossing read");
}
}
int main(int argc,char**argv)try{
    check_caller_words();
    check(argc==2,"Supply ray caller-frame original fixture");std::ifstream stream(argv[1]);const auto fixture=J::parse(stream);
    check(fixture.at("image_sha256")=="21b207e7efdacaf6124a0822837f8be570766a42505057f7fd2d2ba8f409c4fd","Wrong ray caller original");
    const auto sites=fixture.at("io_sites").get<std::set<std::uint32_t>>();unsigned comparisons{},packets{};
    const bool numerical=fixture.value("scale_programs",false);
    for(const auto&row:fixture.at("cases"))for(bool hostile:{false,true})for(bool observe:{false,true}){
        if(hostile&&!numerical)continue;
        const auto phase=row.value("phase",std::string{});
        if(!phase.empty()&&observe!=(phase=="after_write"))continue;
        Memory memory;for(const auto&bank:row.at("banks"))memory.banks.emplace(bank.at("address"),bytes(bank.at("before")));
        memory.observer_preimages=observe;memory.hostile_fp=hostile;
        if(phase=="before_read")memory.read_fault=row.at("native_fault_ordinal");
        if(phase=="before_write")memory.write_fault=row.at("native_fault_ordinal");
        SourcePhysicsWorldRuntimeServices services;SourcePhysicsContactRecordObserver observer;
        unsigned observed_writes{};
        if(observe)observer=[&](const auto&event){
            const auto&expected=row.at("writes").at(observed_writes);
            check(event.instruction==expected.at("instruction")&&event.address==expected.at("address")&&
                  hex(event.before)==expected.at("before").template get<std::string>()&&
                  hex(event.written)==expected.at("written").template get<std::string>(),"Ray caller observer event differs from physical store");
            const auto ordinal=observed_writes++;
            if(hostile)clobber_fp();
            if(phase=="after_write"&&ordinal==row.at("native_fault_ordinal").get<unsigned>())throw Boundary{};
        };
        WorldState state{memory,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        SourcePhysicsWorldRuntimeAbi incoming{};incoming.gp=row.at("gp");incoming.eflags=row.at("eflags");incoming.xmm=row.at("xmm");
        incoming.floating_point=SourcePhysicsFactoryFloatingPoint{row.at("before_fp")[0],row.at("before_fp")[2]};incoming.x87_status=row.at("before_fp")[1];incoming.x87_depth=row.at("live_x87").size();
        for(unsigned n=0;n<incoming.x87_depth;++n){const auto v=bytes(row.at("live_x87")[n]);std::memcpy(&incoming.x87[n],v.data(),10);}state.load(incoming);
        J observed=J::array();auto before=[&](auto&s,std::uint32_t pc){memory.pc=pc;if(sites.contains(pc))observed.push_back(packet(s,pc));if(hostile)clobber_fp();};
        bool interrupted{},alignment_fault{};std::uint32_t fault_flags{};
        try{
            auto execute=[&](auto&frame){const auto entry=frame.begin();
            check(entry.opcode==row.at("program_opcode")&&entry.valid_program_class,"Caller integer-program entry differs");
            check(entry.cache==row.at("gp")[1]&&entry.program==row.at("source")&&entry.variables==row.at("matrix")&&entry.bounds==row.at("bounds"),"Ray caller typed entry fields differ");
            auto current=entry;auto program=entry.program;bool completed{};
            for(unsigned step=0;step<1000;++step){
                frame.publish_program_class(native_mopp_aabb_abi_detail::source_class(current.opcode));
                if(current.opcode==0u){frame.finish();completed=true;break;}
                if constexpr(requires{frame.scalar(native_mopp_ray_scale_detail::Read::x,native_mopp_ray_scale_detail::Progress{});}){
                    if(current.opcode>=1u&&current.opcode<=4u)native_mopp_ray_scale_detail::scale(frame,program,current.opcode);
                    else check(native_mopp_integer_program_detail::step(frame,program,current.opcode),"Unsupported private integer-program fixture");
                }else check(native_mopp_integer_program_detail::step(frame,program,current.opcode),"Unsupported private integer-program fixture");
                current=frame.next();check(current.program==program&&current.valid_program_class,"Ray integer-program continuation differs");
            }
            check(completed,"Ray integer-program fixture exhausted its bound");
            };
            if(fixture.value("scale_programs",false)){
                native_raw_x87_detail::Scope scope{state};
                native_mopp_ray_caller_detail::ScaleFrame frame{state,before,scope};execute(frame);
            }else{
                native_mopp_ray_caller_detail::IntegerFrame frame{state,before};execute(frame);
            }
        }catch(const Boundary&){interrupted=true;}
        catch(const native_mopp_ray_caller_detail::AlignedLoadFault&fault){
            check(phase=="alignment_fault"&&fault.instruction==row.at("expected_pc")&&fault.address==row.at("alignment_fault_address"),"Unexpected native aligned-load boundary");
            check(fault.execution_eflags==(state.other_flags|state.flags.bits())&&fault.execution_eflags==row.at("execution_eflags_before_fault"),"Ray aligned-load changed execution flags");
            alignment_fault=true;fault_flags=fault.saved_eflags;interrupted=true;
        }
        check(interrupted==!phase.empty(),"Ray caller completion/prefix differs");
        const auto name=row.at("name").get<std::string>();
        check(observed==row.at("calls"),name+": complete pre-I/O packets differ actual="+observed.dump()+" expected="+row.at("calls").dump());
        const auto expected=J{{"entry",row.at("expected_pc")},{"gp",row.at("boundary_gp")},{"eflags",row.at("boundary_eflags")},{"xmm",row.at("boundary_xmm")},{"fp",row.at("after_fp")},{"live_x87",row.value("boundary_live_x87",row.at("live_x87"))}};
        auto actual=packet(state,memory.pc);
        if(alignment_fault)actual["eflags"]=fault_flags;
        for(const auto&key:{"entry","gp","eflags","xmm","fp","live_x87"})
            check(actual.at(key)==expected.at(key),name+": returned "+key+" differs actual="+actual.at(key).dump()+" expected="+expected.at(key).dump());
        check(memory.architectural_reads()==row.at("reads")&&memory.writes==row.at("writes"),name+": architectural I/O differs actual-reads="+memory.architectural_reads().dump()+" expected-reads="+row.at("reads").dump());
        for(const auto&bank:row.at("banks"))check(hex(memory.banks.at(bank.at("address")))==bank.at("after").get<std::string>(),name+": caller bank differs");
        ++comparisons;packets+=observed.size();
    }
    std::cout<<J{{"passed",true},{"comparisons",comparisons},{"complete_pre_io_packets",packets},{"production_binding",false}}.dump()<<'\n';return 0;
}catch(const std::exception&e){std::cerr<<e.what()<<'\n';return 1;}
