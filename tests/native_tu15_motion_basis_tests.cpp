#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_state_dispatch.hpp"
#include "physics/runtime/native_tu15_motion_basis_kernel.hpp"
#include "physics/runtime/native_tu15_platform_carry.hpp"
#include "physics/runtime/native_tu15_platform_motion_kernel.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
namespace calls=native_state_dispatch_detail;
namespace basis=native_motion_basis;
using State=physics_world_runtime_detail::WorldState;
using Registers=native_object_tick_detail::Registers<State>;
using U=std::uint32_t;
namespace reference {
using namespace halo2::physics_world_runtime_detail;
// Exercise the instructions inside the authenticated normalization body.
enum class NativeTu15NormalizeProfile {Tu15Literal};
bool native_tu15_normalize_vector_try(WorldState&,NativeTu15NormalizeProfile) {return false;}
// Clang may exchange the register operands of scalar add and multiply,
// even with strict rounding. With two different NaNs that changes which
// payload survives. Execute the reference's destination-first operations
// in their original order, independently of the native vector routines.
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
inline __m128 original_add(__m128 dst,__m128 src) {
    asm volatile("addss %1,%0":"+x"(dst):"xm"(src));
    return dst;
}
inline __m128 original_mul(__m128 dst,__m128 src) {
    asm volatile("mulss %1,%0":"+x"(dst):"xm"(src));
    return dst;
}
#define _mm_add_ss original_add
#define _mm_mul_ss original_mul
#endif
#include "motion_reference.inc"
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#undef _mm_add_ss
#undef _mm_mul_ss
#endif
void dispatch(WorldState& s,U entry,U site,bool) {
    if(entry==0x2b3e0u && site==0x1f8d41u)return run_2b3e0(s);
    throw std::runtime_error("unexpected platform service");
}
}
constexpr U controller=0x1010000,definition=controller+0x180,body=controller+0x200,
    up=controller+0x300,forward=up+0x10,destination=up+0x20,top=0x6fff1000;
