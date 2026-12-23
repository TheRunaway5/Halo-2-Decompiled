// Exercise the bound TU1.5 search and chain bodies with and without the
// World owner. Only the producer and the 1AE500/1AE7F0 children are fixtures.
#include "physics/runtime/native_tu15_frame_aim_targets_kernel.hpp"
#include "physics/runtime/native_tu15_aim_search.hpp"
#include "physics/runtime/native_tu15_aim_targets.hpp"
#include "halo2/detail/source_runtime_word_watch.hpp"
#include <algorithm>
#include <iostream>
#include <random>

namespace halo2 {
// Test-only issuer for the same immutable services capability as the live World.
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &s) { s.immutable_instruction_cursor.services_=&s; }
};
}

namespace {
using namespace halo2;
namespace aim = native_frame_aim_targets;
namespace search = native_aim_search;
namespace target = native_aim_targets;
using aim::Word;
using aim::Services;
using State = aim::State;
using Snapshot = native_object_tick_detail::Registers<State>;
using physics_step_detail::u;
constexpr Word low=0x600eb000, high=low+0x6000, pool=0x11000000, rows=pool+0x200,
               search_spec=pool+0x100, ray=pool+0x140, direction=pool+0x160, objects=pool+0x2000;
enum class Mode {
    ordinary, empty, capacity, header_skip, single, all_types, siblings, heavy, target, add,
    full, rebind, stop, trace_after, policy_after, guard_after, entry_stop,
    missing_after, missing_header, missing_flags, missing_sibling, table_alias, stack_alias, backing_guard,
    split, narrow, wrong_root, wrong_thread, unsealed, watched, observed, observed_candidate, trace, service,
    direction_flag, fp, serial, guard, first_push, count_byte, local, last_local, end
};
Word frame_top(Mode mode,unsigned seed) {
    return mode==Mode::heavy || mode==Mode::entry_stop ? 0x600f0000u-0x3c58u : low+0x1000u+4u*(seed%12u);
}
struct Result {
    SourceRuntimeMemory::Checkpoint memory;
    Snapshot exit;
    std::vector<Snapshot> children;
    std::vector<Word> events;
    std::string error;
    Word cursor{}, roots{};
    std::uint64_t writes{};
};
struct Required {
    Result *result;
    static bool matches(const Services::RequiredOwner &fn,const void *context) noexcept {
        const auto *binding=fn.target<Required>();
        return binding && binding->result==context;
    }
    void operator()(SourcePhysicsContactMemory &,const SourcePhysicsContactRuntimeCall &,
                    SourcePhysicsWorldRuntimeAbi &,const SourcePhysicsContactRecordObserver &) const {
        throw std::logic_error("unexpected required call");
    }
};
void check(bool ok,const char *message) {
    if(!ok)throw std::runtime_error(message);
}

Result run(Mode mode,unsigned seed,bool direct) {
    Result result{};
    std::mt19937 random(seed+0x1ae27du);
    const Word top=frame_top(mode,seed), start=top+0x2420, root=top+0x3c58;
    const Word count=mode==Mode::heavy?81u:mode==Mode::empty?0u:mode==Mode::capacity?search::object_capacity:
        mode==Mode::single?1u:mode==Mode::all_types?256u:8u+(seed%10u);
    SourceRuntimeMemory bank;
    using Access = SourceRuntimeMemory::Access;
    const auto mount=[&](Word address,Word size) {
        bank.mount(address,std::vector<std::byte>(size),Access::ReadWrite,"aim");
    };
    if(mode==Mode::split) {
        mount(low,top-low-8);mount(top-8,high-top+8);
    } else if(mode==Mode::backing_guard) {
        auto shared=std::make_shared<std::vector<std::byte>>(high-low);
        auto policy=[&](Word address,std::size_t bytes) {
            result.events.insert(result.events.end(),{address,Word(bytes)});
        };
        auto backing=std::make_shared<SourceRuntimeMemoryBacking>(shared,*shared,policy);
        bank.mount(low,backing,Access::ReadWrite,"aim frame");
    } else mount(low,high-low);
    mount(pool,0x8000u);
    mount(search::globals::players,4);
    mount(search::globals::query_active,1);
    mount(target::globals::cone_slope,4);
    const auto put=[&](Word address,Word value){bank.write(address,std::as_bytes(std::span(&value,1)));};
    if(mode==Mode::header_skip || mode==Mode::missing_flags) {
        mount(0x1300000c,4);put(0x1300000c,target::none);
    }
    if(mode!=Mode::missing_header) {
        mount(target::globals::object_headers,4);
        put(target::globals::object_headers,mode==Mode::table_alias?top-8-0x44:pool);
    }
    put(pool+0x44,rows);
    put(target::globals::cone_slope,u(1.f));
    for(Word i=0;i<4;i++) {
        put(search_spec+i*8,u(0.5f));put(search_spec+i*8+4,u(20.f));
    }
    put(direction,u(1.f));
    for(Word p=top-128;p<top;p+=4)put(p,random());
    put(start,0x1adfd1u);put(start+4,search_spec);put(start+8,1);
    put(start+12,ray);put(start+16,direction);put(start+20,random());
    put(start+24,random());put(start+28,random());
    std::vector<Word> handles;
    for(Word i=0;i<=std::min(count,256u);i++) {
        const bool child=mode==Mode::heavy || mode==Mode::observed_candidate ||
            (mode>=Mode::target && mode<=Mode::entry_stop && i==3);
        const bool partial=mode==Mode::header_skip || mode==Mode::missing_flags;
        const Word type=(child || partial)?7u:mode==Mode::all_types && i?i-1:2u+32u*(random()%8u);
        Word object=partial?0x13000000u:objects+64*i;
        if(i==1 || (i && mode==Mode::stack_alias)) {
            if(mode==Mode::missing_sibling)object=0x13000000;
            if(mode==Mode::stack_alias)object=top-20;
        }
        if(i==3 && mode==Mode::missing_after)object=0x13000000;
        const bool skipped=mode==Mode::header_skip || (mode==Mode::all_types && (type&31u)==0);
        put(rows+12*i, (type<<24u) | (skipped ? 0x00100000u : 0u) | i);
        put(rows+12*i+8,object);
        if(object==objects+64*i) {
            if(mode==Mode::all_types && (type&31u)==1)put(object+4,1u);
            put(object+12,mode==Mode::siblings && i==3?0x99110000:target::none);
            put(object+16,target::none);
            put(object+48,u(2.f));put(object+60,u(1.f));
        }
        if(i)handles.push_back((random()&0xffff0000u)|i);
    }
    if(mode==Mode::capacity)
        for(Word i=257;i<=count;i++)handles.push_back((random()&0xffff0000u)|(i&255u));
    Services services;
    bool trace=mode==Mode::trace;
    const std::array sites{mode==Mode::service?0x1ae2d7u:0x38846eu,0x21f590u,0x33b595u};
    services.instruction=[&](Word pc){result.cursor=pc;result.events.push_back(pc);};
    services.instruction_cursor={&result.cursor,&trace,nullptr,sites,std::this_thread::get_id(),
                                  &services.instruction.target_type(),true,true};
    services.required_owner=Required{&result};
    services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                    &result,Required::matches};
    if(mode==Mode::wrong_thread)services.required_owner_policy.executor={};
    if(mode!=Mode::unsealed)PhysicsLiveWorldTu15::seal(services);
    SourcePhysicsContactRecordObserver observer;
    if(mode==Mode::observed || mode==Mode::observed_candidate)observer=[&](const auto &event) {
        result.events.insert(result.events.end(),{event.instruction,event.address,Word(event.written.size())});
        for(const auto b:event.written)result.events.push_back(std::to_integer<Word>(b));
    };
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watcher;
    if(mode==Mode::serial)watcher.emplace(bank);
    auto guard=[&](Word address,std::size_t bytes) {
        result.events.insert(result.events.end(),{result.cursor,address,Word(bytes)});
        if((mode==Mode::first_push && result.cursor==0x1ae255u) ||
           (mode==Mode::count_byte && result.cursor==0x1ae2d7u) ||
           (mode==Mode::local && result.cursor==0x1ae2e5u) ||
           (mode==Mode::last_local && result.cursor==0x1ae2e9u))
            throw std::runtime_error("guard stopped write");
    };
    if(mode>=Mode::guard)source_runtime_register_write_guard(bank,&guard,guard);
    aim::Owner owner{bank,serial,&mode,result.cursor,mode==Mode::narrow?top-67:low,high,
        [](const void *p,Word,std::size_t) noexcept {return *static_cast<const Mode*>(p)!=Mode::watched;}};
    const auto valid=[](const void *p,const aim::Owner &,const Services &s) noexcept {
        return Required::matches(s.required_owner,p);
    };
    detail::SourceRuntimeWordWatch inert{[](Word,std::size_t){}};
    if(mode==Mode::heavy) {
        if(seed&1u)inert.reset(std::array{0x4c6854u,0x51df54u,0x4ecc18u,0x912008u});
        source_runtime_register_write_observer(bank,&mode,std::ref(inert));
        source_runtime_register_write_guard(bank,&inert,[](Word,std::size_t){},0x80000000ull);
    }
    std::optional<aim::Scope> scope;
    if(direct)scope.emplace(owner,services,&result,valid,mode==Mode::wrong_root?root+4:root);
    SourcePhysicsWorldRuntimeAbi abi{};
    for(auto &v:abi.gp)v=random();
    for(auto &x:abi.xmm)for(auto &v:x)v=static_cast<std::remove_reference_t<decltype(v)>>(random());
    abi.gp[4]=start;
    abi.fs_base=random();
    abi.eflags=0x202u|(random()&0x8d5u)|(mode==Mode::direction_flag?0x400u:0u);
    abi.x87_status=std::uint16_t((seed&63u)|(mode==Mode::fp?0x800u:0u));
    abi.floating_point=SourcePhysicsFactoryFloatingPoint{
        std::uint16_t((seed&1u)?0x27fu:0x37fu),0x1f80u|((seed%4u)<<13u)|(seed&63u)};
    physics_step_detail::FpScope fp(*abi.floating_point);
    State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(abi);
    auto probe=[](State &s, Word target, Word site){
        check(target==0x32a660u && site==0x1ae095u,"unexpected stack probe");
        s.gp[4]+=4u-s.gp[0];
    };
    auto flood=[](State &s){s.gp[0]=1;s.gp[4]+=32;};
    auto query=[&](State &s) {
        for(Word i=0;i<handles.size();++i)put(top+0x420+4*i,handles[i]);
        s.gp[0]=count;s.gp[4]+=24;
    };
    auto next=[](State &s){s.gp[0]=target::none;s.gp[4]+=4;};
    auto predicate=[&](State &s) {
        result.children.push_back(Snapshot::capture(s));
        result.events.push_back(Word(serial.load()));
        if(mode==Mode::stop)throw std::runtime_error("stopped predicate");
        if(mode==Mode::trace_after)trace=true;
        if(mode==Mode::policy_after)services.required_owner_policy.executor={};
        if(mode==Mode::guard_after)source_runtime_register_write_guard(bank,&guard,guard);
        if(mode==Mode::rebind) {
            put(top+0x2438,0x23452345u);put(top+0x14,u(0.5f));
            put(pool+0x44,rows+12);
            put(rows+(count+1)*12,2u<<24);put(rows+(count+1)*12+8,objects);
        }
        s.gp[0]=mode==Mode::add || mode==Mode::full;
        s.gp[4]+=20;
    };
    auto add=[&](State &s) {
        result.children.push_back(Snapshot::capture(s));
        s.gp[0]=mode==Mode::full?64:17;
        s.gp[4]+=32;
    };
    auto chain=[&](State &s) {
        ++result.roots;
        const auto index=s.gp[1]&0xffffu;
        if(mode==Mode::heavy || (index==3 && (mode==Mode::siblings ||
            (mode>=Mode::target && mode<=Mode::entry_stop)))) {
            result.children.push_back(Snapshot::capture(s));
            result.events.insert(result.events.end(),{result.cursor,Word(serial.load())});
            for(auto v:bank.view(top-68,68u))result.events.push_back(std::to_integer<Word>(v));
            if(mode==Mode::entry_stop)throw std::runtime_error("interrupted chain entry");
        }
        native_aim_targets_detail::run_native<true>(s,predicate,add,[](State &){
            throw std::logic_error("unexpected attachment");
        });
    };
    try {
        native_aim_search_detail::run_native<true>(state,probe,flood,query,next,chain);
    } catch(const std::exception &e) { result.error=e.what(); }
    if(mode==Mode::heavy) {
        source_runtime_unregister_write_guard(bank,&inert);
        source_runtime_unregister_write_observer(bank,&mode);
    }
    if(mode>=Mode::guard || mode==Mode::guard_after)source_runtime_unregister_write_guard(bank,&guard);
    result.writes=serial.load();
    result.exit=Snapshot::capture(state);
    result.memory=bank.checkpoint();
    return result;
}
} // namespace

