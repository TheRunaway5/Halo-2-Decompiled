#include "gameplay/weapons/native_tu15_frame_trigger_kernel.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
using namespace native_frame_trigger;
using Registers=native_object_tick_detail::Registers<State>;
namespace reference {
using namespace physics_world_runtime_detail;
#include "trigger_reference.inc"
}
enum class Test { regular,stale,short_record,scratch_alias,overlap,guard,observe,trace,receipt,small_stack,
                  replaced,watch,other_image,record_observer,foreign,unaligned };
constexpr Word top=0x600ee000u,pool=0x12000000u,headers=pool+0x100,body=pool+0x200,datum=0x83420003u;
constexpr std::array returns{0x103877u,0x1038f0u,0x103ce5u,0x103cf0u,0x103d63u};
struct Result {
    Registers regs;
    SourceRuntimeMemory::Checkpoint storage;
    std::uint64_t writes;
    Word cursor;
};

Result run(Word seed,bool direct,Test test=Test::regular) {
    std::mt19937 random(seed);
    SourceRuntimeMemory bank;
    auto mount=[&](Word at,Word size) {
        bank.mount(at,std::vector<std::byte>(size,std::byte{0xa5}),SourceRuntimeMemory::Access::ReadWrite,"trigger");
    };
    auto put=[&](Word at,const auto& value){bank.write(at,std::as_bytes(std::span(&value,1)));};
    mount(top-64,128);
    mount(pool,0x1000);
    mount(0x4ecbd0,4);
    put(0x4ecbd0,pool);
    put(pool+0x44,test==Test::scratch_alias?top-4-3*12:headers);
    put(headers+3*12,std::uint16_t(test==Test::stale ? 0x8341u : datum>>16));
    put(headers+3*12+6,std::uint16_t(test==Test::short_record?0x1a4:0x300));
    put(headers+3*12+8,test==Test::overlap ? top-4-0x1a4:body);
    for (Word i=0;i<2;++i) {
        const auto at=body+0x1a4u+i*0x34u;
        put(at+1,std::uint8_t(test==Test::regular ? ((seed/2)%3 ? random() : 1u) : 0u));
        put(at+4,std::uint8_t(random()));
    }
    Word cursor{};
    SourcePhysicsWorldRuntimeServices services;
    services.instruction=[&](Word pc){cursor=pc;};
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    bool trace=test==Test::trace;
    services.instruction_cursor={&cursor,&trace,nullptr,sites,std::this_thread::get_id(),
        &services.instruction.target_type(),true};
    SourcePhysicsContactRecordObserver observer;
    if (test==Test::record_observer) observer=[](const auto&){throw std::runtime_error("unexpected observation");};
    State state(bank,observer,services,test==Test::other_image ? SourcePhysicsContactImage::MapPack11 :
                SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto& value:abi.gp) value=random();
    abi.eflags=(random()&0x8d5u)|2u;
    abi.gp[0]=datum;
    const auto index=seed%4<2?seed%2:seed%4==2?2u:random()&0xffffu;
    abi.gp[1]=(abi.gp[1]&0xffff0000u)|(test==Test::regular?index:0u);
    abi.gp[4]=top+(test==Test::unaligned);
    state.load(abi);
    for (auto& value:state.xmm) value=_mm_castsi128_ps(_mm_set1_epi32(int(random())));
    if (test==Test::replaced) services.instruction=[&](Word pc){cursor=pc;};
    auto fail=[](Word,std::size_t){throw std::runtime_error("unexpected mutable access");};
    if (test==Test::observe) source_runtime_register_write_observer(bank,&fail,fail);
    if (test==Test::guard) source_runtime_register_write_guard(bank,&fail,fail);
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> observed;
    if (test==Test::watch) observed.emplace(bank);
    const Owner owner{bank,serial,&test,cursor,top-(test==Test::small_stack?2u:64u),top+32u,
        [](const void* test,Word at,std::size_t) noexcept {
            return *static_cast<const Test*>(test)!=Test::receipt || at==top-4;
        }};
    const auto resume=returns[seed%returns.size()];
    if (direct) {
        const auto before=Registers::capture(state);
        const auto snapshot=bank.checkpoint();
        bool accepted=false;
        {
            Scope scope(owner);
            const auto call=[&]{accepted=Provider::release(state,resume);};
            if (test==Test::foreign) std::thread(call).join();
            else call();
        }
        if (Provider::current || accepted!=(test==Test::regular))
            throw std::runtime_error("wrong trigger admission "+std::to_string(int(test)));
        if (!accepted && (serial.load() || cursor || !before.same(Registers::capture(state)) ||
                          snapshot!=bank.checkpoint()))
            throw std::runtime_error("trigger refusal changed state");
    } else {
        state.push(resume-5,resume);
        reference::run_108040(state);
    }
    if (test==Test::guard) source_runtime_unregister_write_guard(bank,&fail);
    if (test==Test::observe) source_runtime_unregister_write_observer(bank,&fail);
    return {Registers::capture(state),bank.checkpoint(),serial.load(),cursor};
}
}

int main() {
    unsigned refusals=0;
    for (Word seed=0;seed<8192;++seed) {
        const auto reference=run(seed,false);
        const auto native=run(seed,true);
        if (!reference.regs.same(native.regs) || reference.writes!=native.writes ||
            reference.storage!=native.storage || reference.cursor!=native.cursor) {
            std::cerr<<"trigger mismatch at "<<seed<<'\n';
            return 1;
        }
    }
    for (unsigned test=1;test<=unsigned(Test::unaligned);++test)
        for (Word seed=0;seed<20;++seed) {
            run(seed,true,Test(test));
            ++refusals;
        }
    std::cout<<"8192 direct trigger calls, "<<refusals<<" unchanged refusals\n";
}
