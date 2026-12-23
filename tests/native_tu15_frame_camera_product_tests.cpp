// The 168F15..168F52 caller and 145560 arithmetic are extracted by
// tools/validate_native_frame_camera_product_tu15.py from the TU1.5 owners.
#include "physics/runtime/native_tu15_frame_gather_kernel.hpp"
#include "gameplay/objects/native_tu15_first_person_model_preparation.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include <chrono>
#include <iostream>
#include <random>
#include <string_view>
#include <vector>

namespace {
using namespace halo2;
namespace gather=native_frame_gather;
namespace camera=native_first_person_model_preparation;
using gather::State;
using gather::Word;
using gather::Services;
using gather::Abi;
using Observer=SourcePhysicsContactRecordObserver;
using Store=SourcePhysicsContactRecordStore;
using Serial=SourceRuntimeWriteSerial;
using Access=SourceRuntimeMemory::Access;
constexpr Word page=0x600e0000u, sp=page+0x800u, bp=sp+0x90u;
constexpr Word root=bp-80u, adjustment=bp-132u, eye=0x62000000u;
constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
void check(bool ok,const char *what) {if(!ok)throw std::runtime_error(what);}

namespace literal {
using namespace physics_world_runtime_detail;
Word selected(Word pc,SourcePhysicsContactImage) {return pc;}
void dispatch(State &s,Word target,Word site,bool tail) {s.required(site,target,tail);}
__m128 native_load_half(const SourcePhysicsContactMemory &m,Word address,__m128 v,unsigned offset) {
    m.read(address,{reinterpret_cast<std::byte*>(&v)+offset,8u});
    return v;
}
void native_store_half(State &s,Word pc,Word address,__m128 v,unsigned offset) {
    std::uint64_t bits;
    std::memcpy(&bits,reinterpret_cast<const std::byte*>(&v)+offset,8u);
    w(s.memory,s.observe,pc,address,8u,bits);
}
#include "camera_reference.inc"
} // namespace literal

enum class Mode { original, ordinary, candidate };
enum class Case {
    regular, separated, no_adjustment, changed_frame, stale_policy, trace, second_trace, executor, wrong_owner,
    services, cursor, no_receipts, no_anchor, watched_argument, watched_return, watched_output, lower, upper,
    x87, busy, every_write, split_argument, split_left, split_right, read_only, missing_right, missing_left,
    observer, redirect, changed_right, interrupted, guard, reject_argument, reject_return, reject_middle,
    bank_observer, cursor_alias, trace_frame
};
struct Result {
    Abi abi;
    SourceRuntimeMemory::Checkpoint image;
    std::vector<Word> events;
    std::vector<Store> records;
    std::string error;
    std::uint64_t serial{};
    Word pc{},products{};
};
struct Fixture {
    Case test;
    SourceRuntimeMemory bank;
    Services services;
    Observer observer;
    Abi input{};
    Mode mode{};
    bool tracing{},second{},guarded{},watched{};
    std::shared_ptr<std::array<Word,1024>> shared;
    Word storage{},other{},&pc;
    Result result{};
    void put(Word at,Word value) {bank.write(at,std::as_bytes(std::span(&value,1)));}
    Word get(Word at) const {return physics_step_detail::r(bank,at);}
    void arm() {
        if(test==Case::guard || (test>=Case::reject_argument && test<=Case::reject_middle)) {
            source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t size) {
                result.events.insert(result.events.end(),{pc,at,Word(size)});
                if((test==Case::reject_argument && at==sp-4u) || (test==Case::reject_return && at==sp-8u) ||
                   (test==Case::reject_middle && at==root+32u))throw std::runtime_error("blocked store");
            });
            guarded=true;
        }
        if(test==Case::bank_observer) {
            // A foreign observer must have a distinct identity from the
            // inert receipt owner, which is the first member of Fixture.
            source_runtime_register_write_observer(bank,&watched,[this](Word at,std::size_t size) {
                result.events.insert(result.events.end(),{pc,at,Word(size)});
            });
            watched=true;
        }
        if(test==Case::stale_policy)services.required_owner_policy.owner=nullptr;
        if(test==Case::executor)services.instruction_cursor.executor={};
        if(test==Case::trace)tracing=true;
        if(test==Case::second_trace)second=true;
    }
    struct Required {
        Fixture *owner;
        void operator()(SourcePhysicsContactMemory &m,const SourcePhysicsContactRuntimeCall &call,
                        Abi &a,const Observer &observe) const {
            auto &f=*owner;
            check(!call.tail,"Unexpected tail");
            // Both producers return the authored fixture fields. Change
            // policy only after the second producer, immediately before the CALL.
            if(call.target==0x144bf0u || call.target==0x144090u) {
                const bool first=call.target==0x144bf0u;
                check(call.instruction==(first ? 0x168f27u : 0x168f3du) &&
                      (first ? a.gp[2]==root : a.gp[0]==adjustment),"Wrong camera producer");
                a.gp[4]+=4;
                if(!first) {
                    f.arm();
                    if(f.test==Case::changed_frame)a.gp[5]+=4u;
                }
                return;
            }
            check(call.target==0x145560u && call.instruction==0x168f4eu,"Unexpected camera child");
            ++f.result.products;
            if(f.mode==Mode::original) {
                State literal{m,observe,f.services,SourcePhysicsContactImage::TitleUpdate15};
                literal.load(a);
                try {literal::run_145560(literal);}
                catch(...) {a=literal.save();throw;}
                a=literal.save();
            } else native_weapon_effect_dispatch_tu15_run(m,call.target,a,f.services,observe);
        }
        static bool matches(const Services::RequiredOwner &fn,const void *context) noexcept {
            const auto *p=fn.target<Required>();
            return p && p->owner==context;
        }
    };

    Fixture(Case which,Word seed):test(which),
        shared(test==Case::cursor_alias ? std::make_shared<std::array<Word,1024>>() : nullptr),
        pc(shared ? (*shared)[(root-page)/4u] : storage) {
        std::mt19937 random(seed);
        std::array<Word,1024> words{};
        for(auto &word:words)word=random();
        constexpr Word special[]{0u,0x80000000u,1u,0x80000001u,0x007fffffu,0x00800000u,0x3f800000u,
            0xbf800000u,0x7f800000u,0xff800000u,0x7fc01234u,0x7fc05678u,0x7f801234u,0xff805678u,
            0x7f7fffffu,0x00800001u};
        if(seed%3u==0)
            for(Word i=0;i<26u;++i)words[(adjustment-page)/4u+i]=special[(i+seed)%std::size(special)];
        const auto bytes=std::as_bytes(std::span(words));
        if(shared) {
            *shared=words;
            auto backing=std::as_writable_bytes(std::span(*shared));
            bank.mount(page,std::make_shared<SourceRuntimeMemoryBacking>(shared,backing),Access::ReadWrite,"camera cursor");
        } else {
            auto start=page;
            const auto mount=[&](Word until,Access permission=Access::ReadWrite) {
                bank.mount(start,bytes.subspan(start-page,until-start),permission,"camera frame");
                start=until;
            };
            if(test==Case::separated) {mount(adjustment);mount(root);}
            if(test==Case::split_argument)mount(sp-4u);
            if(test==Case::split_left)mount(root+16u);
            if(test==Case::split_right)mount(adjustment+16u);
            if(test==Case::read_only) {mount(root+32u);mount(root+40u,Access::ReadOnly);}
            if(test==Case::missing_right) {mount(adjustment+4u);start+=4u;}
            if(test==Case::missing_left) {mount(root+44u);start+=8u;}
            mount(page+4096u);
        }
        bank.mount(eye,bytes,Access::ReadWrite,"view flags and redirected matrix");
        put(eye,test==Case::no_adjustment ? 0u : 4u);
        for(auto &r:input.gp)r=random();
        for(auto &v:input.xmm)for(auto &n:v)n=random();
        input.gp[3]=eye;input.gp[4]=sp;input.gp[5]=bp;
        input.fs_base=0x67000000u;
        input.eflags=0x202u | (random()&0xcd5u);
        input.x87_status=Word((seed&7u)<<11u) | (seed&0x3fu) | 0x4200u;
        input.floating_point=SourcePhysicsFactoryFloatingPoint{std::uint16_t(0x27fu | ((seed&3u)<<10u)),
            0x1f80u | (seed&63u) | (((seed>>2u)&3u)<<13u) | (seed&16u ? 0x8040u : 0u)};
        if(test==Case::x87) {input.x87_depth=1;input.x87[0]=-3.125L;}
        services.instruction=[this](Word site) {pc=site;};
        services.instruction_cursor={&pc,&tracing,&second,sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        test==Case::wrong_owner ? static_cast<const void*>(&bank) : this,
                                        &Required::matches};
        if(test>=Case::observer && test<=Case::interrupted)
            observer=[this](const Store &store) {
                result.records.push_back(store);
                if(test==Case::redirect && store.instruction==0x168f45u)put(sp-4u,eye+0x100u);
                if(test==Case::changed_right && store.instruction==0x1455cdu)put(adjustment+4u,0x7f800012u);
                if(test==Case::interrupted && store.instruction==0x145605u)throw std::runtime_error("observer fault");
            };
    }
    ~Fixture() {
        if(guarded)source_runtime_unregister_write_guard(bank,this);
        if(watched)source_runtime_unregister_write_observer(bank,&watched);
    }

    Result run(Mode selected,Word iterations=1u) {
        mode=selected;
        physics_step_detail::FpScope host(*input.floating_point);
        Serial serial(bank,test==Case::every_write ? Serial::Visibility::EveryStore : Serial::Visibility::CallBoundary);
        const auto allowed=[](const void *context,Word at,std::size_t bytes) noexcept {
            const auto kind=*static_cast<const Case*>(context);
            const Word field=kind==Case::watched_argument ? sp-4u : kind==Case::watched_return ? sp-8u :
                             kind==Case::watched_output ? root+51u : 0u;
            return field-at>=bytes;
        };
        gather::Owner owner{bank,serial,test==Case::no_receipts ? nullptr : &test,test==Case::cursor ? other : pc,
            test==Case::lower ? sp-4u : page,test==Case::upper ? root+44u : page+4096u,allowed};
        if(test==Case::no_anchor)owner.unwatched=nullptr;
        auto other_services=services;
        State state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        const auto child=[](State &s,Word target,Word site){s.required(site,target,false);};
        {
            std::optional<SourceRuntimeNativeWriteLease> busy;
            if(test==Case::busy)busy.emplace(bank,std::array{gather::Range{sp-8u,8u}});
            std::optional<gather::Scope> scope;
            if(mode==Mode::candidate)scope.emplace(owner,test==Case::services ? other_services : services);
            try {
                for(Word i=0;i<iterations;++i) {
                    state.load(input);
                    if(mode==Mode::original)literal::run_camera(state);
                    else if(test==Case::trace_frame) {
                        camera::Frame<State,decltype(child),true> frame{state,nullptr,nullptr,child};
                        frame.build_camera();
                    } else {
                        camera::Frame<State,decltype(child),false> frame{state,&pc,nullptr,child};
                        frame.build_camera();
                    }
                }
            } catch(const std::exception &e) {result.error=e.what();}
        }
        check(!gather::Provider::current,"Leaked gather provider");
        result.pc=pc;
        result.abi=state.save();
        result.serial=serial.load();
        result.image=bank.checkpoint();
        return std::move(result);
    }
};

