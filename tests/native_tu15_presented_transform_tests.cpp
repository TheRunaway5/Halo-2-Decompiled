#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_component_transform.hpp"
#include "physics/runtime/native_tu15_presented_transform_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/detail/source_runtime_excluded_writes.hpp"
#include <algorithm>
#include <iostream>
#include <random>
#include <stdexcept>
#include <vector>

namespace {
using namespace halo2;
using State=physics_world_runtime_detail::WorldState;
using Registers=native_object_tick_detail::Registers<State>;
using Word=std::uint32_t;
using Bank=SourceRuntimeMemory;
namespace transform=native_presented_transform;
constexpr Word base=0x600e0000u,bytes=0x3000u,component=0x12345678u;
enum class Kind { ordinary, different_component, wrong_call, wrong_stack, alias, split, shared, missing,
                  watched, observer, guard, backing_guard, instruction_trace, store_trace, wrong_cursor,
                  wrong_bank, child_fault, end };
void require(bool test,const char *reason) {
    if(!test)throw std::runtime_error(reason);
}

struct Outcome {
    Registers child{},after{};
    std::vector<SourcePhysicsContactRecordStore> stores;
    std::vector<Word> dirty;
    std::vector<std::byte> memory;
    std::uint64_t writes{};
    unsigned calls{},callbacks{},events{},direct{};
    Word cursor{};
    std::string error;
};

// The wrapper counts accepted scopes without changing the production code.
struct Count {
    const transform::Provider *prior=transform::Provider::current;
    Outcome& outcome;
    transform::Provider local{nullptr,nullptr,this,[](const void *context,
        Word stack,Word frame,Word matrix,transform::Rows& out) noexcept {
        const auto& counter=*static_cast<const Count *>(context);
        const auto& owner=*counter.prior;
        if(!owner.pack(owner.context,stack,frame,matrix,out))return false;
        ++counter.outcome.direct;
        return true;
    }};
    explicit Count(Outcome& result):outcome(result) {
        if(!prior)return;
        local.bank=prior->bank;local.cursor=prior->cursor;
        transform::Provider::current=&local;
    }
    ~Count(){transform::Provider::current=prior;}
};

Outcome run(unsigned seed,Kind kind,bool optimized) {
    std::mt19937 rng(seed);
    const bool single=seed&1u;
    const Word entry=base+0x11b0u+4u*(seed%16u);
    const Word frame=entry-(single?0x150u:0x154u);
    const Word stack=(frame&~15u)-0x60u;
    const Word matrix=kind==Kind::alias?stack+0x18u:entry-0x138u;
    Outcome result;
    result.memory.resize(bytes);
    const auto put=[&](Word at,Word value){std::memcpy(result.memory.data()+(at-base),&value,4);};
    for(Word n=0;n<bytes;n+=4)put(base+n,rng());
    put(frame+4u,kind==Kind::wrong_call?0x323452u:single?0x1dc332u:0x1dc5ebu);
    put(frame+8u,kind==Kind::different_component?component+1:component);
    constexpr std::array<Word,8> special{0,0x80000000u,1,0x80000001u,
        0x7fc01234u,0xff800123u,0x7f800000u,0xff800000u};
    put(matrix+0x30u,special[seed%special.size()]);
    const auto split=(kind==Kind::split || kind==Kind::shared) ? frame+4u :
                     kind==Kind::missing ? matrix+0x2cu : base+bytes;
    const auto resume=split+(kind==Kind::missing?4u:0u);
    Bank bank,foreign;
    if(kind==Kind::shared || kind==Kind::backing_guard) {
        auto storage=std::make_shared<std::vector<std::byte>>(result.memory);
        SourceRuntimeMemoryBacking::WriteGuard guard;
        if(kind==Kind::backing_guard)guard=[&](auto,auto){++result.callbacks;};
        const auto host=std::span(*storage);
        bank.mount(base,std::make_shared<SourceRuntimeMemoryBacking>(storage,
            host.first(split-base),std::move(guard)),Bank::Access::ReadWrite,"stack");
        if(kind==Kind::shared) {
            // Overlapping native allocations are rejected at mount. Two
            // adjacent regions on one host allocation still have different
            // read/write owners and cannot be joined by the packer.
            const auto alias=host.subspan(split-base-0x4cu,base+bytes-split);
            bool rejected{};
            try {
                bank.mount(split,std::make_shared<SourceRuntimeMemoryBacking>(storage,alias),
                    Bank::Access::ReadWrite,"alias");
            } catch(const std::logic_error&) {rejected=true;}
            require(rejected,"Overlapping transform backing was admitted");
            bank.mount(split,std::make_shared<SourceRuntimeMemoryBacking>(storage,host.subspan(split-base)),
                Bank::Access::ReadWrite,"shared");
        }
    } else {
        bank.mount(base,std::span(result.memory).first(split-base),Bank::Access::ReadWrite,"stack");
        if(resume<base+bytes)bank.mount(resume,std::span(result.memory).subspan(resume-base),
            Bank::Access::ReadWrite,"other");
    }
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(bank);
    bool clear=kind!=Kind::watched;
    unsigned journal=0;
    source_runtime_register_write_observer(bank,&journal,
        detail::SourceRuntimeExcludedWrites(0x60000000u,0x60100000u,[&](auto,auto){++journal;}));
    if(kind==Kind::observer)source_runtime_register_write_observer(bank,&result,
        [&](auto,auto){++result.callbacks;});
    if(kind==Kind::guard)source_runtime_register_write_guard(bank,&result,
        [&](auto,auto){++result.callbacks;},base);
    SourcePhysicsWorldRuntimeServices services;
    SourcePhysicsContactRecordObserver observe;
    if(kind==Kind::store_trace)observe=[&](const auto& record){result.stores.push_back(record);};
    State s(bank,observe,services,SourcePhysicsContactImage::TitleUpdate15);
    for(auto& reg:s.gp)reg=rng();
    for(auto& reg:s.xmm)reg=_mm_castsi128_ps(_mm_set_epi32(int(rng()),1,2,int(rng())));
    s.gp[0]=matrix;
    s.gp[4]=frame+4u;
    s.flags.load(rng()&0x8d5u);
    Word cursor=0,other=0;
    const auto child=[&](State& current,Word target,Word site) {
        require(target==0x1d8fa0u && site==0x1d8f8au,"Unexpected 1D8ED0 child");
        ++result.calls;
        result.child=Registers::capture(current);
        if(kind==Kind::child_fault)throw std::runtime_error("child fault");
        current.gp[4]+=4;
        current.gp[0]=0xfedc6789u;
        current.xmm[3]=_mm_setzero_ps();
    };
    const auto start=serial.load();
    {
        const std::array outer{SourceRuntimeNativeWriteRange{0x60000000u,0x100000u}};
        const std::array<const void*,2> inert{&clear,&journal};
        const auto lease=SourceRuntimeNativeWriteLease::for_call_boundary(bank,outer,serial,inert);
        native_frame_tick::Owner owner{kind==Kind::wrong_bank?foreign:bank,serial,&clear,
            kind==Kind::wrong_cursor?other:cursor,
            0x600c0000u,0x60100000u,[](const void* p,Word,std::size_t) noexcept {
                return *static_cast<const bool*>(p);
            }};
        std::optional<transform::Scope> scope;
        if(optimized)scope.emplace(owner,lease,&journal,entry+(kind==Kind::wrong_stack?4u:0u),component);
        const auto *before=transform::Provider::current;
        if(optimized) {
            const transform::Scope nested{owner,lease,&journal,entry,component};
            require(!before || transform::Provider::current!=before,"Nested owner reused the outer scope");
        }
        require(transform::Provider::current==before,"Nested owner did not restore the scope");
        Count count(result);
        native_object_tick_detail::Trace<State> trace;
        native_object_motion_tail::transform::Component<0x1d8ed0u,State,decltype(child)> routine(
            s,&cursor,kind==Kind::instruction_trace?&trace:nullptr,child);
        routine.load();
        const auto saved=_mm_getcsr();
        const Word arithmetic=0x1f80u|((seed%4u)<<13u)|((seed&4u)?0x8040u:0u)|((seed*37u)&0x3fu);
        _mm_setcsr(arithmetic);
        try {routine.run();}catch(const std::exception& fault){result.error=fault.what();}
        result.events=trace.events.size();
        result.after=Registers::capture(s);
        _mm_setcsr(saved);
        require(result.after.mxcsr==arithmetic,"Bitwise transform changed floating-point state");
        result.cursor=cursor;
    }
    require(!transform::Provider::current && !journal,"Private placement escaped its stack or owner");
    result.writes=serial.load()-start;
    dirty.drain([&](Word page){result.dirty.push_back(page);});
    if(kind==Kind::observer)source_runtime_unregister_write_observer(bank,&result);
    if(kind==Kind::guard)source_runtime_unregister_write_guard(bank,&result);
    source_runtime_unregister_write_observer(bank,&journal);
    std::memcpy(result.memory.data(),bank.view(base,split-base).data(),split-base);
    if(resume<base+bytes)std::memcpy(result.memory.data()+(resume-base),
        bank.view(resume,base+bytes-resume).data(),base+bytes-resume);
    return result;
}
}