int main() try {
    unsigned pairs{},direct{},declined{},stops{};
    for(unsigned i=0;i<unsigned(Mode::end);++i)for(unsigned seed=0;seed<16;++seed) {
        const Mode mode=Mode(i);
        const auto a=run(mode,seed,false),b=run(mode,seed,true);
        if(a.cursor!=b.cursor || a.error!=b.error || a.writes!=b.writes || a.events!=b.events ||
           !a.exit.same(b.exit) || a.memory!=b.memory || a.children.size()!=b.children.size() ||
           a.roots<b.roots) {
            std::cerr<<"mode="<<i<<" seed="<<seed<<" roots="<<a.roots<<"/"<<b.roots<<" cursor="
                     <<std::hex<<a.cursor<<"/"<<b.cursor<<" state="<<a.exit.same(b.exit)
                     <<" writes="<<a.writes<<"/"<<b.writes<<" errors="<<a.error<<"/"<<b.error<<'\n';
            throw std::runtime_error("aim walk differs");
        }
        for(unsigned k=0;k<a.children.size();++k)check(a.children[k].same(b.children[k]),"child ABI differs");
        const bool stop=mode==Mode::entry_stop || mode==Mode::stop || mode==Mode::missing_after || mode==Mode::missing_header ||
            mode==Mode::missing_sibling || mode==Mode::missing_flags || mode==Mode::table_alias || mode>=Mode::first_push;
        if(stop!=!b.error.empty())std::cerr<<"mode="<<i<<" seed="<<seed<<" error="<<b.error<<'\n';
        check(stop==!b.error.empty(),"unexpected stop");
        if(mode>=Mode::target && mode<=Mode::guard_after)check(b.children.size()>=2,"predicate missed");
        if(mode==Mode::heavy)check(b.roots==81 && b.children.size()==162,"candidate loop missed");
        if(mode==Mode::entry_stop)check(b.cursor==0x1ae27du && b.children.size()==1,"chain entry missed");
        if(mode==Mode::missing_after || mode==Mode::missing_sibling)check(b.cursor==0x1ae47bu,"sibling fault");
        if(mode==Mode::missing_flags)check(b.cursor==0x1ae30eu,"object flags fault");
        if(mode==Mode::missing_header)check(b.cursor==0x1ae2b7u,"header fault");
        if(mode==Mode::table_alias)check(b.cursor==0x1ae2d3u,"count alias fault");
        if(!stop)check(b.cursor==0x1ae29eu && b.exit.gp[4]==frame_top(mode,seed)+0x2440u,
                       "unbalanced search return");
        if(aim::reference() || mode>=Mode::missing_header) {
            if(a.roots!=b.roots)std::cerr<<"policy mode="<<i<<" seed="<<seed<<'\n';
            check(a.roots==b.roots,"policy missed");
        }
        else if(mode<=Mode::single)check(!b.roots,"ordinary root missed");
        else if(mode==Mode::all_types)check(b.roots==8u,"type mask mismatch");
        else if(mode==Mode::heavy)check(a.roots==b.roots,"candidate bypassed");
        else if(mode==Mode::stop || mode==Mode::entry_stop || mode==Mode::trace_after || mode==Mode::policy_after ||
                mode==Mode::missing_after || mode==Mode::guard_after)check(a.roots==b.roots+2u,"failed prefix");
        else check(b.roots==1u,"wrong scalar remainder");
        ++pairs;
        direct+=a.roots-b.roots;
        declined+=b.roots;
        stops+=!b.error.empty();
    }
    std::cout<<"aim targets pairs="<<pairs<<" direct="<<direct<<" scalar="<<declined<<" stops="<<stops<<'\n';
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';return 1;
}
