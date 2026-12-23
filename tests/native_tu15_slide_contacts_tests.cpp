#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_character_surface_slide.hpp"
#include "physics/runtime/native_tu15_slide_contacts_kernel.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
namespace calls=native_character_surface_slide_detail;
namespace contacts=native_slide_contacts;
using State=physics_world_runtime_detail::WorldState;
using Registers=native_object_tick_detail::Registers<State>;
using Site=contacts::Site;
using U=std::uint32_t;
namespace reference {
using namespace halo2::physics_world_runtime_detail;
// Exercise the instructions inside the authenticated normalization body.
enum class NativeTu15NormalizeProfile {Tu15Literal};
bool native_tu15_normalize_vector_try(WorldState&,NativeTu15NormalizeProfile) {return false;}
#include "slide_reference.inc"
}
constexpr U phys=0x1010000,velocity=phys+0x100,definition=phys+0x200,
    globals=phys+0x300,rows=phys+0x400,planes=phys+0x900,clock_at=phys+0xb00,up=phys+0xb10,
    top=0x6fff1000,output=top+0x48;
enum class Policy {ordinary,observer,trace,alias,short_stack,invalid,stale};
struct Result {
    Registers state;
    std::array<U,8> gp;
    U flags,cursor{};
    std::uint64_t writes{};
    std::string error;
    SourceRuntimeMemory::Checkpoint storage;
    bool accepted{},external{};
    std::vector<std::pair<U,std::size_t>> observed;
};
Result run(Site site,U seed,bool enabled,Policy policy) {
    Result result;
    std::mt19937 rng(seed);
    SourceRuntimeMemory bank;
    auto mount=[&](U start,U n) {
        bank.mount(start,std::vector<std::byte>(n,std::byte{0xac}),
            SourceRuntimeMemory::Access::ReadWrite,"contact");
    };
    auto put=[&](U at,const auto& value){bank.write(at,std::as_bytes(std::span(&value,1)));};
    mount(top-256,512);mount(phys,0xc00);
    mount(0x46a0d0,0x20);mount(0x46a16c,0x18);mount(0x4502c4,8);
    for(auto at:{0x46a718,0x474d10,0x48b874,0x51df54,0x52be5c})mount(at,4);
    put(0x46a718,-0.8f);put(0x474d10,up);put(0x48b874,0.125f);put(0x51df54,clock_at);put(0x52be5c,globals);
    put(0x46a0d0,1.f);put(0x46a0ec,1.0e-5f);put(0x46a16c,0.125f);put(0x46a178,0.25f);
    put(0x46a180,0.25f);put(0x4502c4,-0.5f);put(0x4502c8,-0.25f);
    put(up,std::array{0.f,0.f,1.f});put(clock_at+4,1.f/30.f);
    const U flags=rng(),radius=std::bit_cast<U>(seed&4?0.5f:0.125f);
    put(phys,definition);put(phys+0x18,flags);put(definition+12,radius);
    put(phys+0x40,0x423c0002u);put(globals+0x44,rows);put(rows+2*0xa0+0x88,planes);
    auto scalar=[&] {return float(int(rng()%2049)-1024)/2048.f;};
    auto vector=[&] {return std::array{scalar(),scalar(),scalar()};};
    const auto origin=vector();
    put(phys+0x1c,origin);put(velocity,vector());put(top+0x38,vector());
    put(top+0x7c,seed&8?0x12cafe00u:0x23bb77ffu);
    for(U i=0;i<3;++i) {
        const U index=3-i,at=planes+index*0x48;
        put(top+0x68+i*4,index);
        auto n=vector();
        if(seed&16)n[2]=0.125f;
        if(seed%31==0)n={0,0,0};
        if(seed%47==0)n[2]=std::bit_cast<float>(0x7fc00015u);
        if(seed%67==0)n[1]=std::bit_cast<float>(0x7f800015u);
        if(seed%71==0)n[0]=std::bit_cast<float>(0x7f800000u);
        if(seed%73==0)n[2]=std::bit_cast<float>(0x80000001u);
        put(at+0x1c,seed&32?origin:vector());put(at+0x28,n);
        put(at+0x34,seed&64?0.0f:scalar());
    }
    const auto contact=policy==Policy::invalid?0x40040000u:planes+0x48;
    put(top+0x20,contact);
    if(policy==Policy::invalid)put(rows+2*0xa0+0x88,contact);
    SourcePhysicsWorldRuntimeServices services;
    services.instruction=[&](U pc){result.cursor=pc;};
    constexpr std::array service_sites{0x38846eu,0x21f590u,0x33b595u};
    bool trace=policy==Policy::trace;
    services.instruction_cursor={&result.cursor,&trace,nullptr,service_sites,std::this_thread::get_id(),
        &services.instruction.target_type(),true};
    SourcePhysicsContactRecordObserver observer;
    State s(bank,observer,services,SourcePhysicsContactImage::TitleUpdate15);
    if(policy==Policy::stale)services.instruction=[&](U pc){result.cursor=pc;};
    SourcePhysicsWorldRuntimeAbi abi{};
    for(auto& v:abi.gp)v=rng();
    abi.gp[4]=top;abi.gp[5]=phys;abi.gp[6]=velocity;abi.gp[7]=contact;
    abi.eflags=2|(rng()&0x8d5u);
    abi.x87_depth=seed%4;
    abi.x87_status=U(rng()&0x7f00);
    for(auto& v:abi.x87)v=scalar();
    s.load(abi);
    for(auto& xmm:s.xmm)xmm=_mm_castsi128_ps(_mm_set1_epi32(int(rng())));
    const auto previous=_mm_getcsr();
    _mm_setcsr(0x1f80u|((seed%4)<<13)|(seed&128?0x8040u:0u));
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    const native_frame_tick::Owner owner{bank,serial,&result,result.cursor,
        top-(policy==Policy::short_stack?16u:256u),top+256};
    if(policy==Policy::observer)source_runtime_register_write_observer(bank,&result.observed,
        [&](U at,std::size_t count){result.observed.emplace_back(at,count);});
    auto direct=[&](State& v,U pc){
        result.external=true;
        if(pc==0x1fb120u)reference::run_1fb120(v);
        else if(pc==0x1fad40u)reference::run_1fad40(v);
        else throw std::runtime_error("Unexpected child");
    };
    std::optional<contacts::Batch<State>> batch;
    if(enabled)batch.emplace(owner);
    calls::Adapter<State,decltype(direct)> adapter(s,&result.cursor,nullptr,direct);
    adapter.load();calls::Kept kept{};adapter.refresh(kept);
    try {
        switch(site) {
        case Site::preferred: result.accepted=adapter.call_1fb120_pref(radius,flags,kept);break;
        case Site::scan: result.accepted=adapter.call_1fb120_slide(radius,flags>>1,kept);break;
        case Site::final: result.accepted=adapter.call_1fb120_final(radius,flags,kept);break;
        case Site::normal: adapter.call_1fad40(policy==Policy::alias?top+0x68:output,seed%4,kept);break;
        }
    } catch(const std::exception& e) {result.error=e.what();}
    result.gp=adapter.gp;result.flags=adapter.flags.bits();result.writes=serial.load();
    result.state=Registers::capture(s);_mm_setcsr(previous);
    if(policy==Policy::observer)source_runtime_unregister_write_observer(bank,&result.observed);
    result.storage=bank.checkpoint();
    return result;
}

