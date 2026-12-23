#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_platform_carry.hpp"
#include "physics/runtime/native_tu15_platform_support_kernel.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
namespace support=native_platform_support;
namespace carry=native_platform_carry_detail;
using State=physics_world_runtime_detail::WorldState;
using Registers=native_object_tick_detail::Registers<State>;
using Word=std::uint32_t;
using Vec=std::array<float,3>;
constexpr Word character=0x20210000u,definition=character+0x200,groups=character+0x300,
               ground=character+0x700,contacts=character+0x900,objects=character+0xc00,
               top=0x600ef000u;
enum class Policy {normal,trace,observer,unmapped,alias,short_stack,activate,fail};
struct Call {
    Word site;
    Registers args;
};
struct Result {
    Registers regs;
    std::array<Word,8> gp;
    Word flags{},cursor{};
    std::uint64_t writes{};
    std::vector<Call> calls;
    std::vector<Word> trace;
    SourceRuntimeMemory::Checkpoint storage;
    std::string error;
    bool answer{},external{};
};
struct Fixture {
    Result result;
    Policy policy{};
    Word seed{},event{};
    bool tracing{};
};
thread_local Fixture* active;
void service(State& s,Word target,Word site) {
    auto& f=*active;
    auto& g=s.gp;
    f.result.calls.push_back({site,Registers::capture(s)});
    if (f.policy==Policy::fail && f.event==site) throw std::runtime_error("child interrupted");
    if (f.policy==Policy::activate && f.event==site) f.tracing=true;
    if (s.pop()!=site+5) throw std::runtime_error("wrong return address");
    if (target==0x1d8b90u) {
        for (Word i=0;i<13;++i)
            physics_step_detail::w(s.memory,s.observe,site,g[6]+4*i,4,Word(1000+f.seed+i));
        if (f.seed&128u)
            physics_step_detail::w(s.memory,s.observe,site,g[3]+0x46u,1,0x92u);
    } else if (target==0xf8360u) {
        const bool force_transform=f.policy==Policy::activate || f.policy==Policy::fail;
        s.xmm[0]=_mm_set_ss(force_transform || f.seed%11==3 ? 0.25f :
                             f.seed%13==8 ? std::bit_cast<float>(0x7fc00018u) : 1.f);
    } else if (target==0x145560u) {
        const auto dst=s.pop();
        for (Word i=0;i<13;++i)
            physics_step_detail::w(s.memory,s.observe,site,dst+4*i,4,Word(2000+f.seed+i));
    } else if (target==0x1d8cd0u) {
        s.pop();
        for (Word i=0;i<3;++i)
            physics_step_detail::w(s.memory,s.observe,site,g[6]+4*i,4,Word(3000+f.seed+i));
    } else if (target!=0x144090u) throw std::runtime_error("unknown platform service");
    s.flags.logic(site,4);
    g[0]=site;g[1]=site^0x1073;g[2]=site^f.seed;
}
namespace reference {
using namespace halo2::physics_world_runtime_detail;
void dispatch(WorldState& s,Word target,Word site,bool) {service(s,target,site);}
void run_145560(WorldState& s) {service(s,0x145560u,0x1fa47du);}
void run_1d8cd0(WorldState& s) {service(s,0x1d8cd0u,0x1fa494u);}
#include "support_reference.inc"
}
constexpr support::Actions<State> services{
    [](State& s){service(s,0x1d8b90,0x1fa40c);},
    [](State& s){service(s,0xf8360,0x1fa44c);},
    [](State& s,Word site){service(s,0x144090,site);},
    reference::run_145560,reference::run_1d8cd0};

