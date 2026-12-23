#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "rendering/effects/native_tu15_lens_frame_draw.hpp"
#include <iostream>
#include <map>
#include <random>
#include <set>

namespace {
using namespace halo2;
namespace lens=native_lens_frame_draw;
using State=physics_world_runtime_detail::WorldState;
using Registers=native_object_tick_detail::Registers<State>;
using U=std::uint32_t;
constexpr U stack=0x10100800,driver=0x10200000,packet=0x10300000,table=0x10400000,
    definition=table+0x100,reflection=table+0x200,request=table+0x400,clock_at=table+0x500;
struct Interrupt{};
struct Event {
    enum Kind {read,write,call} kind;
    U address,size,value;
    bool operator==(const Event&)const=default;
};
struct Record {
    std::vector<Event> trace;
    std::vector<Registers> calls;
    Registers state;
    bool interrupted{};
};
struct Memory final : SourcePhysicsContactMemory {
    std::map<U,std::array<std::byte,4096>> pages;
    mutable Record record;
    std::size_t fault{};
    U seed{};
    bool borrow{};
    void event(Event e)const {
        record.trace.push_back(e);
        if(fault==record.trace.size())throw Interrupt{};
    }
    void put(U at,U value) {
        auto& p=pages[at>>12];
        if((at&4095)>4092)throw std::runtime_error("Unaligned test region");
        std::memcpy(p.data()+(at&4095),&value,4);
    }
    void real(U at,float v){put(at,std::bit_cast<U>(v));}
    U get(U at)const {
        U value{};
        std::memcpy(&value,pages.at(at>>12).data()+(at&4095),4);
        return value;
    }
    std::optional<std::span<const std::byte>> try_read_view(U at,std::size_t size)const noexcept override {
        const auto it=pages.find(at>>12);
        if(!borrow || it==pages.end() || size>4096-(at&4095))return std::nullopt;
        return std::span<const std::byte>(it->second.data()+(at&4095),size);
    }
    void read(U at,std::span<std::byte> data)const override {
        const auto& p=pages.at(at>>12);
        if((at&4095)+data.size()>4096 || data.size()>4)throw std::runtime_error("Unexpected read");
        U value{};std::memcpy(&value,p.data()+(at&4095),data.size());
        if(!borrow)event({Event::read,at,U(data.size()),value});
        std::memcpy(data.data(),&value,data.size());
    }
    void write(U at,std::span<const std::byte> data)override {
        auto& p=pages.at(at>>12);
        if((at&4095)+data.size()>4096 || data.size()>4)throw std::runtime_error("Unexpected write");
        U value{};std::memcpy(&value,data.data(),data.size());
        event({Event::write,at,U(data.size()),value});
        std::memcpy(p.data()+(at&4095),data.data(),data.size());
    }
    explicit Memory(U value):seed(value) {
        std::mt19937 random(seed);
        for(auto p:{stack,driver,packet,table,0x46a000u,0x4c6000u,0x4ce000u,0x411000u,
                    0x412000u,0x4f0000u,0x4c4000u,0x56e000u,0x532000u,0x51d000u})
            pages[p>>12].fill(std::byte{});
        put(0x411568,driver);put(driver,packet);put(driver+4,packet+(seed&1?0:1024));
        put(0x412728,0x4210);put(0x4117b4,2);put(0x4116c0,0x771162);
        put(0x4ce1e0,(seed>>3)&1);put(0x4ce224,seed%6);
        real(0x46a0d0,1);real(0x46a11c,-1);real(0x46a164,0.0174532925f);
        real(0x46a0cc,.5f);real(0x46a2ec,6.2831853f);real(0x532098,1.0f/255.0f);real(0x46a4d4,1.f/256);
        put(0x51df54,seed%7?clock_at:0);put(clock_at,seed%5);real(clock_at+4,1.f/30);put(clock_at+8,seed+1);
        put(stack,0x12345678);put(stack+4,request);
        real(stack+8,seed%9?.6f:0);real(stack+12,seed%11?.4f:-.5f);
        real(stack+16,.5f);real(stack+20,.7f);put(stack+24,0x80302411);
        put(request,0x8acdef00);put(request+4,seed%4);
        put(0x4f0414,table);put(table+0x18,definition);
        real(0x4c65cc,1);real(0x4c6670,1);real(0x4c6680,1);
        real(definition+0x18,seed%6?0:8);real(definition+0x1c,0);
        real(definition+8,seed%10?0:-1);
        put(definition+0x24,0x223344);put(definition+0x28,(seed>>1)&3);
        put(definition+0x2c,0xfffe);real(definition+0x30,.1f);real(definition+0x34,.9f);
        real(definition+0x38,.72f);
        put(definition+0x40,seed%13?1+seed%3:0);put(definition+0x44,reflection);
        put(definition+0x48,seed&1);put(definition+0x4c,(seed>>4)&1);
        put(definition+0x54,(seed>>5)&1);put(definition+0x5c,(seed>>6)&1);
        for(U n=0;n<3;++n) {
            auto r=reflection+0x30*n;
            put(r,random()&63u);put(r+4,n+1);
            real(r+8,float(n)*.1f);real(r+12,seed%5?float(seed%45):0);
            real(r+0x10,.01f);real(r+0x14,seed%17?.09f:-1.f);
            real(r+0x18,.2f);real(r+0x1c,seed%19?1.25f:-1.f);real(r+0x20,float(int(seed%5)-1)*.5f);
            real(r+0x24,.67f);real(r+0x28,.41f);real(r+0x2c,.73f);
        }
    }
};

// Both owners run the same deterministic children. Record registers before
// changing anything, including the dynamic driver's return address.
void external(State& s,U entry) {
    auto& m=static_cast<Memory&>(s.memory);
    const U seed=m.seed;
    U& sp=s.gp[4];const auto ret=m.get(sp);
    m.record.calls.push_back(Registers::capture(s));
    m.event({Event::call,entry,sp,ret});
    U bytes=0;
    auto scalar=[&](float v){s.xmm[0]=_mm_set_ss(v);};
    switch(entry) {
    case 0x2e3d0: {
        bytes=16;const auto base=sp+20;
        m.put(base+0x30,seed%23?0x92340001u:~0u);
        m.real(base+0x28,seed%27?.85f:0.f);
        m.real(base+0x40,5);m.real(base+0x44,.75f);m.real(base+0x48,-.53f);
        m.real(base+0x4c,-.125f);m.real(base+0x50,.5f);m.real(base+0x54,.73f);
        m.real(base+0x6c,.65f);m.real(base+0x84,2);
        m.real(base+0x88,.4f);m.real(base+0x8c,.6f);m.real(base+0x90,.2f);
        break;
    }
    case 0x20d60:bytes=4;scalar(seed%29?.625f:0.f);break;
    case 0x166a80:bytes=4;m.put(m.get(sp+4),0xcba47329u);break;
    case 0x2f2b0:bytes=4;scalar(seed%5?.02f:0.f);break;
    case 0x13de70:case 0x13e670:bytes=8;scalar(.6f);break;
    case 0x13e960:bytes=4;
        m.real(s.gp[6],.61f);m.real(s.gp[6]+4,.39f);m.real(s.gp[6]+8,.87f);break;
    case 0x47fc0:bytes=4;s.gp[0]=seed%31?0:1;break;
    case 0x3ff5d0:case 0x400470:bytes=4;break;
    case 0x400270:s.gp[0]=m.get(driver);break;
    case 0x134a50:s.gp[0]=0xbade2780u;break;
    case 0x48af0:
        bytes=4;s.gp[0]=seed%37?1:0;
        m.real(m.get(sp+4),1.125f);m.real(m.get(sp+4)+4,1.25f);
        m.real(s.gp[6],.75f);m.real(s.gp[6]+4,.35f);m.real(s.gp[6]+8,.125f);m.real(s.gp[6]+12,1.f);
        break;
    case 0x4054c0:bytes=8;break;
    case 0x404bc0:bytes=4;s.gp[0]=m.get(driver);break;
    case 0x400920:case 0x401020:case 0x1cf30:case 0x40b080:case 0x405560:break;
    default:throw std::runtime_error("Unknown lens child");
    }
    sp+=4+bytes;
}

namespace original {
using namespace halo2::physics_world_runtime_detail;
void dispatch(WorldState& s,U entry,U site,bool tail) {
    if(tail || static_cast<Memory&>(s.memory).get(s.gp[4])!=site+5)
        throw std::runtime_error("Changed driver call boundary");
    external(s,entry);
}
#include "lens_draw_reference.inc"
}

constexpr lens::Trigonometry trig{original::native_single_spill,original::native_fpatan,
                                original::native_fsin,original::native_fcos};
struct Calls {
    template<U entry>
    void operator()(State& s,U site)const {
        if constexpr(entry==0x404bc0)original::dispatch(s,entry,site,false);
        else external(s,entry);
    }
};
Record run(U entry,U seed,bool typed,bool borrow,std::size_t fault) {
    Memory memory(seed);
    memory.borrow=borrow;memory.fault=fault;
    const SourcePhysicsContactRecordObserver observer;
    SourcePhysicsWorldRuntimeServices services;
    State s(memory,observer,services,SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    std::mt19937 rng(seed);
    for(auto& value:abi.gp)value=rng();
    abi.gp[4]=stack;abi.eflags=2u|(rng()&0x8d5u);
    abi.x87_depth=seed%4u;abi.x87_status=rng()&0x7f00u;
    for(auto& value:abi.x87)value=1.L+seed;
    s.load(abi);
    for(auto& v:s.xmm)v=_mm_castsi128_ps(_mm_set1_epi32(int(rng())));
    physics_step_detail::FpScope control({0x27f,0x1f80u|((seed%4)<<13)});
    try {
        if(typed) {
            if(lens::run<0x48090>(s,Calls{},trig))throw std::runtime_error("Missing executor admitted");
            lens::Binding binding(memory);
            services.instruction=[](U){};
            if(lens::run<0x48090>(s,Calls{},trig))throw std::runtime_error("Trace admitted");
            services.instruction={};
            const bool handled=entry==0x48090?lens::run<0x48090>(s,Calls{},trig):lens::run<0x2e9c0>(s,Calls{},trig);
            if(!handled)throw std::runtime_error("Unexpected refusal");
        } else if(entry==0x48090)original::run_48090(s);
        else original::run_2e9c0(s);
    } catch(Interrupt&) {memory.record.interrupted=true;}
    memory.record.state=Registers::capture(s);
    return std::move(memory.record);
}

void compare(U entry,U seed,bool borrow,std::size_t fault,const Record& a) {
    const auto b=run(entry,seed,true,borrow,fault);
    auto fail=[&](const char* cause,const Registers& left,const Registers& right) {
        std::cerr<<cause<<" entry "<<std::hex<<entry<<" seed "<<std::dec<<seed<<" borrow "<<borrow
                 <<" fault "<<fault<<" flags "<<std::hex<<left.flags.bits()<<" / "<<right.flags.bits()
                 <<" mxcsr "<<left.mxcsr<<" / "<<right.mxcsr<<" status "<<left.fp.status<<" / "<<right.fp.status<<'\n';
        for(unsigned n=0;n<8;++n)if(left.gp[n]!=right.gp[n])
            std::cerr<<"r"<<n<<" "<<left.gp[n]<<" / "<<right.gp[n]<<'\n';
        for(unsigned n=0;n<32;++n)if(left.xmm[n]!=right.xmm[n])
            std::cerr<<"lane "<<n<<" "<<left.xmm[n]<<" / "<<right.xmm[n]<<'\n';
        throw std::runtime_error(cause);
    };
    if(a.interrupted!=bool(fault) || a.interrupted!=b.interrupted || a.trace!=b.trace) {
        auto [l,r]=std::mismatch(a.trace.begin(),a.trace.end(),b.trace.begin(),b.trace.end());
        std::cerr<<"event "<<(l-a.trace.begin())<<'\n';
        if(l!=a.trace.end())std::cerr<<"reference "<<l->kind<<" "<<std::hex<<l->address<<" "<<l->value<<'\n';
        if(r!=b.trace.end())std::cerr<<"candidate "<<r->kind<<" "<<std::hex<<r->address<<" "<<r->value<<'\n';
        fail("ordered memory and children",a.state,b.state);
    }
    if(a.calls.size()!=b.calls.size())fail("child count",a.state,b.state);
    for(std::size_t i=0;i<a.calls.size();++i)if(!a.calls[i].same(b.calls[i])) {
        std::cerr<<"child "<<i<<'\n';fail("child state",a.calls[i],b.calls[i]);
    }
    if(!a.state.same(b.state))fail("exit state",a.state,b.state);
}
}

int main() {
    std::set<U> children;
    unsigned successful=0,interruptions=0;
    for(auto entry:{0x48090u,0x2e9c0u})for(U seed=0;seed<640;++seed) {
        for(bool borrow:{false,true}) {
            const auto record=run(entry,seed,false,borrow,0);
            compare(entry,seed,borrow,0,record);++successful;
            for(const auto& e:record.trace)if(e.kind==Event::call)children.insert(e.address);
            if(!borrow && (seed==2 || seed==5 || seed==61 || seed==113))
                for(std::size_t event=1;event<=record.trace.size();++event) {
                    const auto reference=run(entry,seed,false,false,event);
                    compare(entry,seed,false,event,reference);++interruptions;
                }
        }
    }
    if(children.size()!=20)throw std::runtime_error("Expected all direct children and the driver refill");
    std::cout<<successful<<" lens draw comparisons and "<<interruptions<<" interruptions passed\n";
}
