// Exercise 2F222A through both real adapters. The virtual children below
// check their input registers and leave observable changes in the pair.
#include "physics/runtime/native_tu15_frame_pair_cache_kernel.hpp"
#include "physics/runtime/native_tu15_frame_agent_pair_entry.hpp"
#include "physics/runtime/native_tu15_child_agents.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
namespace cache = native_frame_pair_cache;
namespace pair = native_collision_pair_2f88d0_detail;
namespace agent = native_child_agents_detail;
using cache::State;
using cache::Word;
using cache::Services;
using Snapshot = native_object_tick_detail::Registers<State>;
using Image = SourcePhysicsContactImage;
constexpr Word low=0x600a0000, high=low+0x3000, other=0x12340000, a=other+64, b=other+128;
constexpr Word dispatcher=other+256, fourth=other+320, replacement=other+384, output=other+448;
constexpr Word table=other+512, ring=other+576;
enum class Mode {
    normal, contact, fault, late_fault, changed, crossing, odd, body_fault, clobber,
    guard, anchor, bounds, profile, service, trace, observer, policy, other_target,
    short_circuit, serial, foreign, count
};
void check(bool ok, const char *what) { if (!ok) throw std::logic_error(what); }
struct Result {
    std::vector<Snapshot> calls;
    std::vector<Word> sequence;
    Snapshot exit{};
    SourceRuntimeMemory::Checkpoint memory;
    Word cursor{}, routed{}, outputs{}, depth{}, kept{}, profiling{};
    std::uint64_t writes{};
    std::string error;
};
struct World {
    Result *out;
    Word top, base;
    Mode mode;
    static bool matches(const Services::RequiredOwner &fn, const void *context) noexcept {
        const auto *w=fn.target<World>();
        return w && w->out==context;
    }
    void operator()(SourcePhysicsContactMemory &,const SourcePhysicsContactRuntimeCall &,
                    SourcePhysicsWorldRuntimeAbi &,const SourcePhysicsContactRecordObserver &) const {
        throw std::logic_error("unexpected World call");
    }
};
void record(State &s, Word target, Word site, bool tail) {
    const auto &world=*s.services.required_owner.target<World>();
    auto &result=*world.out;
    check(!tail,"unexpected tail");
    result.calls.push_back(Snapshot::capture(s));
    result.sequence.insert(result.sequence.end(),{target,site});
    const auto store=[&](Word at, Word x) { physics_step_detail::w(s.memory,s.observe,site,at,4,x); };
    Word args{}, next{};
    switch (target) {
    case 0x2e4550u:
        args=8; next=0x2f892e;
        if (world.mode==Mode::fault) {
            s.gp[6]=0x45784547u;
            s.fp.status ^= 0x4100u;
            throw std::runtime_error("transform interrupted");
        }
        break;
    case 0x799010u: s.gp[0]=(world.top&4u)?5:6; next=0x2f8935; break;
    case 0x309150u: args=12; next=0x2f894e; break;
    case 0x309060u: args=12; next=0x2f8964; break;
    case 0x30e930u:
        args=20; next=0x2f8994;
        s.gp[0]=(world.mode!=Mode::changed && world.mode!=Mode::contact);
        if (world.mode==Mode::late_fault) {
            s.gp[0]=0xfefeu;
            store(world.top-8,0u);
            throw std::runtime_error("simplex interrupted");
        }
        if (world.mode==Mode::changed) {
            store(world.top-8,replacement);
            store(world.top-4,output);
        }
        if (world.mode==Mode::clobber) {
            store(world.base+4,0x89706a1bu);
            store(world.top-24,0xdef12345u);
        }
        break;
    case 0x30d350u: args=12; next=0x2f89ba; break;
    case 0x2e4760u:
        // Fix the separation at two after the real closest-point owner,
        // so the threshold changed by the preceding child decides output.
        store(world.base+0x80,0x40000000u);
        args=8; next=0x2f89d2; break;
    case 0x799040u: case 0x799060u:
        check(s.gp[1]==(world.mode==Mode::changed?output:fourth),"output pointer changed");
        ++result.outputs;
        args=4; next=0x2f8b2a; break;
    default: throw std::logic_error("unexpected pair child");
    }
    check(physics_step_detail::r(s.memory,s.gp[4],4)==next,"incorrect child return address");
    s.gp[4]+=4u+args;
    s.gp[2]^=target;
    s.xmm[1]=_mm_set_ss(0.25f);
}
void compound(State &s) { record(s,0x309150u,0x2f8949u,false); }
struct Selected : State { using cache::State::State; };
bool enter(State &s,const cache::Owner &owner,const native_frame_collection::Registers &gp,
           const native_frame_collection::Flags &flags,const cache::Agent &args) {
    return cache::run_agent<Selected>(s,owner,gp,flags,args,record,compound);
}
Result run(bool enable,Mode mode,unsigned seed) {
    std::mt19937 random(seed);
    Result result;
    SourceRuntimeMemory bank;
    using Access=SourceRuntimeMemory::Access;
    const Word top=low+0x1000u+(mode==Mode::crossing?8u:0x400u+(seed%4u)*4u+(mode==Mode::odd));
    const Word base=((top-24)&~15u)-0x260u;
    const Word body=top+0x30u;
    auto mount=[&](Word address,Word bytes) {
        bank.mount(address,std::vector<std::byte>(bytes),Access::ReadWrite,"pair");
    };
    mount(low,high-low);
    mount(other,0x1000);
    mount(0x48c974,8);
    mount(0x461960,16);
    auto put=[&](Word at,Word value) { bank.write(at,std::as_bytes(std::span{&value,1})); };
    for (Word at=base;at<top+32;at+=4) put(at,random());
    put(body,a);
    // An unmapped first motion forces the ordinary, controlled transform.
    put(body+8,0x5000u);
    put(other,b);
    put(other+8,other+1024u);
    put(a,table); put(b,table); put(table+0x14,0x799010u);
    put(fourth,table+32u); put(table+36u,0x799040u);
    put(output,table+48u); put(table+52u,0x799060u);
    put(base+0x80,0x40000000u);
    put(dispatcher+8,mode==Mode::changed?0u:0x40800000u);
    put(replacement+8,0x40800000u);
    put(0x48c974,ring);
    put(0x48c978,mode==Mode::profile?ring+24:((seed&1u)?ring-12:ring));
    Services services;
    bool trace=mode==Mode::trace;
    const std::array sites{mode==Mode::service?0x2f8914u:0x38846eu,0x21f590u,0x33b595u};
    services.instruction=[&](Word pc) { result.cursor=pc; };
    services.timestamp_counter=[&]() { return std::uint64_t(0x5521u+result.profiling++); };
    services.instruction_cursor={&result.cursor,&trace,nullptr,sites,std::this_thread::get_id(),
                                 &services.instruction.target_type(),true,true};
    services.required_owner=World{&result,top,base,mode};
    services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                    &result,World::matches};
    if(mode==Mode::foreign) services.required_owner_policy.executor={};
    SourcePhysicsContactRecordObserver observer;
    if(mode==Mode::observer) observer=[&](const auto &ev){ result.sequence.push_back(ev.instruction); };
    State parent(bank,observer,services,Image::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for(auto &x:abi.gp)x=random();
    abi.eflags=(random()&0x8d5u)|0x202u;
    abi.fs_base=random(); abi.x87_status=seed&63u;
    abi.gp[0]=mode==Mode::other_target?0x888800u:pair::first;
    abi.gp[1]=mode==Mode::body_fault?0x90000000u:other;
    abi.gp[2]=fourth; abi.gp[3]=dispatcher; abi.gp[4]=top;
    parent.load(abi);
    for(auto &x:parent.xmm)x=_mm_set_ss(float(random()%12u)*0.125f);
    _mm_setcsr(0x1f80u|((seed%4u)<<13));
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watched;
    if(mode==Mode::serial)watched.emplace(bank);
    auto guard=[&](Word at,std::size_t) { result.sequence.push_back(at); };
    if(mode==Mode::guard) source_runtime_register_write_guard(bank,&guard,guard);
    cache::Owner owner{bank,serial,&mode,result.cursor,mode==Mode::bounds?base+4:low,high,
        [](const void *context,Word,std::size_t) noexcept { return *static_cast<const Mode*>(context)!=Mode::anchor; }};
    const auto valid=[](const void *context,const cache::Owner &,const Services &s) noexcept {
        return World::matches(s.required_owner,context) && s.required_owner.target<World>()->mode!=Mode::policy;
    };
    cache::Scope scope(owner,services,&result,valid,nullptr,enable?enter:nullptr);
    auto dispatch=[&](State &s,Word target,Word site) {
        ++result.routed;
        check(target==abi.gp[0] && site==0x2f222au,"wrong virtual method");
        pair::ClockSamples clocks;
        auto child=record;
        auto direct=compound;
        pair::Pair<State,decltype(child),decltype(direct)> ordinary{s,&result.cursor,nullptr,child,direct,clocks};
        ordinary.load();
        ordinary.run();
    };
    agent::Adapter<State,decltype(dispatch)> caller(parent,&result.cursor,nullptr,dispatch);
    caller.load();
    agent::Kept kept{dispatcher};
    caller.looping=true;
    try {
        caller.agent(abi.gp[0],mode==Mode::short_circuit?0u:fourth,abi.gp[1],kept);
        result.depth=caller.depth;
        result.kept=kept.dispatcher;
    } catch(const std::out_of_range &e) {
        if(mode!=Mode::body_fault)throw;
        result.error=e.what();
    } catch(const std::runtime_error &e) { result.error=e.what(); }
    if(mode==Mode::guard) source_runtime_unregister_write_guard(bank,&guard);
    result.exit=Snapshot::capture(parent);
    result.memory=bank.checkpoint();
    result.writes=serial.load();
    return result;
}
} // namespace