void compare(U seed,Site site,Policy policy) {
    const auto a=run(site,seed,false,policy),b=run(site,seed,true,policy);
    auto require=[&](bool good,const char* field) {
        if(good)return;
        std::cerr<<"seed "<<seed<<" site "<<int(site)<<" policy "<<int(policy)<<" "<<field
                 <<" cursor "<<std::hex<<a.cursor<<" vs "<<b.cursor
                 <<" mxcsr "<<a.state.mxcsr<<" vs "<<b.state.mxcsr
                 <<" fp "<<a.state.fp.status<<" vs "<<b.state.fp.status
                 <<" writes "<<std::dec<<a.writes<<" vs "<<b.writes<<'\n';
        for(unsigned i=0;i<8;++i)if(a.gp[i]!=b.gp[i])
            std::cerr<<"r"<<i<<" "<<std::hex<<a.gp[i]<<" vs "<<b.gp[i]<<'\n';
        for(unsigned i=0;i<32;++i)if(a.state.xmm[i]!=b.state.xmm[i])
            std::cerr<<"lane "<<i<<" "<<std::hex<<a.state.xmm[i]<<" vs "<<b.state.xmm[i]<<'\n';
        throw std::runtime_error(field);
    };
    require(a.external && b.external==(policy!=Policy::ordinary),"admission");
    require(a.accepted==b.accepted && a.error==b.error,"decision or fault");
    // The third index is overwritten with the default Z (1.0f) before
    // the original three-plane path fetches its selected normal.
    const bool fault=policy==Policy::invalid || (policy==Policy::alias && seed==3);
    require(fault==!a.error.empty(),"fault coverage");
    require(a.gp==b.gp && a.flags==b.flags && a.state.same(b.state),"state");
    require(a.cursor==b.cursor,"cursor");
    require(a.writes==b.writes && a.observed==b.observed,"write events");
    require(a.storage==b.storage,"stack or output");
}
}

int main() {
    unsigned total=0;
    for(auto site:{Site::preferred,Site::scan,Site::final,Site::normal}) {
        for(U seed=0;seed<1024;++seed){compare(seed,site,Policy::ordinary);++total;}
        for(auto policy:{Policy::trace,Policy::observer,Policy::invalid,Policy::short_stack,Policy::stale})
            for(U seed=1;seed<=11;++seed)if(policy!=Policy::invalid || site!=Site::normal || seed%4) {
                compare(seed,site,policy);++total;
            }
    }
    for(U count=1;count<=3;++count){compare(count,Site::normal,Policy::alias);++total;}
    std::cout<<total<<" contact comparisons passed\n";
}
