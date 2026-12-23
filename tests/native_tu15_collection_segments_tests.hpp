#pragma once
#include "physics/runtime/native_tu15_closest_segments_source_owner.hpp"
#include <iostream>
#include <random>
#include <set>
#include <thread>

namespace collection_segment_tests {
using namespace halo2;
namespace segments=native_collection_segments;
namespace owner=native_closest_segments_owner_detail;
using Serial=SourceRuntimeWriteSerial;
using Scope=native_collection_exchange::Scope;
using Word=std::uint32_t;
using Abi=SourcePhysicsWorldRuntimeAbi;
using Event=SourcePhysicsContactRecordStore;
struct State : physics_world_runtime_detail::WorldState {
    using WorldState::WorldState;
    bool selected_observation_pcs=true;
};
using Registers=native_world_leaves_detail::Registers<State>;
constexpr Word stack=0x600fe000u,entry=stack+0x410u,output=stack+0x900u;
constexpr Word points=stack+0x600u;
void check(bool ok,const char *message){if(!ok)throw std::runtime_error(message);}
struct Receipts {
    mutable unsigned checks{};
    Word anchor{};
    bool anchors(Word address,std::size_t bytes) const {++checks;return anchor-address<bytes;}
};
struct Seed {
    std::array<std::byte,8192> data;
    Abi abi{};
    void put(Word p,Word bits){std::memcpy(data.data()+(p-stack),&bits,4);}
    void argument(unsigned n,Word p){put(abi.gp[4]+4+4*n,p);}
    explicit Seed(unsigned i) {
        std::mt19937 random(0x312620u+i);
        for(auto &v:data)v=std::byte(random());
        for(auto &v:abi.gp)v=random();
        for(auto &v:abi.xmm)for(auto &w:v)w=random();
        abi.gp[4]=entry+(i%16u);
        abi.eflags=0x202u|(random()&0xcd5u);
        abi.floating_point=SourcePhysicsFactoryFloatingPoint{
            std::uint16_t(0x37fu|((i%4u)<<10u)),0x1f80u|(((i/4u)%4u)<<13u)|((i&16u)?0x8040u:0u)};
        abi.x87_depth=i%7u;abi.x87_status=0x4100u|(((i/2u)%8u)<<11u);
        for(unsigned n=0;n<abi.x87_depth;++n)abi.x87[n]=n%2?-1.234567890123456789L:9.876543210987654321L;
        for(unsigned v=0;v<4;++v) {
            const auto p=points+16*v;
            argument(v,p);
            for(unsigned n=0;n<4;++n) {
                constexpr Word special[]{0u,0x80000000u,1u,0x80000001u,0x007fffffu,0x00800000u,
                    0x7f7fffffu,0xff7fffffu,0x7f800000u,0xff800000u,0x7fc12345u,0xffc23456u,
                    0x7f812345u,0xff823456u,0x3f800000u,0xbf800000u};
                auto bits=std::bit_cast<Word>(float(int(random()%65u)-32)/8.0f);
                if(i<32u)bits=std::bit_cast<Word>(v==1&&n==0?1.0f:v==2&&n==0?float(int(i%7u)-3):
                                                  v==2&&n==1?1.0f:v==3&&n==1?float(i%3u):0.0f);
                if(i>=768u)bits=special[random()%std::size(special)];
                put(p+4*n,bits);
            }
        }
        argument(4,output);
    }
};
struct Fixture {
    SourceRuntimeMemory bank;
    Receipts receipts;
    SourcePhysicsWorldRuntimeServices services;
    SourcePhysicsContactRecordObserver observer;
    Word cursor{};
    bool trace{};
    std::array<Word,3> sites{0x38846eu,0x21f590u,0x33b595u};
    State state;
    Serial serial;
    const auto &setup(const Seed &seed) {
        bank.mount(stack,seed.data,SourceRuntimeMemory::Access::ReadWrite,"segment stack");
        std::array<std::byte,4096> constants{};
        const Word one=0x3f800000u,epsilon=0x35800000u;
        std::memcpy(constants.data()+0xd0u,&one,4);std::memcpy(constants.data()+0x25cu,&epsilon,4);
        for(unsigned offset:{0xd0u,0xe8u,0x25cu})
            bank.mount(0x46a000u+offset,std::span(constants).subspan(offset,4),
                       SourceRuntimeMemory::Access::ReadOnly,"segment constant");
        services.instruction=[this](auto pc){cursor=pc;};
        services.instruction_cursor={&cursor,&trace,nullptr,sites,std::this_thread::get_id(),
            &services.instruction.target_type(),true,true};
        return services;
    }
    Fixture(const Seed &seed):state(bank,observer,setup(seed),SourcePhysicsContactImage::TitleUpdate15),
        serial(bank,Serial::Visibility::CallBoundary){state.load(seed.abi);}
    void refuse() {
        const auto previous=serial.load();
        const auto old=Registers::capture(state);
        const auto old_pc=cursor;
        check(!segments::run(state),"unexpected direct segment admission");
        check(previous==serial.load() && old_pc==cursor && old.same(Registers::capture(state)),
              "segment refusal changed state");
    }
    Registers run(const Seed &seed,bool direct,bool force_control,std::vector<Event> &events) {
        physics_step_detail::FpScope env(*seed.abi.floating_point);
        if(!direct) {
            observer=[&](const auto &e){events.push_back(e);};
            native_closest_segments_detail::run_private_owner(state);
        } else {
            Scope active(bank,serial,services,receipts);
            check(owner::admitted(state),"ordinary segment owner refused input");
            if(force_control) {
                refuse();check(owner::bridge(state),"segment fallback refused");
            } else {
                check(segments::run(state),"qualified segment call refused");
            }
        }
        return Registers::capture(state);
    }
};
struct OrderedStores {
    const std::vector<Event> &expected;
    unsigned count{};
    bool store(Word address,std::span<const std::byte> bytes) {
        const auto &e=expected.at(count++);
        return address==e.address && std::ranges::equal(bytes,e.written);
    }
};
// This diagnostic has no game-visible effects. As the mock receipt owner it
// can count ordinary callbacks outside a window without denying that window.
struct OrdinaryStores {
    Fixture &f;
    unsigned count{};
    explicit OrdinaryStores(Fixture &fixture):f(fixture) {
        source_runtime_register_write_observer(f.bank,&f.receipts,[this](auto,auto){++count;});
    }
    ~OrdinaryStores(){source_runtime_unregister_write_observer(f.bank,&f.receipts);}
};
void compare(const Seed &seed,bool force_control,bool ordered) {
    Fixture a(seed),b(seed);
    OrdinaryStores callbacks(b);
    std::vector<Event> events;
    const auto expected=a.run(seed,false,false,events);
    const auto actual=b.run(seed,true,force_control,events);
    check(a.serial.load()==events.size() && b.serial.load()==events.size(),"segment store serial differs");
    check(callbacks.count==(force_control?events.size():0),"segment ordinary store count differs");
    check(a.cursor==0x3128b1u && b.cursor==a.cursor,"segment cursor differs");
    check(expected.same(actual),"segment registers or floating-point environment differ");
    check(std::ranges::equal(a.bank.view(stack,seed.data.size()),b.bank.view(stack,seed.data.size())),
          "segment frame, argument or result bytes differ");
    if(ordered) {
        Fixture c(seed);
        physics_step_detail::FpScope env(*seed.abi.floating_point);
        OrderedStores writes{events};
        segments::Inputs inputs;
        check(segments::bind(c.bank,seed.abi.gp[4],&c.cursor,inputs),"segment plan failed");
        native_raw_x87_detail::Scope<State> fp{c.state};
        segments::Frame<State,OrderedStores> frame{c.state,inputs,{c.bank,writes},fp};
        segments::Data d;
        native_tu15_closest_segments(frame,d);
        check(writes.count==events.size(),"segment ordered store count differs");
    }
}
void interruptions() {
    struct Stop {};
    struct Outcome {
        Registers registers;
        Word pc;
        unsigned kind;
        Word address{},eflags{},saved{};
    };
    for(unsigned i=0;i<48u;++i) {
        Seed seed{i};
        if(i<8u)seed.argument(i%4u,points+1u);
        else if(i<16u)seed.argument(4,output+4u);
        else if(i<24u)seed.argument(i%4u,stack+0x2000u);
        else if(i<32u)seed.argument(4,stack+0x1ff0u);
        Fixture ordinary(seed),candidate(seed);
        const auto run=[&](Fixture &f,bool active) {
            unsigned writes{};
            if(i>=32u)f.observer=[&](const Event &){if(++writes==i-31u)throw Stop{};};
            physics_step_detail::FpScope env(*seed.abi.floating_point);
            std::optional<Scope> binding;
            if(active)binding.emplace(f.bank,f.serial,f.services,f.receipts);
            try {
                if(!owner::bridge(f.state))throw std::logic_error("segment observer wrongly refused");
            } catch(const native_mopp_ray_caller_detail::AlignedLoadFault &e) {
                return Outcome{Registers::capture(f.state),f.cursor,1u,e.address,e.execution_eflags,e.saved_eflags};
            } catch(const std::out_of_range &) {
                return Outcome{Registers::capture(f.state),f.cursor,2u};
            } catch(const Stop &) {
                return Outcome{Registers::capture(f.state),f.cursor,3u};
            }
            throw std::logic_error("segment interruption not reached");
        };
        const auto a=run(ordinary,false),b=run(candidate,true);
        check(a.kind==(i<16u?1u:i<32u?2u:3u) && a.kind==b.kind && a.pc==b.pc &&
              a.address==b.address && a.eflags==b.eflags && a.saved==b.saved &&
              a.registers.same(b.registers),"segment interruption ABI differs");
        check(ordinary.serial.load()==candidate.serial.load() &&
              std::ranges::equal(ordinary.bank.view(stack,seed.data.size()),candidate.bank.view(stack,seed.data.size())),
              "segment interruption writes differ");
    }
}
void policy() {
    const Seed seed{3};
    Fixture f(seed),foreign(seed);
    f.refuse();
    Scope active(f.bank,f.serial,f.services,f.receipts);
    foreign.refuse();
    f.receipts.anchor=output+35u;f.refuse();f.receipts.anchor=0;
    f.trace=true;f.refuse();f.trace=false;
    f.state.selected_observation_pcs=false;f.refuse();f.state.selected_observation_pcs=true;
    f.observer=[](const auto &){throw std::runtime_error("observer during preflight");};
    f.refuse();f.observer={};
    {Serial every(f.bank);f.refuse();}
    {SourceRuntimePolicyHold hold(f.bank);f.refuse();}
    unsigned callbacks{};
    source_runtime_register_write_guard(f.bank,&callbacks,[&](auto,auto){++callbacks;});
    f.refuse();source_runtime_unregister_write_guard(f.bank,&callbacks);
    source_runtime_register_write_observer(f.bank,&callbacks,[&](auto,auto){++callbacks;});
    f.refuse();source_runtime_unregister_write_observer(f.bank,&callbacks);
    check(!callbacks,"segment preflight invoked policy callbacks");
    f.bank.release(stack);
    f.refuse();
    f.bank.mount(stack,seed.data,SourceRuntimeMemory::Access::ReadOnly,"rebound segment stack");
    f.refuse();
}
void verify() {
    const auto *ref=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");
    const bool control=segments::reference() || (ref && *ref);
    const auto count=control?64u:1024u;
    for(unsigned i=0;i<count;++i) {
        try{compare(Seed{i},control,!control);}
        catch(const std::exception &e){throw std::runtime_error("segment "+std::to_string(i)+" "+e.what());}
    }
    for(unsigned i=0;i<16;++i) {
        Seed seed{i};
        const Word scratch=((seed.abi.gp[4]-4u)&~15u)-48u;
        seed.argument(1,scratch+16u);compare(seed,true,false);
        seed.argument(1,points+16u);seed.argument(4,points+32u);compare(seed,true,false);
        seed.argument(4,scratch-16u);compare(seed,true,false);
        seed.argument(4,stack+0xff0u);compare(seed,true,false);
    }
    policy();interruptions();
    std::cout<<"PASS 312620 "<<count<<" "<<(control?"control":"direct")
             <<" cases, 64 alias/cross-page fallbacks, 48 interruptions\n";
}
} // namespace collection_segment_tests
