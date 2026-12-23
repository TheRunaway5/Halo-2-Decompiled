// Compiled with the qualified vehicle-motion bodies by
// tools/validate_native_vehicle_transforms_tu15.py.
#include "physics/vehicles/physics_vehicle_motion_internal.hpp"
#include "physics/vehicles/native_tu15_motion_integration.hpp"
#include <algorithm>
#include <iostream>
#include <random>
#include <string_view>

namespace {
using namespace halo2;
using namespace physics_vehicle_motion_detail;
using Word=std::uint32_t;
#define ORIGINAL_SSE(NAME,OP) static __m128 original_##NAME(__m128 a,__m128 b) { \
    asm volatile(OP " %1,%0":"+x"(a):"x"(b));return a; }
ORIGINAL_SSE(mul_ss,"mulss")
ORIGINAL_SSE(add_ss,"addss")
ORIGINAL_SSE(sub_ss,"subss")
ORIGINAL_SSE(mul_ps,"mulps")
ORIGINAL_SSE(add_ps,"addps")
#undef ORIGINAL_SSE
void child(MotionState&,Word);
void dispatch(MotionState& s,Word target,Word site,bool tail){
    const bool expected=(target==0xbc200u && (site==0x20963bu || site==0x209192u)) ||
        (site==0x2091d2u && target==0x7654345u) || (site==0x209526u && target==0xb9800u);
    if(!expected || tail)throw std::runtime_error("Unexpected motion dispatch");
    child(s,target);
}
void run_209a50(MotionState& s){child(s,0x20e350u);}
void run_144620(MotionState& s){child(s,0x1459b0u);}
void run_1442f0(MotionState& s){child(s,0x145680u);}
void run_1d4510(MotionState& s){child(s,0x1d8dd0u);}
void run_1d45a0(MotionState& s){child(s,0x1d8e60u);}
void run_bb050(MotionState& s){child(s,0xbc190u);}
void run_30bd0(MotionState& s){child(s,0x30bd0u);}
void run_b9c20(MotionState& s){child(s,0xbad60u);}
void run_1d34b0(MotionState& s){child(s,0x1d7d70u);}
void run_1d3580(MotionState& s){child(s,0x1d7e40u);}
#include "motion_transform_bodies.inc"

constexpr Word base=0x62000000u,left=base+512,right=base+768,output=base+1024,sp=base+1664;
void check(bool passed,const std::string& what){if(!passed)throw std::runtime_error(what);}
struct Stop{};
struct Registers {
    std::array<Word,8> gp;
    std::array<Word,32> xmm;
    Word flags,mxcsr;
    Word depth{},status{},exceptions{};
    std::array<std::array<std::byte,10>,8> extended{};
    bool operator==(const Registers&)const=default;
};
Registers registers(const MotionState& state){
    Registers r{state.gp,{},state.other_flags|state.flags.bits(),_mm_getcsr()};
    std::memcpy(r.xmm.data(),state.xmm,sizeof(r.xmm));
    static_assert(std::numeric_limits<long double>::digits==64);
    r.depth=state.fp.count;
    r.status=state.fp.word();
    r.exceptions=source_x87_exception_flags();
    for(unsigned i=0;i<r.depth;++i)std::memcpy(r.extended[i].data(),&state.fp.lanes[i],10);
    return r;
}
struct Access {
    Registers snapshot;
    Word pc,operation,address,width;
    std::uint64_t value,before;
    bool operator==(const Access&)const=default;
};
struct Memory final:SourcePhysicsContactMemory {
    std::array<std::byte,0x4400> bytes{};
    std::array<std::byte,128> constants{};
    mutable std::vector<Access> log;
    Word pc{},fail=~0u,object_table{},tags{},units{};
    Word clock_address{},limit2{},limit3{},scale2{},scale3{};
    bool contact_ready{};
    MotionState* state{};
    std::byte* at(Word p,std::size_t width){
        if(width==4){
            if(p==0x4ecbd0u)return reinterpret_cast<std::byte*>(&object_table);
            if(p==0x4f0414u)return reinterpret_cast<std::byte*>(&tags);
            if(p==0x52be5cu)return reinterpret_cast<std::byte*>(&units);
            if(p==0x51df54u)return reinterpret_cast<std::byte*>(&clock_address);
            if(p==0x46ab38u)return reinterpret_cast<std::byte*>(&limit2);
            if(p==0x46ab34u)return reinterpret_cast<std::byte*>(&limit3);
            if(p==0x450348u)return reinterpret_cast<std::byte*>(&scale2);
            if(p==0x45034cu)return reinterpret_cast<std::byte*>(&scale3);
        }
        if(std::size_t(p-base)+width<=bytes.size())return bytes.data()+(p-base);
        if(std::size_t(p-0x46a0d0u)+width<=constants.size())return constants.data()+(p-0x46a0d0u);
        throw std::runtime_error("Out-of-range test access "+std::to_string(p));
    }
    static std::uint64_t bits(std::span<const std::byte> data){
        std::uint64_t result{};
        if(data.size()>8)throw std::runtime_error("Unexpected matrix operand size");
        if(!data.empty())std::memcpy(&result,data.data(),data.size());
        return result;
    }
    void event(Word op,Word address,std::span<const std::byte> value,std::span<const std::byte> before={})const {
        log.push_back({registers(*state),pc,op,address,Word(value.size()),bits(value),bits(before)});
        if(log.size()==fail)throw Stop{};
    }
    void read(Word address,std::span<std::byte> dst)const override{
        const auto* src=const_cast<Memory*>(this)->at(address,dst.size());
        event(0,address,{src,dst.size()});std::memcpy(dst.data(),src,dst.size());
    }
    void write(Word address,std::span<const std::byte> value)override{
        auto* dst=at(address,value.size());
        event(1,address,value,{dst,value.size()});std::memcpy(dst,value.data(),value.size());
    }
    void put(Word p,Word v){std::memcpy(at(p,4),&v,4);}
};
struct Totals{
    unsigned calls{},faults{},stores{},events{},refusals{},accepted{},children{};
    unsigned planar{},spatial{},set_bits{},clear_bits{},reverse{};
} totals;

