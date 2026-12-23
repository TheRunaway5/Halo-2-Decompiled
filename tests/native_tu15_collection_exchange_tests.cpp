// Policy and write-serial coverage for the two unobserved 304350 blocks.
// The generated-body harness separately checks the ABI and ordered accesses.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
#include "native_tu15_collection_segments_tests.hpp"
#include "native_tu15_collection_mopp_tests.hpp"
#endif
#include <iostream>
#include <thread>

namespace {
using namespace halo2;
namespace leaves=native_world_leaves_detail;
namespace records=native_collection_exchange;
using State=physics_world_runtime_detail::WorldState;
using Serial=SourceRuntimeWriteSerial;
constexpr std::uint32_t stack=0x600fe000u,base=stack+0x200u,first=stack+0xf80u,best=first+0x80u;
void check(bool value,const char *message){if(!value)throw std::runtime_error(message);}

struct Receipts {
    std::uint32_t anchor{};
    bool anchors(std::uint32_t address,std::size_t size) const {return anchor-address<size;}
};
struct Children {
    std::function<void(State&)> update;
    void (*reserve)(State &)=[](auto &){throw std::runtime_error("unexpected collection growth");};
};
struct Fixture {
    SourceRuntimeMemory bank;
    Receipts receipts;
    SourcePhysicsWorldRuntimeServices services;
    SourcePhysicsContactRecordObserver observer;
    std::uint32_t cursor{};
    bool trace{};
    std::array<std::uint32_t,3> sites{0x38846eu,0x21f590u,0x33b595u};
    State state;
    leaves::Port<State> port;
    Children children;
    leaves::CollectionAgentAbi<State,Children> frame;
    Serial serial;

    const auto &setup() {
        std::array<std::byte,8192> data{};
        for(unsigned i=0;i<data.size();++i)data[i]=std::byte((i*37u+11u)&255u);
        bank.mount(stack,data,SourceRuntimeMemory::Access::ReadWrite,"collection call stack");
        physics_step_detail::w(bank,{},0,base+0x110u,4,first);
        physics_step_detail::w(bank,{},0,base+0x114u,4,1);
        physics_step_detail::w(bank,{},0,base+0x118u,4,4);
        services.instruction=[this](auto pc){cursor=pc;};
        services.instruction_cursor={&cursor,&trace,nullptr,sites,std::this_thread::get_id(),
            &services.instruction.target_type(),true,false};
        return services;
    }
    State &initialize() {
        SourcePhysicsWorldRuntimeAbi input{};
        input.gp[leaves::esp]=base;input.gp[leaves::ebp]=stack+0x800u;input.gp[leaves::esi]=0x12345678u;
        state.load(input);
        return state;
    }
    Fixture():state(bank,observer,setup(),SourcePhysicsContactImage::TitleUpdate15),
        port(initialize(),{&cursor,{}},nullptr),frame(port,children,base,stack+0x800u),
        serial(bank,Serial::Visibility::CallBoundary){}