enum class Policy {ordinary,observer,trace,alias,short_stack,invalid,stale,receipt,detached,sloped};
enum class Mode {basis,free,planar,ground};
struct Result {
    Registers state;
    std::array<U,8> gp;
    U flags,cursor{};
    std::uint64_t writes{};
    std::string error;
    SourceRuntimeMemory::Checkpoint storage;
    bool external{};
    std::vector<std::pair<U,std::size_t>> observed;
};
Result run(U seed,bool enabled,Policy policy,Mode mode) {
    Result result;
    std::mt19937 rng(seed);
    SourceRuntimeMemory bank;
    auto mount=[&](U start,U n) {
        bank.mount(start,std::vector<std::byte>(n,std::byte{0xac}),
            SourceRuntimeMemory::Access::ReadWrite,"basis");
    };
    auto put=[&](U at,const auto& value){bank.write(at,std::as_bytes(std::span(&value,1)));};

    mount(top-256,512);mount(controller,0x400);mount(0x46a0d0,0x20);mount(0x474d08,12);
    mount(0x51df54,4);mount(0x46a724,4);
    put(0x51df54,body);put(body+4,1.f/30.f);put(0x46a724,0.25f);
    put(0x474d08,forward);put(0x474d10,up);put(0x46a0d0,1.f);put(0x46a0e8,0.f);put(0x46a0ec,1.0e-5f);
    put(controller+8,policy==Policy::invalid?0xffffffffu:definition);
    put(definition,policy==Policy::sloped?8u:0x80100004u);
    auto scalar=[&] {return float(int(rng()%2049)-1024)/2048.f;};
    auto vector=[&] {return std::array{scalar(),scalar(),scalar()};};
    put(up,vector());put(forward,vector());
    auto target=vector(),previous=vector();
    auto n=vector();
    switch(seed%16) {
    case 0:n={0.f,-0.f,2.f};break;
    case 1:n[1]=std::bit_cast<float>(0x7fc00015u);break;
    case 2:n[0]=std::bit_cast<float>(0x7f800015u);break;
    case 3:n[0]=std::bit_cast<float>(0x7f800000u);break;
    case 4:n={std::bit_cast<float>(0x80000001u),0.f,0.f};break;
    case 5:n={1.0e-5f,0.f,0.f};break;
    case 6:n={0x1.fffffep127f,-0x1.fffffep127f,1.f};break;
    case 7:n[0]=std::bit_cast<float>(0x7fc00031u);n[1]=std::bit_cast<float>(0xffc00032u);break;
    }
    // Force both fallback axes, positive and negative alignment, an exact
    // turn, and the x87 out-of-range condition in addition to skew vectors.
    switch((seed/16)%12) {
    case 0:previous=target={0,0,1};break;
    case 1:previous={0,0,-1};target={0,0,1};break;
    case 2:previous=target=n={0,0,1};break;
    case 3:previous=target={};break;
    case 4:target=n={1,0,0};previous={0,1,0};put(0x46a724,0.f);break;
    case 5:target={1,0,0};previous={0,0,1};put(0x46a724,0x1p90f);break;
    case 6:previous[2]=std::bit_cast<float>(0xffc0e331u);break;
    case 7:target[1]=std::bit_cast<float>(0x7f801102u);break;
    case 8:n={};break;
    }
    put(controller+0xf4,n);put(controller+0x100,previous);put(body+0x64,target);
    if(mode!=Mode::basis) {
        mount(0x52be68,4);mount(0x4502bc,4);mount(0x46a180,4);
        put(0x52be68,up);put(0x4502bc,0.125f);put(0x46a180,0.25f);
        put(0x51df54,up+0x40u);put(up+0x44,1.f/30.f);put(up+0x48,200u);
        put(up+0x18,seed&16?199u:202u);
        put(definition,0x2104u);put(definition+0x4c,0.25f);put(definition+0x50,0.5f);
        put(definition+0x58,-0.4f);put(definition+0x5c,-0.2f);
        put(definition+0x60,0.25f);put(definition+0x64,0.65f);
        const auto flags=mode==Mode::ground?1u:mode==Mode::planar?5u:0u;
        put(controller+0x14,flags|(U(rng())&0xfffffff8u));
        put(controller+0x20,scalar());put(controller+0x8c,std::array{scalar(),scalar(),0.5f});
        put(controller+0x98,scalar());put(controller+0x9c,vector());put(controller+0xa8,seed&32);
        put(controller+0x130,0.125f);put(controller+0x138,n);
        put(controller+0x144,seed&64?0.2f:200.f);put(controller+0x148,seed&64?200.f:0.05f);
        put(top+0x14,seed&128?vector():std::array{0.f,0.f,0.f});
    }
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
    abi.gp[4]=top;abi.gp[0]=controller;abi.gp[2]=body-16;
    abi.gp[3]=policy==Policy::alias?controller+0xf4:destination;
    abi.gp[1]=abi.gp[3]+(policy==Policy::detached?20u:12u);
    if(mode!=Mode::basis) {
        abi.gp[2]=up;abi.gp[5]=policy==Policy::alias?controller+0x9c:body;
        abi.gp[6]=controller;
    }
    abi.eflags=2|(rng()&0x8d5u);
    abi.x87_depth=seed%4;
    abi.x87_status=U(rng()&0x7f00);
    for(auto& v:abi.x87)v=scalar();
    s.load(abi);
    for(auto& xmm:s.xmm)xmm=_mm_castsi128_ps(_mm_set1_epi32(int(rng())));
    const auto saved_mxcsr=_mm_getcsr();
    _mm_setcsr(0x1f80u|((seed%4)<<13)|(seed&128?0x8040u:0u));
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    const native_frame_tick::Owner owner{bank,serial,&policy,result.cursor,
        top-(policy==Policy::short_stack?16u:256u),top+256,
        [](const void* token,U,std::size_t) noexcept {return *static_cast<const Policy*>(token)!=Policy::receipt;}};
    if(policy==Policy::observer)source_runtime_register_write_observer(bank,&result.observed,
        [&](U at,std::size_t count){result.observed.emplace_back(at,count);});
    if(mode==Mode::basis) {
        auto branch=[](U,auto){return 0u;};
        auto direct=[&](State& v,U pc,U site) {
            if(pc!=0x1f9720u || site!=0x1eddb5u)throw std::runtime_error("unexpected basis child");
            result.external=true;
            reference::run_1f9720(v);
        };
        std::optional<basis::Batch<State>> batch;
        if(enabled)batch.emplace(owner);
        calls::Adapter<State,decltype(branch),decltype(direct)> adapter(s,&result.cursor,nullptr,branch,direct);
        adapter.load();
        try {adapter.first(abi.gp[1],body);}
        catch(const std::exception& e){result.error=e.what();}
        result.gp=adapter.gp;result.flags=adapter.flags.bits();result.writes=serial.load();
    } else {
        namespace carry=native_platform_carry_detail;
        auto child=[&](State& v,U pc) {
            if(pc!=0x1f8b30u)throw std::runtime_error("unexpected platform child");
            result.external=true;
            reference::run_1f8b30(v);
        };
        std::optional<native_platform_motion::Batch<State>> batch;
        if(enabled)batch.emplace(owner);
        carry::Adapter<State,decltype(child)> adapter(s,&result.cursor,nullptr,child);
        adapter.load();
        carry::Kept kept{};
        try {adapter.update(kept,0,0);}
        catch(const std::exception& e){result.error=e.what();}
        result.gp=adapter.gp;result.flags=adapter.flags.bits();result.writes=serial.load();
    }
    result.state=Registers::capture(s);_mm_setcsr(saved_mxcsr);
    if(policy==Policy::observer)source_runtime_unregister_write_observer(bank,&result.observed);
    result.storage=bank.checkpoint();
    return result;
}