// Real call-site entry states and return words, with the called bodies
// replaced on both sides by the same deterministic ABI effects.
void child(MotionState& s,Word target){
    auto& m=static_cast<Memory&>(s.memory);
    auto& g=s.gp;
    const Word after=Word(Memory::bits({m.at(g[4],4),4}));
    check(after==m.pc+(target==0x7654345u?3u:5u),"contact return PC differs");
    m.event(3,target,{m.at(g[4],4),4});
    if(target==0x20e350u || target==0xbc200u || target==0x7654345u){
        const auto address=[&](unsigned n){return Word(Memory::bits({m.at(g[4]+4*n,4),4}));};
        const auto vector=[&](Word at){
            for(unsigned n=0;n<3;++n)m.put(at+4*n,std::bit_cast<Word>(float(n+1)));
        };
        if(target==0x20e350u){
            vector(address(2));vector(address(3));
        }else if(target==0x7654345u){
            for(unsigned r=0;r<3;++r)vector(address(1)+r*16);
        }else if(m.pc==0x20da92u){
            vector(g[1]);vector(address(1));
        }
    }
    g[4]+=4+(target==0xbad60u || target==0x20e350u?12:
        target==0xbc200u || target==0xbc190u || target==0x7654345u || target==0xb9800u?4:0);
    g[0]=s.flags.logic(target^g[0],4);g[1]^=target*19;g[2]=g[4]^after;
    if(target==0x20e350u)g[0]=m.contact_ready;
    s.xmm[0]=_mm_castsi128_ps(_mm_set1_epi32(int(g[0])));
    m.pc=target;
}