bool same(const Abi &a,const Abi &b) {
    if(a.gp!=b.gp || a.xmm!=b.xmm || a.eflags!=b.eflags || a.fs_base!=b.fs_base ||
       a.x87_status!=b.x87_status || a.x87_depth!=b.x87_depth || a.active_mmx || b.active_mmx ||
       !a.floating_point || !b.floating_point)return false;
    for(unsigned i=0;i<a.x87_depth;++i)if(std::memcmp(&a.x87[i],&b.x87[i],10))return false;
    return a.floating_point->mxcsr==b.floating_point->mxcsr &&
           a.floating_point->x87_control_word==b.floating_point->x87_control_word;
}

struct Checks {
    bool control;
    unsigned total{},accepted{},faults{},original{},retained{};
    void compare(Case test,Word seed) {
        const auto expected=Fixture(test,seed).run(Mode::ordinary);
        Fixture fixture(test,seed);
        const auto actual=fixture.run(Mode::candidate);
        const bool typed=!control && (test==Case::regular || test==Case::separated);
        const auto match=[&](const Result &o) {
            if(same(o.abi,actual.abi) && o.pc==actual.pc && o.serial==actual.serial &&
               o.image==actual.image && o.events==actual.events && o.records==actual.records &&
               o.error==actual.error && o.products==actual.products+typed)return;
            std::cerr<<"case="<<int(test)<<" seed="<<seed<<" abi="<<same(o.abi,actual.abi)
                     <<" xmm="<<(o.abi.xmm==actual.abi.xmm)<<" gp="<<(o.abi.gp==actual.abi.gp)
                     <<" stores="<<o.serial<<"/"<<actual.serial<<" image="<<(o.image==actual.image)
                     <<" products="<<o.products<<"/"<<actual.products<<" records="<<(o.records==actual.records)
                     <<" events="<<(o.events==actual.events)<<" pc="<<std::hex<<o.pc<<"/"<<actual.pc<<std::dec
                     <<" errors="<<o.error<<"/"<<actual.error<<'\n';
            throw std::runtime_error("Camera product differs");
        };
        match(expected);
        if(test==Case::regular || test==Case::separated || test==Case::x87 || test==Case::split_right) {
            match(Fixture(test,seed).run(Mode::original));
            ++original;
            check(actual.pc==0x14566eu && actual.serial==13u && actual.abi.gp[4]==sp &&
                  actual.abi.gp[2]==adjustment && actual.abi.gp[0]==root && actual.abi.gp[1]==root &&
                  fixture.get(sp-8u)==0x168f53u && fixture.get(sp-4u)==root,"Incorrect camera frame");
        }
        if(test==Case::no_adjustment)check(actual.products==0u && actual.serial==1u,"Unexpected composition");
        if(test==Case::redirect)check(actual.abi.gp[0]==eye+0x100u,"Stale camera destination");
        if(test==Case::changed_right)check(fixture.get(adjustment+4u)==0x7f800012u,"Observer did not run");
        if(test==Case::guard || test==Case::bank_observer)check(actual.events.size()==33u,"Missing watched stores");
        const bool failed=test==Case::read_only || test==Case::missing_left || test==Case::missing_right ||
                          test==Case::interrupted || (test>=Case::reject_argument && test<=Case::reject_middle);
        check(failed==!actual.error.empty(),"Unexpected camera fault state");
        if(test==Case::missing_right)
            check(actual.pc==0x145641u && actual.serial==10u,"Lost committed row on late read fault");
        if(test==Case::reject_middle)
            check(actual.pc==0x145605u && actual.serial==7u,"Wrong guarded store prefix");
        ++total;
        accepted+=typed;
        faults+=failed;
        retained+=!typed && test!=Case::no_adjustment;
    }
};

