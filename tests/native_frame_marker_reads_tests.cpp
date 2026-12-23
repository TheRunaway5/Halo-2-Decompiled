// Synthetic dispatcher scopes. Exercise the actual frame owners
// with and without the accounting-only copies.
#include "halo2/native_execution_accounting.hpp"
#include "halo2/detail/native_frame_accounting.hpp"
#include "physics/runtime/native_tu15_frame_marker_emission.hpp"
#include "physics/runtime/native_tu15_move_unit.hpp"
#include "physics/runtime/native_tu15_frame_simplex_kernel.hpp"
#include "gameplay/weapons/native_tu15_frame_weapon_dispatch_kernel.hpp"
#include "rendering/models/native_tu15_frame_prediction.hpp"
#include "rendering/shadows/native_tu15_shadow_culling.hpp"
#include <cassert>
#include <vector>

namespace {
using namespace halo2;
using namespace execution_accounting;
using Word = std::uint32_t;
using Args = native_frame_marker::ProductArguments;
using Owner = native_frame_tick::Owner;
using Serial = SourceRuntimeWriteSerial;
namespace gather = native_frame_gather;
constexpr UnitIdentity unit{"marker.cpp","a","b","tu15"};
Counter root(&unit,"caller",0), child(&unit,"required_entry_original",1);
constexpr Word sp=0x2000, stack=0x2800, left=0x3000, right=0x3200, out=0x3400;
using Matrix = std::array<float,13>;
constexpr Matrix identity{1,1,0,0,0,1,0,0,0,1,0,0,0};

struct RowOwner {
    struct State { SourceRuntimeMemory &memory; } s;
    struct Trace { std::vector<std::array<Word,5>> events; } *trace;
    Word &cursor;
    unsigned provider{};
    void at(Word pc) { cursor=pc; }
    Word get(Word pc,Word base,native_move_unit::Field<Word> field) {
        at(pc);
        ++provider;
        Word bits{};
        s.memory.read(base+field.offset,std::as_writable_bytes(std::span(&bits,1)));
        return bits;
    }
};

namespace pair = native_frame_pair_cache;
void render_trials(SourceRuntimeMemory &bank, Word &pc) {
    using Access = SourceRuntimeMemory::Access;
    pair::Services service;
    SourcePhysicsContactRecordObserver observer;
    pair::State state(bank,observer,service,SourcePhysicsContactImage::TitleUpdate15);
    // S+4 fits one page, crosses a page within a region, or straddles
    // two regions. Only the last needs the checked provider.
    bank.mount(0x6000,std::array<std::byte,6>{},Access::ReadWrite,"before");
    bank.mount(0x6006,std::array<std::byte,64>{},Access::ReadWrite,"after");
    auto put=[&](Word address,Word value){bank.write(address,std::as_bytes(std::span(&value,1)));};
    for(Word id:{22u,23u,24u,25u,26u,27u,28u}) {
        const auto top=id==23||id==27?0x2ffau:id==24||id==28?0x6000u:sp;
        put(top,0x16b30f);
        put(top+4,0x345678);
        put(top+16,9);
        const bool prediction=id<26;
        Scope inner(child,1);
        RequiredCall call(id,prediction?0x171440:0x1681c0,false,&bank,top,&pc);
        if(prediction) {
            using Reader=native_frame_prediction::Resources<0x171440,pair::State,int,int>;
            native_object_tick_detail::Trace<pair::State> trace;
            Reader reader(state,&pc,id==25?&trace:nullptr,0,0);
            state.gp[4]=top-12;
            assert(reader.read(0x171443,reader.slot(16))==0x345678 && pc==0x171443);
            state.gp[4]=top;
            assert(reader.pop(0x1715a4)==0x16b30f && pc==0x1715a4 && state.gp[4]==top+4);
            assert(trace.events.size()==(id==25?2u:0u));
        } else {
            native_shadow_culling::Frame<pair::State> frame(state);
            frame.cursor=&pc;
            state.gp[4]=top-0x1ec;
            assert(frame.slot(0x1681c6,0x1f0)==0x345678 && pc==0x1681c6);
            state.gp[4]-=8;
            assert(frame.slot(0x1681d7,0x204)==9 && pc==0x1681d7);
        }
    }
}

void shape_trials(const Owner &owner) {
    auto &bank=owner.bank;
    auto &pc=owner.cursor;
    auto put=[&](Word at,Word value){bank.write(at,std::as_bytes(std::span(&value,1)));};
    pair::Services live;
    bool trace{};
    const std::array sites{0x38846eu,0x21f590u,0x33b595u};
    live.instruction=[&](Word at){pc=at;};
    live.instruction_cursor={&pc,&trace,nullptr,sites,std::this_thread::get_id(),
                             &live.instruction.target_type(),true,true};
    live.required_owner=[](auto&,const auto&,auto&,const auto&){std::terminate();};
    live.reciprocal_sqrt=[](Word)->Word{std::terminate();};
    live.required_owner_policy={&live.required_owner.target_type(),std::this_thread::get_id(),&live,
        [](const pair::Services::RequiredOwner &fn,const void *p) noexcept {
            return &static_cast<const pair::Services*>(p)->required_owner==&fn;
        }};
    SourcePhysicsContactRecordObserver observer;
    pair::State state(bank,observer,live,SourcePhysicsContactImage::TitleUpdate15);
    pair::Scope scope(owner,live,&live,[](const void *p,const Owner&,const pair::Services &s) noexcept {
        return p==&s;
    });
    const auto *provider=pair::Provider::current;
    assert(provider);
    constexpr Word top=0x1800,shape=sp+52,second=0x3900,table=0x4000;
    put(second,~0u);
    for(Word id:{13u,14u,15u,16u,17u}) {
        // 13 refuses an unaligned second shape before loading the first.
        // 14..16 move the first, second or third slot inside the deeper
        // stack extent only. The initial three checks all succeed.
        const Word base=id==14?top-0xf0-0x30:id==15?top-0xf0-0x38:id==16?top-0xf0-0x3c:table;
        put(shape,base);
        put(base+0x30,0x2e8d20);
        put(base+0x38,0x2e8d70);
        put(base+0x3c,0xad740);
        pc=0x2f8950;
        Scope inner(child,1);
        RequiredCall call(id,0x2f88d0,false,&bank,sp,&pc);
        pair::Reply reply{};
        assert(!provider->seed(provider->context,state,&pc,{shape,id==13?second+1:second,top},reply));
    }
    for(Word id:{18u,19u}) {
        pc=0x2f4a05;
        put(shape+12,0x3f800000);
        put(table+0x18,id==18?0x2e8d90u:0u);
        Scope inner(child,1);
        RequiredCall call(id,0x2f4990,false,&bank,sp,&pc);
        assert(!provider->sphere(provider->context,state,&pc,{top,shape,table,second}));
    }
    namespace simplex = native_frame_simplex;
    simplex::Activity activity{};
    simplex::Features features{bank,{owner.low,owner.high,true,&trace,nullptr,{},&pc},&activity};
    simplex::Scope simplex_scope(owner,live,features,activity,simplex::Caller::pair,
        {&live,[](const void *p,const Owner&,const pair::Services &s) noexcept {return p==&s;},
         [](pair::State&){std::terminate();}});
    const auto *solver=simplex::Provider::current;
    assert(solver);
    put(second,0x3c00);
    put(second+0x14,1);
    for(Word id:{20u,21u}) {
        // An unmatched table refuses after the load. An empty cache
        // refuses after the grant but before the first table load.
        pc=0x2f8966;
        put(top+0x1c,id==20?0x101u:0u);
        Scope inner(child,1);
        RequiredCall call(id,0x2f88d0,false,&bank,sp,&pc);
        assert(!solver->start(solver->context,state,&pc,{top,shape,second}));
    }
}

// The marker owner rejects overlapping outputs. Exercise its operand adapter
// independently with the common 145560 body and a deliberately overlapping
// output. The first store replaces B+4 before the final coefficient read.
struct Alias {
    Word &cursor;
    std::byte *bytes;
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    using Reads = gather::MarkerProduct;
#else
    using Reads = gather::Product;
#endif
    static constexpr auto rd=Reads::rd;
    static constexpr auto half=Reads::half;
    void st(Word pc,Word address,unsigned n,std::uint64_t bits) {
        cursor=pc;
        std::memcpy(bytes+(address-(sp-32)),&bits,n);
    }
};
void alias(SourceRuntimeMemory &bank,Word &pc) {
    std::array<std::byte,88> storage{};
    Matrix b=identity;
    b[10]=5;
    std::memcpy(storage.data()+36,&b,sizeof(b));
    auto *a=reinterpret_cast<const std::byte*>(identity.data());
    const auto *p=storage.data()+36;
    Alias io{pc,storage.data()};
    __m128 x[8]{};
#ifdef HALO2_ACCOUNT_NATIVE_SCALARS
    using Input=gather::MarkerProduct::Input;
    native_tu15_leaves::compose_transform(io,x,Input{bank,a,left},Input{bank,p,sp+4},sp-32);
#else
    (void)bank;
    native_tu15_leaves::compose_transform(io,x,a,p,sp-32);
#endif
    float changed{};
    std::memcpy(&changed,storage.data()+4,4);
    assert(changed==5.f && pc==0x14566a);
}

void trial() {
    Scope outer(root,1);
    SourceRuntimeMemory bank;
    using Access=SourceRuntimeMemory::Access;
    bank.mount(0x1000,std::array<std::byte,0x4000>{},Access::ReadWrite,"fields");
    bank.mount(0x46a000,std::array<std::byte,0x1000>{},Access::ReadWrite,"constants");
    auto put=[&](Word address,auto value){bank.write(address,std::as_bytes(std::span(&value,1)));};
    Word pc=0x1e11f2;
    bool permit=true;
    Serial serial(bank,Serial::Visibility::CallBoundary);
    Owner owner{bank,serial,&permit,pc,0x1000,0x5000,
        [](const void *p,Word,std::size_t) noexcept{return *static_cast<const bool*>(p);}};
    for(Word id:{1u,2u}) {
        native_frame_marker::EmissionArguments args{};
        args.index=native_frame_marker::groups::none;
        args.entry=id==1?sp-48:sp-40;
        put(args.entry+40,0x1234u);
        put(args.entry+44,0x5678u);
        put(args.entry+60,std::int16_t{-3});
        permit=id==1;
        pc=0x1e11f2;
        Scope inner(child,1);
        RequiredCall call(id,0xbad60,false,&bank,sp,&pc);
        assert(native_frame_marker::emission::prepare(owner,args)==permit);
        assert(args.slots.capacity==Word(-3) && args.model==0x5678 && args.slots.reflection==0x1234);
    }
    permit=true;
    put(left,identity);
    put(right,identity);
    put(0x46a0d0,1.f);
    put(0x3604,std::array{4.f,5.f,6.f});
    put(sp+48,Word{});
    put(sp+52,identity);
    Word mxcsr=0x1f80,model{},source=left;
    std::array<std::array<Word,4>,8> vectors{};
    std::int32_t offset=-1;
    Args::Translation fields{sp+48,0x3600,offset};
    {
        pc=0x144a5c;
        Scope inner(child,1);
        RequiredCall call(3,0xbad60,false,&bank,sp,&pc);
        assert(gather::marker_product<true>(owner,{stack,sp+104,sp+52,0,vectors,mxcsr,model,&source,&fields}));
        assert(pc==0x14566e && offset==0 && model==source);
    }
    Matrix result{};
    bank.read(sp+104,std::as_writable_bytes(std::span(&result,1)));
    assert(result[10]==4 && result[11]==5 && result[12]==6);
    put(sp+4,sp+8);
    put(sp+8,identity);
    for(Word id:{4u,5u,6u,7u}) {
        pc=0x1e12e6;
        Scope inner(child,1);
        RequiredCall call(id,0xbad60,false,&bank,sp,&pc);
        source=id==7?sp+8:left;
        Args args{id==4?sp-36:stack,id==5||id==6?sp+8:out,id>=6?sp+8:right,
                  0,vectors,mxcsr,model,id==4?nullptr:&source};
        assert(gather::marker_product(owner,args)==(id!=6));
        assert(pc==(id==6?0x1e12e6u:0x14566eu));
    }
    {
        pc=0x145564;
        Scope inner(child,1);
        RequiredCall call(8,0x145560,false,&bank,sp,&pc);
        alias(bank,pc);
    }
    {
        pc=0x108a50;
        Scope inner(child,1);
        RequiredCall call(9,0x108a70,false,&bank,sp,&pc);
        native_frame_weapon::Abi abi{};
        abi.gp[4]=sp;
        native_frame_weapon::Frame frame{owner,abi,nullptr};
        assert(frame.prepare(32,16));
        assert(frame.read(sp+4)==sp+8);
        assert(frame.read<std::uint16_t>(sp+6)==0);
        frame.inputs.stack=*bank.try_write_extent(sp+8,4);
        assert(!frame.read(sp+8) && !frame.valid && !frame.read(sp+12));
    }
    // 179230 normalizes three axes through a 989-byte UnitView. The same
    // three words fit a page, cross a page, or precede a missing row tail.
    static_assert(native_move_unit::unit::extent==989);
    for(Word id:{10u,11u,12u}) {
        const Word top=id==10?sp:id==11?0x2fc0:0x4fb0;
        put(top+56,std::array{1u,2u,3u});
        pc=0x1793af;
        RowOwner::Trace trace;
        RowOwner caller{{bank},&trace,pc};
        Scope inner(child,1);
        RequiredCall call(id,0x179230,false,&bank,top,&pc);
        const native_move_unit::UnitView<RowOwner> row(caller,top+56);
        assert(row.get(0x1793b4,native_move_unit::Field<Word>{8})==3);
        assert(row.get(0x1793b7,native_move_unit::Field<Word>{4})==2);
        assert(row.get(0x1793ba,native_move_unit::Field<Word>{0})==1);
        assert(pc==0x1793ba && caller.provider==(id==12?3u:0u));
        assert(trace.events.size()==(id==12?0u:3u));
    }
    permit=false; // Stop the sphere caller after validation, before stores.
    shape_trials(owner);
    render_trials(bank,pc);
}
}
int main(int argc,char **argv) {
    if(argc!=3 || !halo2::execution_accounting::write_report(argv[1]))return 2;
    trial();
    return halo2::execution_accounting::write_report(argv[2])?0:3;
}