Result run(Word seed,bool native,Policy policy,Word event) {
    Fixture current{{},policy,seed,event,policy==Policy::trace};
    active=&current;
    auto& result=current.result;
    std::mt19937 rng(seed);
    SourceRuntimeMemory bank;
    auto mount=[&](Word at,Word size) {
        bank.mount(at,std::vector<std::byte>(size,std::byte{0xae}),SourceRuntimeMemory::Access::ReadWrite,"support");
    };
    auto put=[&](Word at,const auto& value){bank.write(at,std::as_bytes(std::span(&value,1)));};
    mount(top-1024,2048);
    mount(character,0x1000);
    for (Word p:{0x52be5cu,0x44aac8u,0x4502c4u,0x48b874u,0x4ecbd0u}) mount(p,4);
    mount(0x46a0d0,0x500);
    put(top+0x74,character);
    put(character+8,definition);put(character+0x14,seed&4u);put(character+0x18,0x81230001u);
    put(character+0x54,seed%9==3 ? ~0u : 0x81230002u);
    put(character+0x8c,Vec{0,0,1});put(character+0xe8,Vec{1,2,3});
    put(definition+12,seed&2 ? 0.1f : 1.f);
    put(0x52be5c,groups-0x50);put(groups-12,groups);
    put(0x4ecbd0,objects-0x50);put(objects-12,objects);
    put(objects+3,std::uint8_t(seed%5==2 ? 3u : 1u));
    put(0x44aac8,-1.f);put(0x46a180,0.2f);put(0x4502c4,-0.3f);
    put(0x46a178,0.12f);put(0x46a16c,0.05f);put(0x48b874,0.13f);
    put(0x46a510,0.6f);put(0x46a0d0,1.f);
    const bool targeted=policy==Policy::activate || policy==Policy::fail;
    const Word count=targeted || policy==Policy::alias || policy==Policy::unmapped ? 1 :
                     seed%17==2 ? ~0u : seed%9;
    put(groups+0xa0+0x88,policy==Policy::alias ? top-164 : policy==Policy::unmapped ? 0xfffffff8u : contacts);
    put(groups+0xa0+0x8c,count);
    const auto scalar=[&] {return float(int(rng()%4097)-2048)/4096;};
    for (Word i=0;i<8;++i) {
        const Word row=contacts+i*0x48;
        const bool exact=targeted || (seed+i)%4==0;
        put(row+0x14,!targeted && (seed+i)%7==0 ? ~0u : 0x81230002u);
        put(row+0x18,!targeted && (seed+i)%6==3 ? ~0u : 0x89800000u);
        put(row+0x46,std::uint8_t(rng()));
        auto point=exact ? Vec{1,2,3} : Vec{1+scalar(),2+scalar(),3+2*scalar()};
        if (!targeted && seed%29==4) point[0]=std::bit_cast<float>(0x7f800016u);
        if (!targeted && seed%31==5) point[2]=std::bit_cast<float>(0x7fc00055u);
        if (!targeted && seed%37==6) point[0]=std::bit_cast<float>(0x80000001u);
        put(row+0x1c,point);
        put(row+0x28,exact ? Vec{0,0,1} : Vec{scalar(),scalar(),0.8f+scalar()});
        put(row+0x34,exact ? 0.f : scalar());
    }
    SourcePhysicsWorldRuntimeServices runtime;
    runtime.instruction=[&](Word pc){
        result.cursor=pc;
        if (current.tracing) result.trace.push_back(pc);
    };
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    runtime.instruction_cursor={&result.cursor,&current.tracing,nullptr,sites,std::this_thread::get_id(),
        &runtime.instruction.target_type(),true};
    SourcePhysicsContactRecordObserver observer;
    State state(bank,observer,runtime,SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto& v:abi.gp) v=rng();
    abi.gp[4]=top;abi.gp[0]=ground;
    abi.eflags=(rng()&0x8d5u)|2u|(seed&512u ? 1024u : 0u);
    abi.x87_depth=seed%4;abi.x87_status=Word(rng()&0x7f00u);
    for (auto& v:abi.x87) v=scalar();
    state.load(abi);
    for (auto& reg:state.xmm) reg=_mm_castsi128_ps(_mm_set1_epi32(int(rng())));
    const auto previous=_mm_getcsr();
    _mm_setcsr(0x1f80u|((seed%4)<<13)|(seed&16 ? 0x8040u : 0u));
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    const native_frame_tick::Owner owner{bank,serial,&policy,result.cursor,
        top-(policy==Policy::short_stack ? 96u : 1024u),top+256};
    if (policy==Policy::observer) source_runtime_register_write_observer(bank,&result,
        [&](Word at,std::size_t){result.trace.push_back(at);});
    auto child=[&](State& s,Word pc) {
        if (pc!=0x1fa1a0u) throw std::runtime_error("wrong support target");
        result.external=true;
        reference::run_1fa1a0(s);
    };
    std::optional<support::Batch<State>> batch;
    if (native) batch.emplace(owner,services);
    carry::Adapter<State,decltype(child)> frame(state,&result.cursor,nullptr,child);
    frame.load();
    carry::Kept kept{};
    try {
        if (!frame.try_carried(kept,result.answer)) {
            frame.transform_arguments();
            carry::Memory<decltype(frame)> memory{frame};
            memory.load32(carry::Access::transform_character,frame.local(carry::logic::local::character));
            result.answer=frame.carried(kept);
        }
        result.gp=frame.gp;
        result.flags=frame.flags.bits();
    } catch(const std::exception& e) {result.error=e.what();}
    result.regs=Registers::capture(state);result.writes=serial.load();
    _mm_setcsr(previous);
    if (policy==Policy::observer) source_runtime_unregister_write_observer(bank,&result);
    result.storage=bank.checkpoint();
    active=nullptr;
    return std::move(result);
}