    void run(bool grouped) {
        frame.append_record();
        check(serial.load()==27 && cursor==0x303f46u,"append lost store count or continuation");
        state.fp.push(1.0L);
        const auto result=frame.try_exchange(first,best);
        check(bool(result)==grouped,"unexpected exchange admission");
        if(!result) {
            leaves::Memory<decltype(port),decltype(frame)> memory{port,frame};
            leaves::logic::collection_agent::swap_records(memory,frame.local,first,best);
        }
        port.publish(cursor);
        check(serial.load()==68 && cursor==0x30484eu,"exchange lost store count or continuation");
    }
    void refuses() {
        const auto previous=serial.load();
        const auto fail=[](auto &...){throw std::runtime_error("refused block executed");};
        check(!records::Scope::append(port,base,fail),"unexpected append admission");
        state.fp.push(1.0L);
        records::Scope::exchange(port,first,best,frame.local.swapped_key,frame.local.sort_offset,fail);
        state.fp.pop();
        check(previous==serial.load() && !cursor,"refusal changed serial or cursor");
    }
};

namespace update {
using Packet=NativeTu15CollectionInputs;
using Word=std::uint32_t;
using Snapshot=leaves::Registers<State>;
constexpr Word receiver=0x12345678u;
Packet initialize(Fixture &f,unsigned sample) {
    const auto bp=base+0x330u+4u*(sample&3u);
    f.port.gp[leaves::ebp]=bp;
    auto &local=f.frame.local;
    local.body_a=bp+8u;local.body_b=bp+12u;local.input=bp+16u;local.output=bp+20u;
    Packet a{bp+4u,receiver,sample*0x1010101u,stack+0x900u+sample%10u*17u,
             0x79200000u+sample,0x80200000u+sample};
    auto put=[&](Word address,Word value){physics_step_detail::w(f.bank,{},0,address,4,value);};
    const Word shape=stack+0xb00u+sample%32u*16u;
    put(a.stack+4,a.body_a);put(a.stack+8,a.body_b);
    put(a.stack+12,a.input);put(a.stack+16,a.output);
    put(a.body_b,shape);put(a.body_b+4,0x20010003u*sample);
    put(a.body_b+8,~sample);put(shape+12,0x60422000u+sample);
    f.port.flags.load(0x202u|(sample&0x8d5u));
    return a;
}

using Scope=records::Scope;
using Mode=Scope::TraversalCalls;
void refusals() {
    Fixture f;
    const auto pristine=initialize(f,7);
    const auto reject=[&](const Packet &a,Mode mode=Mode::world) {
        Scope scope(f.bank,f.serial,f.services,f.receipts,Scope::Access::collection,mode);
        scope.bind(a);
        const auto before=f.serial.load();
        const auto gp=f.port.gp;
        const auto flags=f.port.flags.bits();
        check(!f.frame.try_update_children(),"admitted changed collection data");
        check(before==f.serial.load() && f.cursor==0 && gp==f.port.gp && flags==f.port.flags.bits(),
              "child preflight changed registers or wrote a prefix");
    };
    reject(pristine,Mode::routed);
    for(auto field:{&Packet::stack,&Packet::receiver,&Packet::body_a,&Packet::body_b,
                    &Packet::input,&Packet::output}) {
        auto a=pristine;
        ++(a.*field);
        reject(a);
    }
    f.receipts.anchor=base-5u;reject(pristine);
    f.receipts.anchor=base+0x3fu;reject(pristine);
    f.receipts.anchor=0;
    f.trace=true;reject(pristine);f.trace=false;
    f.observer=[](const auto&){throw std::logic_error("preflight invoked store observer");};
    reject(pristine);f.observer={};
    unsigned observed{};
    source_runtime_register_write_guard(f.bank,&observed,[&](auto,auto){++observed;});
    reject(pristine);
    source_runtime_unregister_write_guard(f.bank,&observed);
    source_runtime_register_write_observer(f.bank,&observed,[&](auto,auto){++observed;});
    reject(pristine);
    source_runtime_unregister_write_observer(f.bank,&observed);
    check(!observed,"child preflight called an observer");
    for(Word at:{base-20u,base+0x30u,stack+0xffau,0xfffffffau}) {
        auto a=pristine;
        a.body_b=at;
        physics_step_detail::w(f.bank,{},0,a.stack+8,4,at);
        if(at<stack+0xffau)physics_step_detail::w(f.bank,{},0,at,4,stack+0xb00u);
        reject(a);
    }
    physics_step_detail::w(f.bank,{},0,pristine.stack+8,4,pristine.body_b);
    for(Word inner:{base-20u,base+0x30u,stack+0xffeu,0x40000u,0u}) {
        physics_step_detail::w(f.bank,{},0,pristine.body_b,4,inner-12u);
        reject(pristine);
    }
}

struct Stopped {};
struct Run {
    Snapshot child,exit;
    Word body{},cursor{};
    bool stopped{};
};
Run run(Fixture &f,unsigned sample,bool direct) {
    const auto a=initialize(f,sample);
    const auto serial=f.serial.load();
    Scope scope(f.bank,f.serial,f.services,f.receipts,Scope::Access::collection,Mode::world);
    if(direct)scope.bind(a);
    Run r;
    f.children.update=[&](State &s){
        check(f.cursor==0x3043dbu && s.gp[4]==base-20u && f.serial.load()==serial+9,
              "bad child cursor, stack, or serial");
        r.child=Snapshot::capture(s);
        // A real child may write through that same stack or stop after an
        // observed prefix. Do not reuse the entry packet after it returns.
        physics_step_detail::w(s.memory,{},0,a.stack+12,4,~a.input);
        s.gp[0]=0x12340000u+sample;
        s.flags.logic(sample,4);
        if(sample%3==0)throw Stopped{};
        s.gp[4]+=20;
    };
    try {
        if(direct) {
            const auto entered=f.frame.try_update_children();
            check(bool(entered),"clean collection packet refused");
            r.body=*entered;
        } else {
            leaves::Memory<decltype(f.port),decltype(f.frame)> m{f.port,f.frame};
            r.body=leaves::logic::collection_agent::update_children(m,f.frame,f.frame.local);
        }
    } catch(const Stopped &) {r.stopped=true;}
    check(f.frame.body_a==a.body_a && r.stopped==(sample%3==0),"lost body or child stop");
    check(!f.frame.try_update_children(),"entry packet reused across a child");
    check(f.serial.load()==serial+10 && physics_step_detail::r(f.bank,a.stack+12,4)==~a.input,
          "child store lost");
    f.port.abandon();
    r.cursor=f.cursor;
    r.exit=Snapshot::capture(f.state);
    return r;
}
void compare() {
    refusals();
    if(const auto *p=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");p && *p)return;
    for(unsigned sample=0;sample<192;++sample) {
        Fixture a,b;
        const auto left=run(a,sample,false),right=run(b,sample,true);
        check(left.body==right.body && left.child.same(right.child) && left.exit.same(right.exit) &&
              left.stopped==right.stopped && left.cursor==right.cursor &&
              std::ranges::equal(a.bank.view(stack,8192),b.bank.view(stack,8192)),
              "prepared child differs from scheduled collection setup");
    }
}
} // namespace update

void policies() {
    Fixture f;
    f.refuses();
    {
        records::Scope vehicle(f.bank,f.serial,f.services,f.receipts,records::Scope::Access::traversal);
        f.refuses();
    }
    {
        records::Scope active(f.bank,f.serial,f.services,f.receipts);
        f.receipts.anchor=best+0x7du;f.refuses();
        f.receipts.anchor=0;
        f.trace=true;f.refuses();f.trace=false;
        f.observer=[](const auto &){throw std::runtime_error("observer invoked during admission");};
        f.refuses();f.observer={};
        leaves::Trace<State> trace;
        f.port.trace=&trace;f.refuses();f.port.trace=nullptr;
        f.port.publication.cursor=nullptr;f.refuses();f.port.publication.cursor=&f.cursor;
        {Serial every(f.bank);f.refuses();}
        {SourceRuntimePolicyHold hold(f.bank);f.refuses();}
        unsigned callbacks{};
        source_runtime_register_write_guard(f.bank,&callbacks,[&](auto,auto){++callbacks;});
        f.refuses();
        source_runtime_unregister_write_guard(f.bank,&callbacks);
        source_runtime_register_write_observer(f.bank,&callbacks,[&](auto,auto){++callbacks;});
        f.refuses();
        f.run(false);
        source_runtime_unregister_write_observer(f.bank,&callbacks);
        check(callbacks==68,"ordinary path lost writes or preflight invoked callbacks");
    }
}

void compare() {
    Fixture ordinary,direct;
    ordinary.run(false);
    const auto *reference=std::getenv("HALO2_REFERENCE_WRITE_DISPATCH");
    {
        records::Scope active(direct.bank,direct.serial,direct.services,direct.receipts);
        direct.run(!(reference && *reference));
    }
    check(std::ranges::equal(ordinary.bank.view(stack,8192),direct.bank.view(stack,8192)),
          "direct collection changed memory");
    check(leaves::Registers<State>::capture(ordinary.state).same(leaves::Registers<State>::capture(direct.state)),
          "direct collection changed registers");
}
} // namespace

int main() try {
    compare();policies();update::compare();
#if (defined(__i386__) || defined(__x86_64__)) && !defined(_MSC_VER)
    collection_segment_tests::verify();
    collection_mopp_tests::verify();
#endif
    std::cout<<"PASS 304350 collection write policy, serial, bytes and ABI\n";
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';return 1;
}