void contact_inputs(Memory& m,unsigned i) {
    constexpr Word root=base+0x800,headers=base+0x900,tags=base+0xc00,object=base+0x1000;
    constexpr Word definition=base+0x1200,settings=definition+0x2ac,units=base+0x1600;
    constexpr Word unit=base+0x1800,rows=base+0x1c00,other=base+0x1e00,extra=base+0x2000;
    constexpr Word chassis=base+0x3000;
    m.object_table=root;m.tags=tags;m.units=units;
    m.put(sp+4,chassis);m.put(sp+8,0xe1870001u);
    m.put(root+0x44,headers);m.put(headers+20,object);
    m.put(object,0x87650002u);m.put(tags+40,definition);
    m.put(object+0xb4,i%16==0?~0u:0x75670002u);
    m.put(units+0x44,unit-320);m.put(unit+0x74,i%16==2?0u:i%16==3?~0u:2u);
    m.put(unit+0x70,base+0x2200);m.put(base+0x2240,base+0x2300);m.put(base+0x233c,base+0x2400);
    m.put(object+0x118,0x01400000u|(i%2==0?20u:0xfff6u));
    m.put(settings,i%16==1?1:0);
    m.put(settings+0x3c,i%4);m.put(settings+0x40,rows);
    m.put(settings+0x44,(i/4)%4);m.put(settings+0x48,other);
    m.put(settings+0x4c,i%3);m.put(settings+0x50,extra);m.put(extra+0x3c,i%2);
    for(unsigned n=0;n<3;++n){
        const auto row=other+n*0x4c;
        m.put(row+4,((n+i)%4)<<4);m.put(row+0x48,i%5?1:~0u);
        m.put(row+0x40,(i%2?1u:0xfffeu)<<16);
    }
    m.put(chassis+8,i%3==0?0x3f800000u:i%3==1?0x7fc00001u:0x40000000u);
}

void integration_inputs(Memory& m,unsigned i){
    constexpr Word root=base+0x800,headers=base+0x900,object=base+0xa00,units=base+0xe00;
    constexpr Word unit=base+0xf00,definition=base+0x1500,chassis=base+0x1800;
    m.object_table=root;m.units=units;m.clock_address=base+0x1200;
    m.put(root+0x44,headers);m.put(headers+20,object);
    m.put(object+0xb4,0x8fea0002u);m.put(units+0x44,unit-320);
    m.put(unit+0x70,base+0x1000);m.put(base+0x1040,base+0x1100);
    m.put(base+0x113c,base+0x1300);m.put(base+0x1300,base+0x1400);
    m.put(base+0x1434,0x7654345u);
    m.put(sp+4,0x81230001u);m.put(sp+8,chassis);
    m.put(sp+12,std::array<Word,6>{0x3f800000u,0xff800000u,0,0x7fc09688u,0x40000000u,1}[i%6]);
    m.put(sp+16,i%2?left:0);m.put(sp+20,i%4==0?right:i%4==1?sp-0xb0u:0);
    m.contact_ready=i%5!=0;
    m.put(chassis+4,definition);
    m.put(definition+0x44,std::array<Word,6>{~0u,0,1,4,18,34}[(i/2)%6]);
    // Mix finite limits that must hit both x87 paths with unconstrained
    // accumulations, signed zeros, denormals and unlike NaN payloads.
    if(i%7)m.put(m.clock_address+4,0x3d088889u);
    if(i%8)m.put(chassis+0x6c,0x40800000u);
    if(i%3==1)for(unsigned n=0;n<3;++n){
        m.put(left+n*4,0x3f000000u);m.put(right+n*4,0x3fc00000u);
    }
    m.limit2=(i/3)%2?0x7f800000u:0x3f800000u;
    m.limit3=(i/4)%2?0x7f800000u:0x40000000u;
    m.scale2=0x3f000000u;m.scale3=0x3fc00000u;
    m.put(0x46a0e8u,0);
    m.fail=i%4?~0u:1+(i/4)%380;
}