void timing() {
    constexpr Word count=50000u;
    Fixture warm(Case::regular,43u);
    warm.run(Mode::candidate,200u);
    Fixture measured(Case::regular,43u);
    const auto start=std::chrono::steady_clock::now();
    const auto result=measured.run(Mode::candidate,count);
    const auto elapsed=std::chrono::duration<double,std::nano>(std::chrono::steady_clock::now()-start).count();
    check(result.error.empty() && result.serial==13ull*count &&
          result.products==(std::getenv("HALO2_REFERENCE_FRAME_CAMERA_PRODUCT") ? count : 0u),"Wrong benchmark route");
    std::cout<<elapsed/count<<'\n';
}
} // namespace

int main(int argc,char **argv)try {
    const std::string_view mode=argc>1 ? argv[1] : "direct";
    if(mode=="timing") {timing();return 0;}
    Checks checks{mode=="control"};
    for(Word i=0;i<(checks.control ? 8u : 512u);++i)checks.compare(Case::regular,i);
    if(!checks.control)
        for(unsigned i=unsigned(Case::separated);i<=unsigned(Case::trace_frame);++i)
            for(Word seed=0;seed<4;++seed)checks.compare(Case(i),seed*17u);
    const auto *stats=gather::camera_metrics();
    check(stats && stats->calls==checks.accepted && stats->inputs==2u*stats->calls &&
          stats->stores==11u*stats->calls,"Camera counters differ");
    if(!checks.control)check(stats->declined && checks.faults && checks.original,"Missing refusal coverage");
    std::cout<<"{\"cases\":"<<checks.total<<",\"accepted\":"<<checks.accepted
             <<",\"retained\":"<<checks.retained<<",\"faults\":"<<checks.faults
             <<",\"original\":"<<checks.original<<"}\n";
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