unsigned carried{},selected{},empty{},compared{},interrupted{};
void compare(Word seed,Policy policy,Word event=0) {
    const auto a=run(seed,false,policy,event),b=run(seed,true,policy,event);
    auto check=[&](bool ok,const char* field) {
        if (ok) return;
        std::cerr<<field<<" seed="<<seed<<" policy="<<int(policy)<<" event="<<std::hex<<event
                 <<" cursor="<<a.cursor<<'/'<<b.cursor<<" flags="<<a.regs.flags.bits()<<'/'<<b.regs.flags.bits()
                 <<" mxcsr="<<a.regs.mxcsr<<'/'<<b.regs.mxcsr<<" fp="<<a.regs.fp.status<<'/'<<b.regs.fp.status
                 <<" writes="<<std::dec<<a.writes<<'/'<<b.writes<<" error="<<a.error<<'/'<<b.error<<'\n';
        for (unsigned i=0;i<8;++i) if (a.regs.gp[i]!=b.regs.gp[i])
            std::cerr<<std::hex<<"r"<<i<<' '<<a.regs.gp[i]<<'/'<<b.regs.gp[i]<<'\n';
        for (unsigned i=0;i<32;++i) if (a.regs.xmm[i]!=b.regs.xmm[i])
            std::cerr<<std::hex<<"x"<<i<<' '<<a.regs.xmm[i]<<'/'<<b.regs.xmm[i]<<'\n';
        throw std::runtime_error(field);
    };
    const bool admitted=policy==Policy::normal || policy==Policy::fail || policy==Policy::activate;
    check(a.external && b.external==!admitted,"admission");
    check(a.error==b.error && (!a.error.empty()==(policy==Policy::fail || policy==Policy::unmapped)),"fault");
    check(a.calls.size()==b.calls.size(),"call count");
    for (std::size_t i=0;i<a.calls.size();++i) {
        check(a.calls[i].site==b.calls[i].site,"service");
        check(a.calls[i].args.same(b.calls[i].args),"child registers");
    }
    check(a.regs.same(b.regs) && a.gp==b.gp && a.flags==b.flags && a.answer==b.answer,"return");
    check(a.cursor==b.cursor && a.trace==b.trace && a.writes==b.writes,"events");
    check(a.storage==b.storage,"memory");
    if (policy==Policy::activate) check(!a.trace.empty(),"missed handoff");
    ++compared;
    if (policy==Policy::normal) {
        carried+=a.answer;selected+=!a.calls.empty();empty+=a.cursor==0x1fa500;
    } else interrupted+=!a.error.empty();
}
} // namespace

int main() {
    for (Word seed=0;seed<4096;++seed) compare(seed,Policy::normal);
    for (auto policy:{Policy::trace,Policy::observer,Policy::unmapped,Policy::alias,Policy::short_stack})
        for (Word seed=0;seed<32;++seed) compare(seed,policy);
    for (auto event:{0x1fa40cu,0x1fa44cu,0x1fa469u,0x1fa47du,0x1fa494u,0x1fa49fu}) {
        compare(0,Policy::activate,event);
        compare(0,Policy::fail,event);
    }
    if (!carried || selected<=carried || !empty || !interrupted)
        throw std::runtime_error("missing platform support cases");
    std::cout<<compared<<" comparisons, "<<empty<<" empty, "<<selected<<" selected, "
             <<carried<<" carried, "<<interrupted<<" interrupted\n";
}