template<Word Entry,std::size_t N,class Reference>
void exercise(const Word (&sites)[N],Reference original,unsigned cases,bool forced){
    constexpr bool contact=Entry==0x2095a0u;
    constexpr bool integration=Entry==0x2090a0u;
    constexpr Word delta=(contact || integration)?0x4900u:0x1390u;
    std::mt19937 generator(Entry);
    using Remap=PhysicsInstructionRemapTu15;
    constexpr std::array special{0u,0x80000000u,0xffffffffu,1u,0x7fffffffu,0x7fc00011u,0xffc0a012u,
        0x7f800001u,0xff800000u,0x7f800000u,0x3f800000u,0x7f7fffffu};
    constexpr std::array services_at{0x38846eu,0x21f590u,0x33b595u};
    for(unsigned i=0;i<cases;++i){
        std::array<Remap::Binding,N> table{};
        for(unsigned k=0;k<N;++k)table[k]={sites[k],sites[k]+delta};
        Memory input;
        for(unsigned j=0;j<(contact || integration?input.bytes.size():2048u);j+=4)
            input.put(base+j,i%3?generator():special[generator()%special.size()]);
        input.put(0x46a0ecu,i%4?0x358637bdu:generator());
        input.put(0x46a11cu,i%4?0x40000000u:generator());
        input.put(0x46a0d0u,i%4?0x3f800000u:generator());
        const Word alignment=i%4;
        const Word a=alignment+left,b=alignment+right;
        const Word out=std::array<Word,8>{output+alignment,a,b,a+4,sp-8,sp+4,b-4,output+1}[i%8];
        const Word second=i%11?b:a;
        input.put(sp+4,out);
        input.fail=i%192+1;
        if(i>=192 && i%5)input.fail=~0u;
        if constexpr(contact){
            contact_inputs(input,i);
            input.fail=i%3==0?1u+(generator()%1200u):~0u;
        }
        SourcePhysicsWorldRuntimeAbi initial{};
        if constexpr(integration){
            integration_inputs(input,i);
            initial.x87_depth=i%7;
            initial.x87_status=std::uint16_t(generator()&0x7f3f);
            for(unsigned n=0;n<initial.x87_depth;++n)initial.x87[n]=n+0.125L;
        }
        for(auto& r:initial.gp)r=generator();
        initial.gp[0]=out;initial.gp[1]=a;initial.gp[2]=second;initial.gp[4]=sp;
        initial.eflags=(generator()&0xcd5u)|2u;
        for(auto& lane:initial.xmm)for(auto& v:lane)v=generator();
        const auto mxcsr=0x1f80u|(generator()&0xe07fu);
        constexpr std::array<std::uint16_t,6> controls{0x37f,0x27f,0x07f,0x77f,0xb7f,0xf7f};
        initial.floating_point=SourcePhysicsFactoryFloatingPoint{controls[(i/7)%controls.size()],Word(mxcsr)};
        const auto label=std::to_string(Entry)+" case "+std::to_string(i);
        const auto run=[&](Memory& memory,bool native){
            unsigned callbacks{};
            bool trace{},trace2{};
            SourcePhysicsWorldRuntimeServices live;
            live.instruction=[&](Word pc){memory.pc=pc;++callbacks;};
            live.instruction_cursor={&memory.pc,&trace,&trace2,services_at,std::this_thread::get_id(),
                &live.instruction.target_type(),true,true};
            auto services=live;
            services.instruction=Remap{&live,table};
            SourcePhysicsContactRecordObserver observe;
            if(i%3!=1)observe=[&](const auto& event){
                check(event.instruction+delta==memory.pc,label+" wrong observer PC");
                memory.event(2,event.address,event.written,event.before);
            };
            MotionState s{memory,observe,services,SourcePhysicsContactImage::TitleUpdate15};
            s.load(initial);memory.state=&s;
            _mm_setcsr(mxcsr);
            const auto start=registers(s);
            const auto execute=[&]{
                if constexpr(contact){
                    // Only a live World can seal its services. Prove refusal
                    // of unsealed nested execution and test the exact frame
                    // with synthetic, controlled callees separately.
                    check(!native_motion_transforms::contact_setup(s,sites,contact_route),
                        "unsealed contact owner reached a child");
                    auto* cursor=native_motion_transforms::qualify<delta>(s,sites);
                    if(!cursor)return false;
                    native_motion_transforms::ContactSetup<MotionState,decltype(contact_route)>
                        frame{{s,cursor},contact_route};
                    frame.run();return true;
                }else if constexpr(integration){
                    check(!native_motion_transforms::integrate_motion(s,sites,integration_route),
                        "unsealed motion owner reached a child");
                    auto* cursor=native_motion_transforms::qualify<delta>(s,sites);
                    if(!cursor)return false;
                    native_motion_transforms::MotionIntegration<MotionState,decltype(integration_route)>
                        frame{{s,cursor},integration_route};
                    frame.run();return true;
                }else return native_motion_transforms::run<Entry>(s,sites);
            };
            const auto refuse=[&]{
                check(!execute(),label+" invalid admission");
                check(memory.log.empty() && !callbacks && !memory.pc && registers(s)==start,
                    label+" side effect before refusal");
                ++totals.refusals;
            };
            if(native) {
                if(forced)refuse();
                else {
                    table[i%N].value^=1;refuse();table[i%N].value^=1;
                    trace=i%2;trace2=!trace;refuse();trace=trace2=false;
                    live.instruction_cursor.executor={};refuse();live.instruction_cursor.executor=std::this_thread::get_id();
                    if(observe){
                        live.instruction_cursor.observation_only_stores=false;refuse();
                        live.instruction_cursor.observation_only_stores=true;
                    }
                }
            }
            bool stopped=false;
            try{
                if(native && !forced){
                    check(execute(),label+" native motion refused");
                    ++totals.accepted;
                }else original(s);
            }catch(const Stop&){stopped=true;}
            check((native && !forced)==(callbacks==0),label+" incorrect instruction delivery");
            return std::pair{registers(s),stopped};
        };
        Memory ref=input,actual=input;
        const auto previous=_mm_getcsr();
        const auto expected=run(ref,false),result=run(actual,true);
        _mm_setcsr(previous);
        if(ref.log!=actual.log){
            auto [x,y]=std::mismatch(ref.log.begin(),ref.log.end(),actual.log.begin(),actual.log.end());
            const auto mismatch=[&]{
                if(x==ref.log.end()||y==actual.log.end())return "count";
                if(x->pc!=y->pc)return "cursor";
                if(x->address!=y->address||x->operation!=y->operation)return "address";
                if(x->snapshot.gp!=y->snapshot.gp)return "gp";
                if(x->snapshot.flags!=y->snapshot.flags)return "flags";
                if(x->snapshot.xmm!=y->snapshot.xmm)return "xmm";
                if(x->snapshot.mxcsr!=y->snapshot.mxcsr)return "mxcsr";
                if(x->snapshot!=y->snapshot)return "x87";
                return "data";
            };
            throw std::runtime_error(label+" event "+std::to_string(x-ref.log.begin())+" "+mismatch());
        }
        check(result==expected && ref.pc==actual.pc && ref.bytes==actual.bytes && ref.constants==actual.constants,
            label+" exit state, bank or failure differs");
        ++totals.calls;totals.events+=ref.log.size();totals.faults+=expected.second;
        for(const auto& event:ref.log){
            if(event.operation==1)++totals.stores;
            if(event.operation==3)++totals.children;
            if constexpr(integration)if(event.operation==1){
                totals.planar+=event.pc==0x20941fu+delta;
                totals.spatial+=event.pc==0x2094a8u+delta;
                totals.clear_bits+=event.pc==0x209561u+delta;
                totals.set_bits+=event.pc==0x209571u+delta;
                totals.reverse+=event.pc==0x209260u+delta && (initial.eflags&0x400u);
            }
        }
    }
}
}
int main(int argc,char** argv)try{
    if(argc!=3)throw std::runtime_error("Expected case count and mode");
    const auto count=unsigned(std::stoul(argv[1]));
    const bool forced=std::string_view(argv[2])=="reference";
    exercise<0x143580u>(motion_143580,run_143580,count,forced);
    exercise<0x1441d0u>(motion_1441d0,run_1441d0,count,forced);
    exercise<0x144620u>(motion_144620,original_144620,count,forced);
    exercise<0x2090a0u>(motion_2090a0,run_2090a0,count,forced);
    exercise<0x2095a0u>(motion_2095a0,run_2095a0,count,forced);
    check(totals.planar && totals.spatial && totals.set_bits && totals.clear_bits && totals.reverse,
          "Vehicle integration did not cover both x87 limits, bit updates and reverse transfers");
    std::printf("{\"calls\":%u,\"events\":%u,\"stores\":%u,\"faults\":%u,\"refusals\":%u,\"completed_native\":%u,"
                "\"children\":%u,\"planar\":%u,\"spatial\":%u,\"set_bits\":%u,\"clear_bits\":%u,\"reverse\":%u}\n",
        totals.calls,totals.events,totals.stores,totals.faults,totals.refusals,totals.accepted,totals.children,
        totals.planar,totals.spatial,totals.set_bits,totals.clear_bits,totals.reverse);
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