void compare(U seed,Policy policy,Mode mode=Mode::basis) {
    const auto a=run(seed,false,policy,mode),b=run(seed,true,policy,mode);
    auto require=[&](bool good,const char* field) {
        if(good)return;
        std::cerr<<"seed "<<seed<<" policy "<<int(policy)<<" mode "<<int(mode)<<" "<<field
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
    require(a.external && b.external==(policy!=Policy::ordinary && policy!=Policy::sloped),"admission");
    require(a.error==b.error,"fault");
    require((policy==Policy::invalid)==!a.error.empty(),"unexpected fault");
    require(a.gp==b.gp && a.flags==b.flags && a.state.same(b.state),"state");
    // 1F93F9 keeps the first payload when the horizontal axes carry
    // distinct quiet NaNs. This reaches both the Z change and final Z.
    if(seed==7 && mode==Mode::ground && policy==Policy::ordinary)
        require(b.state.xmm[0]==0x7fc00031u && b.state.xmm[8]==0x7fc00031u,"dual NaN order");
    require(a.cursor==b.cursor,"cursor");
    require(a.writes==b.writes && a.observed==b.observed,"write events");
    require(a.storage==b.storage,"stack or output");
}
}

int main() {
    unsigned total=0;
    for(auto policy:{Policy::ordinary,Policy::sloped})
        for(U seed=0;seed<4096;++seed){compare(seed,policy);++total;}
    for(auto policy:{Policy::trace,Policy::observer,Policy::alias,Policy::short_stack,Policy::invalid,
                     Policy::stale,Policy::receipt,Policy::detached})
        for(U seed=0;seed<16;++seed){compare(seed,policy);++total;}
    for(auto mode:{Mode::free,Mode::planar,Mode::ground}) {
        for(U seed=0;seed<2048;++seed){compare(seed,Policy::ordinary,mode);++total;}
        for(auto policy:{Policy::trace,Policy::observer,Policy::alias,Policy::short_stack,Policy::invalid,
                         Policy::stale,Policy::receipt})
            for(U seed=0;seed<16;++seed){compare(seed,policy,mode);++total;}
    }
    std::cout<<total<<" movement basis and platform comparisons passed\n";
}