int main()try {
    const bool reference=std::getenv("HALO2_REFERENCE_PRESENTED_TRANSFORM") ||
                         std::getenv("HALO2_REFERENCE_WRITE_DISPATCH") ||
                         std::getenv("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS") ||
                         std::getenv("HALO2_REFERENCE_SCALAR_VECTOR_READS");
    unsigned cases{},accepted{};
    for(unsigned n=0;n<unsigned(Kind::end);++n)for(unsigned seed=0;seed<32;++seed) {
        const auto mode=Kind(n);
        const auto original=run(seed,mode,false);
        const auto actual=run(seed,mode,true);
        const bool fast=!reference && (mode==Kind::ordinary || mode==Kind::child_fault);
        require(actual.direct==unsigned(fast),"Unexpected transform admission");
        require(actual.child.same(original.child) && actual.after.same(original.after) &&
                actual.calls==original.calls && actual.cursor==original.cursor,"Component ABI changed");
        require(actual.callbacks==original.callbacks && actual.events==original.events &&
                actual.writes==original.writes && actual.stores==original.stores &&
                actual.dirty==original.dirty && actual.memory==original.memory,
                "Store order, serial, dirty pages or bytes changed");
        const bool failed=mode==Kind::missing || mode==Kind::child_fault;
        require(actual.error==original.error && failed==!actual.error.empty(),"Failure boundary changed");
        require(actual.calls==unsigned(mode!=Kind::missing),"Component child count changed");
        if(mode==Kind::ordinary)require(actual.writes==21,"Lost scalar or vector store count");
        if(mode==Kind::backing_guard || mode==Kind::observer)
            require(actual.callbacks==21,"Lost guarded stack stores");
        if(mode==Kind::instruction_trace)require(actual.events>20,"Lost ordered trace");
        if(mode==Kind::store_trace)require(actual.stores.size()==21,"Lost store observer");
        accepted+=actual.direct;++cases;
    }
    std::cout<<cases<<" presented transform comparisons, "<<accepted<<" direct\n";
    return 0;
}catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