int main() try {
    unsigned cases{},direct{},faults{},outputs{};
    const bool enabled=!std::getenv("HALO2_REFERENCE_FRAME_AGENT_PAIR");
    for(unsigned m=0;m<unsigned(Mode::count);++m)for(unsigned i=0;i<32;++i) {
        const auto mode=Mode(m);
        const auto expected=run(false,mode,i);
        const auto actual=run(true,mode,i);
        const bool typed=enabled && m<unsigned(Mode::guard);
        if (actual.routed==unsigned(typed) || expected.routed!=1 ||
            !expected.exit.same(actual.exit) || expected.sequence!=actual.sequence ||
            expected.memory!=actual.memory || expected.writes!=actual.writes ||
            expected.error!=actual.error || expected.outputs!=actual.outputs ||
            expected.profiling!=actual.profiling || expected.calls.size()!=actual.calls.size() ||
            expected.depth!=actual.depth || expected.kept!=actual.kept || expected.cursor!=actual.cursor) {
            std::cerr<<"mode="<<m<<" seed="<<i<<" routed="<<actual.routed<<" child="<<actual.calls.size()
                     <<" exit="<<expected.exit.same(actual.exit)<<" error="<<actual.error<<'\n';
            return 1;
        }
        for(std::size_t k=0;k<actual.calls.size();++k)
            check(expected.calls[k].same(actual.calls[k]),"intermediate pair state differs");
        check((!actual.error.empty())==(mode==Mode::fault || mode==Mode::late_fault || mode==Mode::body_fault),
              "unexpected pair completion");
        if(actual.error.empty()) check(actual.depth==16,"incorrect caller cleanup");
        if (actual.outputs!=unsigned(mode==Mode::contact || mode==Mode::changed)) {
            std::cerr<<"missing output mode="<<m<<" seed="<<i<<" children="<<actual.calls.size()<<" sequence";
            for(auto pc:actual.sequence)std::cerr<<' '<<std::hex<<pc;
            std::cerr<<'\n';
            return 1;
        }
        ++cases;direct+=typed;faults+=!actual.error.empty();outputs+=actual.outputs;
    }
    std::cout<<"TU1.5 agent pairs cases="<<cases<<" typed="<<direct<<" interrupted="<<faults
             <<" outputs="<<outputs<<'\n';
} catch(const std::exception &e) { std::cerr<<e.what()<<'\n';return 1; }
