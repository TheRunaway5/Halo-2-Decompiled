#include "rendering/native_tu15_display_cache_kernel.hpp"
#include "physics/runtime/native_tu15_frame_cache_clock.hpp"
#include "physics/runtime/native_tu15_physical_pressure_abi.hpp"
#include "physics/runtime/native_tu15_resource_busy_abi.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include <random>
#include <iostream>

namespace {
using namespace halo2;
namespace cache=native_display_cache;
using State=cache::State;
using Registers=native_object_tick_detail::Registers<State>;
using Word=std::uint32_t;
namespace reference {
using namespace halo2::physics_world_runtime_detail;
Word selected(Word address,SourcePhysicsContactImage) {return address;} // authenticated in extraction
void dispatch(WorldState&,Word,Word,bool);
#include "cache_reference.inc"
void dispatch(WorldState& state,Word target,Word site,bool tail) {
    if (target!=0x12fcb0u || site!=0x1404b6u || tail)
        throw std::runtime_error("unexpected resource callback");
    run_12fcb0(state);
}
}

constexpr Word top=0x600e8000u,manager=0x24010000u,pool=manager+0x100u,bitmap=pool+0x80,rows=pool+0x100;
enum class Mode {source, native, adapter};
enum class Policy {regular, trace, stale, observe, bank_watch, receipt, short_stack, overlap, bad, child,
                   bound, unbound, shared, repeated, excessive};

struct Result {
    Registers regs{};
    SourceRuntimeMemory::Checkpoint storage;
    std::uint64_t writes{};
    std::uint64_t callbacks{},queries{};
    Word cursor{};
};
Result run(Word seed,bool pressure,Mode mode,Policy policy=Policy::regular) {
    std::mt19937 rng(seed);
    SourceRuntimeMemory bank;
    auto map=[&](Word address,Word size) {
        bank.mount(address,std::vector<std::byte>(size,std::byte{0x58}),
            SourceRuntimeMemory::Access::ReadWrite,"cache fixture");
    };
    auto put=[&](Word address,const auto& value) {bank.write(address,std::as_bytes(std::span(&value,1)));};
    map(top-128,256);
    map(manager,0x1200);
    if (seed&2u) {
        map(0x4f2d20,0x2a);
        map(0x4f2d4a,1);
        map(0x4f2d4c,0x14);
    } else map(0x4f2d20,64);
    for (Word offset:{0x4ef1c0u,0x456914u,0x474da1u}) map(offset,4);
    if (seed&1) {
        for (Word at:cache::BiasInput::addresses) map(at,4);
    } else map(0x46a0cc,0x400);
    put(0x4f2d28,pool); put(0x4f2d34,manager);
    const Word enabled=seed%19 ? 1 : 0;
    put(0x474da1,enabled);
    put(0x4f2d4a,std::uint8_t(seed%7==6));
    const Word pressure_input=seed%7==1 ? ~0u : seed%39;
    put(0x4ef1c0,pressure_input);
    put(0x46a2bc,0.98f); put(0x46a140,0.78f);
    put(0x46a0cc,0.2f); put(0x456914,0.35f); put(0x46a22c,0.55f);
    put(0x46a12c,0.125f); put(0x46a444,0.0625f); put(0x46a18c,0.03125f);
    put(0x46a11c,1.5f);
    const auto bias=(seed%23==0) ? 0x7f800006u : std::bit_cast<Word>(float(int(rng()%51)-12)/20);
    put(0x4f2d4c,bias);
    const auto high=seed%23==5 ? 0xffffffffu : seed%101;
    put(pool+0x29,std::uint8_t(seed%9==2 ? 0 : 0xc1));
    put(pool+0x24,32u); put(pool+0x38,high);
    put(pool+0x44,rows); put(pool+0x48,bitmap);
    const Word epoch=seed%4==0 ? 0xffffffffu : Word(rng());
    const Word capacity=seed%17==2 ? ~0u : seed%17==10 ? 0 : Word(20+rng()%140);
    put(manager+0x24,0u); put(manager+0x30,capacity); put(manager+0x38,epoch); put(manager+0x64,pool);
    for (Word i=0;i<4;++i) {
        Word mask=pressure && seed%7 ? Word(rng()) : 0;
        if (i==high/32 && high%32) mask|=~Word{}<<(high%32);
        put(bitmap+4*i,mask);
    }
    for (Word i=0;i<101;++i) {
        put(rows+32*i,std::uint16_t(rng()));
        put(rows+32*i+4,Word(seed%11 ? rng()%7 : rng()));
        put(rows+32*i+20,epoch+Word(rng()%16)-10u);
    }
    if (policy==Policy::child || policy==Policy::bad || policy==Policy::overlap) {
        put(pool+0x29,std::uint8_t{1}); put(0x4ef1c0,25u);
        put(pool+0x38,1u); put(bitmap,1u);
        put(manager+0x30,20u); put(manager+0x38,22u); put(manager+0x24,0x123450u);
        put(rows+20,3u);
        if (policy==Policy::bad) put(pool+0x48,0xfffffffdu);
        if (policy==Policy::overlap) put(pool+0x48,top-12);
    }
    if (policy>=Policy::bound) {
        constexpr Word records=0x25000000u,device=records+0x800u,table=records+0x900u;
        map(records,0x1000);
        map(0x411568,4);
        put(0x4f2d24,table); put(table+0x44,records);
        put(0x411568,device); put(device+0x30,device+0x40);
        put(device+0x40,seed%3 ? 40u : 0xfffffffdu); put(device+0x2c,62u);
        put(0x4f2d49,std::uint8_t(seed%2));
        put(pool+0x38,policy==Policy::excessive ? 33u : 3u+seed%5);
        put(bitmap,~0u); put(bitmap+4,1u);
        put(manager+0x24,0x12fcb0u); put(manager+0x38,55u); put(manager+0x30,120u);
        for (Word i=0;i<33;++i) {
            const Word p=records+40*i, test=policy==Policy::bound?(seed+i)%11u:0u;
            put(rows+32*i+20,test==10 ? 52u : 3u);
            put(p+2,std::uint8_t(test==1 ? 1 : test==2 ? 2 : 0));
            put(p+3,std::uint8_t(test!=3));
            put(p+12,test==4 ? ~0u : 0u);
            put(p+20,test==5 ? 0x780000u : 0x40001u);
            put(p+28,test==6 ? 59u : test==7 ? 21u : 0u);
        }
        if (policy==Policy::bound && (seed%11==8 || seed%11==9)) {
            put(records+20,0x50000u);
            put(records+40,seed%11==9 ? table+8 : 0u);
            put(table+8,0x780000u);
        }
        if (policy==Policy::shared) {
            put(records+20,0x50000u); put(records+40,table+8); put(table+8,0u); put(table+16,0u);
        }
        if (policy==Policy::repeated) {
            put(records+40+28,21u); put(device+0x30,records+28);
        }
    }
    Result result;
    SourcePhysicsWorldRuntimeServices services;
    // The authenticated reference executes the real page and resource entries.
    // Count those entries independently of the cache decision code.
    services.instruction=[&](Word pc){
        result.cursor=pc;
        if (mode==Mode::source) {
            result.callbacks+=pc==0x12fcb0u;
            result.queries+=pc==0x4057f0u;
        }
    };
    constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
    bool trace=policy==Policy::trace;
    services.instruction_cursor={&result.cursor,&trace,nullptr,sites,std::this_thread::get_id(),
        &services.instruction.target_type(),true};
    SourcePhysicsContactRecordObserver observer;
    if (policy==Policy::observe) observer=[](const auto&){throw std::runtime_error("observed native store");};
    State state(bank,observer,services,SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto& value:abi.gp) value=rng();
    abi.gp[4]=top; abi.eflags=(rng()&0x8d5u)|2u;
    state.load(abi);
    for (auto& reg:state.xmm) reg=_mm_castsi128_ps(_mm_set1_epi32(int(rng())));
    if (policy==Policy::stale) services.instruction=[&](Word pc){result.cursor=pc;};
    if (policy==Policy::bank_watch)
        source_runtime_register_write_observer(bank,&result,[](Word,std::size_t){throw std::runtime_error("unexpected bank update");});
    const auto mxcsr=_mm_getcsr();
    _mm_setcsr(0x1f80u | ((seed%4)<<13));
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    const cache::Owner owner{bank,serial,&policy,result.cursor,top-(policy==Policy::short_stack ? 16u : 128u),top,
        [](const void* p,Word,std::size_t) noexcept {return *static_cast<const Policy*>(p)!=Policy::receipt;}};
    if (mode==Mode::native) {
        const auto before=Registers::capture(state);
        const auto snapshot=bank.checkpoint();
        const auto previous=native_resource_busy_detail::activity();
        cache::Scope scope(owner,policy==Policy::unbound ? nullptr : &services);
        const auto* service=cache::Services::current;
        const bool accepted=(pressure ? service->pressure : service->cleanup)(owner,state);
        const auto& activity=native_resource_busy_detail::activity();
        result.callbacks=activity.callbacks-previous.callbacks;
        result.queries=activity.queries-previous.queries;
        if (activity.reference_queries!=previous.reference_queries ||
            (!accepted && (result.callbacks || result.queries)))
            throw std::runtime_error("speculative cache checks changed resource activity");
        if (accepted!=(policy==Policy::regular || policy==Policy::bound))
            throw std::runtime_error("cache admission, policy "+std::to_string(int(policy)));
        if (!accepted && (serial.load() || !before.same(Registers::capture(state)) ||
                          bank.checkpoint()!=snapshot || result.cursor))
            throw std::runtime_error("refusal changed cache state");
    } else if (pressure) {
        state.push(0x12f13bu,0x12f140u);
        if (mode==Mode::source) reference::run_12edf0(state);
        else if (!native_physical_pressure_detail::run(state,reference::dispatch))
            throw std::runtime_error("adapter admission");
    } else {
        state.push(0x12f115u,0x12f11au);
        reference::run_12ef60(state);
    }
    result.regs=Registers::capture(state);
    _mm_setcsr(mxcsr);
    if (policy==Policy::bank_watch) source_runtime_unregister_write_observer(bank,&result);
    result.writes=serial.load();
    result.storage=bank.checkpoint();
    return result;
}

// The 33B595 transcript may be the sole admitted policy change. Writes
// still run with publication, other bindings and foreign callers excluded.
void test_clock() {
    constexpr Word pressure=0x4ef1c0u, deadline=0x4f2d50u, epoch=0x4f2d58u;
    SourceRuntimeMemory command,display;
    const auto mount=[&](Word address,Word extent) {
        command.mount(address,std::vector<std::byte>(extent),SourceRuntimeMemory::Access::ReadWrite,"clock");
    };
    mount(manager,0x70); mount(pressure,4); mount(0x4f2d34,4); mount(deadline,12);
    command.write(0x4f2d34,std::as_bytes(std::span(&manager,1)));
    display.restore(command.checkpoint());
    const std::array ranges{cache::Range{manager+0x38,4},cache::Range{epoch,4},
                            cache::Range{deadline,4},cache::Range{deadline+4,4},cache::Range{manager+0x4c,1}};
    SourceTextureScheduleTu15 clock;
    unsigned samples=0;
    const auto exercise=[&](SourceRuntimeMemory& bank,bool replay) {
        SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        Word cursor{};
        const cache::Owner owner{bank,serial,&cursor,cursor,0,top,nullptr};
        auto allowed=[&]{return bool(cache::ClockAccess::writes(owner,ranges));};
        auto run=[&] {
            if (source_execution_inputs(bank)->replaying()!=replay)
                throw std::runtime_error("unexpected texture recording mode");
            const Word now=Word(source_execution_input(bank,SourceExecutionInputKind::Milliseconds,0,
                [&]{return ++samples;}));
            if (cache::Window(bank,std::span(ranges).first(1),serial))
                throw std::runtime_error("generic window crossed clock policy");
            {
                SourceRuntimePolicyChange change(bank);
                if (allowed()) throw std::runtime_error("second change ignored");
            }
            bool other=false;
            std::thread([&]{other=allowed();}).join();
            if (other) throw std::runtime_error("foreign clock accepted");
            for (bool observe:{false,true}) {
                auto watch=[](Word,std::size_t){throw std::runtime_error("unexpected clock access");};
                if (observe) source_runtime_register_write_observer(bank,&other,watch);
                else source_runtime_register_write_guard(bank,&other,watch);
                if (allowed()) throw std::runtime_error("clock bypassed active observer or guard");
                if (observe) source_runtime_unregister_write_observer(bank,&other);
                else source_runtime_unregister_write_guard(bank,&other);
            }
            {
                auto window=cache::ClockAccess::writes(owner,ranges);
                if (!window) throw std::runtime_error("sole clock admission refused");
                try {
                    SourceRuntimePolicyChange change(bank);
                    throw std::runtime_error("policy change during cache write");
                } catch(const std::logic_error&) {}
                cache::store(window,manager+0x38,now);
                cache::store(window,epoch,now);
                cache::store(window,deadline,now+200u);
                cache::store(window,deadline+4,0u);
                if (window.store(manager+0x4c,std::as_bytes(std::span(&now,1))) ||
                    window.store(manager+0x4d,std::as_bytes(std::span(&now,1)).first(1)) ||
                    window.store(manager+0x4c,{}))
                    throw std::runtime_error("cache window exceeded the retry byte");
                cache::store(window,manager+0x4c,std::uint8_t(now));
            }
            try {
                SourceRuntimePolicyHold hold(bank);
                throw std::runtime_error("clock admission lost on close");
            } catch (const std::logic_error&) {}
        };
        if (replay) clock.publish().consume(bank,run);
        else clock.capture(bank,run);
        if (serial.load()!=5 || source_execution_inputs(bank) || !allowed())
            throw std::runtime_error("cache publication or serial accounting leaked");
        { SourceRuntimePolicyHold hold(bank); }
        try {
            clock.capture(bank,[&]{
                auto window=cache::ClockAccess::writes(owner,ranges);
                if (!window) throw std::runtime_error("later admission refused");
                throw 1;
            });
        } catch (int) {}
        if (source_execution_inputs(bank) || !allowed()) throw std::runtime_error("clock unwind");
        SourceExecutionInputs stranger(2);
        SourceExecutionInputBinding binding(bank,stranger);
        if (allowed() || SourceTextureScheduleTu15::samples_host_clock(bank))
            throw std::runtime_error("unrelated recording accepted");
    };
    exercise(command,false);
    exercise(display,true);
    if (samples!=1 || command.checkpoint()!=display.checkpoint() || clock.publish().size())
        throw std::runtime_error("clock sample or storage diverged");

    // One shared startup update followed by independent command and
    // display caches. The comparison clock advances on command only.
    native_frame_cache_clock::Samples serial,isolated;
    unsigned recorded=0,consumed=0;
    const auto sample=[&](SourceRuntimeMemory& bank,auto& provider) {
        return Word(source_execution_input(bank,SourceExecutionInputKind::Milliseconds,0,[&] {
            return provider.sample([]() -> Word {
                throw std::runtime_error("uncontrolled comparison clock");
            });
        }));
    };
    Word due=0;
    std::vector<Word> expected;
    for (Word step=0;step<380;++step) {
        const Word tick=1+step*1000/30;
        const bool second=tick>due;
        if(second) due=tick+200;
        const auto compare=[&] {
            if(!SourceTextureScheduleTu15::samples_host_clock(command))
                throw std::runtime_error("command clock not admitted");
            isolated.at_step([&] {
                for(unsigned n=0;n<1u+second;++n) {
                    if(sample(command,isolated)!=tick)throw std::runtime_error("command sample changed");
                    if(step)expected.push_back(tick);
                }
            });
        };
        serial.at_step([&] {
            for(unsigned n=0;n<1u+second;++n)
                if(sample(command,serial)!=tick)throw std::runtime_error("serial sample changed");
        });
        if(!step)compare();
        else {
            clock.capture(command,compare);
            ++recorded;
        }
    }
    // Consume a skipped prefix as a single packet. Replay must not
    // sample the host or advance either comparison clock.
    unsigned at=0;
    Word display_due=201;
    clock.publish().consume(display,[&] {
        if(SourceTextureScheduleTu15::samples_host_clock(display))
            throw std::runtime_error("display took command clock");
        const Word now=sample(display,isolated);
        if(now!=expected.at(at++))throw std::runtime_error("display sample changed");
        if(now>display_due) {
            const Word base=sample(display,isolated);
            if(base!=expected.at(at++))throw std::runtime_error("second display sample changed");
            display_due=base+200;
        }
        ++consumed;
    });
    if(consumed!=379 || recorded!=consumed || at!=433 || at!=expected.size() || due!=display_due)
        throw std::runtime_error("lost comparison clock steps");
    isolated.at_step([&] {
        if(sample(command,isolated)!=1+380*1000/30)throw std::runtime_error("replay advanced producer");
    });
}
}

int main() {
    test_clock();
    unsigned comparisons=0,refusals=0;
    for (bool pressure:{false,true}) {
        for (Word seed=0;seed<(pressure?4096u:2048u);++seed) {
            const auto policy=seed>=2048 ? Policy::bound : Policy::regular;
            auto source=run(seed,pressure,Mode::source,policy);
            for (auto mode:{Mode::native,Mode::adapter}) {
                if (!pressure && mode==Mode::adapter) continue;
                auto test=run(seed,pressure,mode,policy);
                if (mode==Mode::native && (source.callbacks!=test.callbacks || source.queries!=test.queries))
                    throw std::runtime_error("cache resource activity differs from TU1.5 entries");
                if (!source.regs.same(test.regs) || source.writes!=test.writes ||
                    source.cursor!=test.cursor || source.storage!=test.storage) {
                    std::cerr<<"pressure="<<pressure<<" seed="<<seed<<" mode="<<int(mode)
                        <<" writes="<<source.writes<<'/'<<test.writes<<" cursor="<<std::hex<<source.cursor
                        <<'/'<<test.cursor<<" flags="<<source.regs.flags.bits()<<'/'<<test.regs.flags.bits()
                        <<" mxcsr="<<source.regs.mxcsr<<'/'<<test.regs.mxcsr<<" storage="<<(source.storage==test.storage)<<'\n';
                    for (Word i=0;i<8;++i) if (source.regs.gp[i]!=test.regs.gp[i])
                        std::cerr<<"R"<<i<<' '<<source.regs.gp[i]<<" vs "<<test.regs.gp[i]<<'\n';
                    return 1;
                }
                ++comparisons;
            }
        }
        if (pressure)
            for (auto policy:{Policy::unbound,Policy::shared,Policy::repeated,Policy::excessive}) {
                run(1,true,Mode::native,policy);
                ++refusals;
            }
        for (auto policy:{Policy::trace,Policy::stale,Policy::observe,Policy::bank_watch,Policy::receipt,
                         Policy::short_stack,Policy::overlap,Policy::bad,Policy::child})
            for (Word seed=0;seed<16;++seed) {
                run(seed,pressure,Mode::native,policy);
                ++refusals;
            }
    }
    std::cout<<comparisons<<" cache comparisons and "<<refusals<<" unchanged refusals\n";
}
