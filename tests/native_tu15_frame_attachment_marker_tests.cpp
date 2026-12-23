// The validator authenticates 41970 and supplies the original six caller
// instructions. The standalone fixture uses the real effect dispatcher and
// gather owner. Only the outer World and its active receipt check are local.
#include "physics/runtime/native_tu15_attachment_schedule.hpp"
#include "physics/runtime/native_tu15_frame_attachment_kernel.hpp"
#include "physics/runtime/native_tu15_frame_gather_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include <chrono>
#include <iostream>
#include <random>
#include <string>

namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &services) {
        services.immutable_instruction_cursor.services_ = &services;
    }
};
}

namespace {
using namespace halo2;
using namespace halo2::physics_world_runtime_detail;
namespace transfer=native_frame_attachment;
namespace gather=native_frame_gather;
namespace marker=native_frame_marker;
namespace schedule=native_attachment_schedule_detail;
namespace logic=native_object_attachments::marker_attachments;
using Word=std::uint32_t;
using Services=SourcePhysicsWorldRuntimeServices;
using Abi=SourcePhysicsWorldRuntimeAbi;
using Serial=SourceRuntimeWriteSerial;
using Observer=SourcePhysicsContactRecordObserver;
using Store=SourcePhysicsContactRecordStore;
constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
constexpr Word top=0x600f0000u,base=top-8192u,sp=top-0x1cb0u,output=sp+0x40u;
constexpr Word data=0x61000000u,headers=data+0x80u,tags=data+0x120u,definition=data+0x200u;
constexpr Word body=data+0x300u,nodes=body+0x200u,model=data+0x700u,groups=data+0x800u,rows=data+0x900u;
constexpr Word object=0x26000004u,name=0x5a466002u;
void check(bool ok,const char *why) {if(!ok)throw std::runtime_error(why);}
bool same(const Abi &a,const Abi &b) {
    return a.gp==b.gp && a.eflags==b.eflags && a.fs_base==b.fs_base && a.xmm==b.xmm &&
        a.x87==b.x87 && a.x87_depth==b.x87_depth && a.x87_status==b.x87_status &&
        !a.active_mmx && !b.active_mmx && a.floating_point->mxcsr==b.floating_point->mxcsr &&
        a.floating_point->x87_control_word==b.floating_point->x87_control_word;
}

Word selected(Word address,SourcePhysicsContactImage) {return address;}
void dispatch(WorldState &s,Word target,Word site,bool tail) {s.required(site,target,tail);}
void literal(WorldState &s) {
#include "attachment_marker_call.inc"
}

enum class Mode { literal, ordinary, direct };
enum class Test {
    real, inherited, absent, empty, unnamed, maximum, callback, mutate_name, mutate_limit, late_watch,
    late_revoke, late_policy, late_fault, missing_object, missing_groups, missing_quaternion, missing_nodes,
    gather_refused, refused_output, refused_parent, observed, watched, guard,
    reject_limit, reject_name, reject_object, reject_push, reject_save,
    reject_result, every_store, anchored, wrong_owner, trace, trace_second, short_stack, split,
    shifted, stale_service, unsealed, wrong_thread, x87, direction, occupied, end
};
struct Result {
    Abi abi;
    SourceRuntimeMemory::Checkpoint bytes;
    std::vector<Store> observed;
    std::vector<Word> events,pages;
    std::string fault;
    std::uint64_t stores{},inputs{},calls{},emissions{},parents{},elapsed{};
    Word pc{},outer{},parent{},callback{},group{},emission{},rotation{},product{};
};

struct Fixture {
    Test test;
    SourceRuntimeMemory bank;
    Services services;
    Observer observe;
    Abi initial{};
    Word pc{};
    bool trace{},trace2{},guarded{},watched{},active=true;
    Result result;
    void put(Word at,const auto &value){bank.write(at,std::as_bytes(std::span(&value,1)));}
    void mount(Word at,Word size) {
        bank.mount(at,std::vector<std::byte>(size),SourceRuntimeMemory::Access::ReadWrite,"marker fixture");
    }
    void watch() {
        source_runtime_register_write_observer(bank,&result,[this](Word at,std::size_t n) {
            result.events.insert(result.events.end(),{pc,at,Word(n)});
        });
        watched=true;
    }
    struct Child {
        Fixture *self;
        static bool matches(const Services::RequiredOwner &fn,const void *identity) noexcept {
            const auto *actual=fn.target<Child>();
            return actual && actual->self==identity;
        }
        void operator()(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi,const Observer &observer)const {
            auto &f=*self;
            check(!call.tail && &memory==&f.bank,"unexpected marker child");
            auto &count=f.result;
            switch(call.target) {
            case 0xbad60u:check(call.instruction==0x41a21u,"marker caller");++count.outer;break;
            case 0xbacd0u:check(call.instruction==0xbad73u,"parent caller");++count.parent;break;
            case 0xfc510u:check(call.instruction==0xbad39u,"mode caller");++count.callback;break;
            case 0x1e11b0u:check(call.instruction==0xbadffu,"lookup caller");++count.group;break;
            case 0x1e1200u:check(call.instruction==0xbae18u,"emission caller");++count.emission;break;
            case 0x144910u:check(call.instruction==0x1e12a6u,"rotation caller");++count.rotation;break;
            case 0x145560u:check(call.instruction==0x1e12ebu,"product caller");++count.product;break;
            default:throw std::runtime_error("unexpected target");
            }
            native_weapon_effect_dispatch_tu15_run(memory,call.target,abi,f.services,observer);
            if(call.target==0xfc510u) {
                if(f.test==Test::mutate_name)f.put(sp-8u,name+1u);
                if(f.test==Test::mutate_limit)f.put(sp-4u,1u);
                if(f.test==Test::late_watch)f.watch();
                if(f.test==Test::late_revoke)f.active=false;
                if(f.test==Test::late_policy)f.services.required_owner_policy.owner=nullptr;
                if(f.test==Test::late_fault)throw std::runtime_error("mode callback fault");
            }
        }
    };

    Fixture(Test scenario,Word seed):test(scenario) {
        std::mt19937 rng(seed);
        const auto random=[&](){return Word(rng());};
        if(test==Test::split) {
            mount(base,sp-16u-base);
            mount(sp-16u,top+4096u-sp+16u);
        } else mount(base,12288u);
        mount(0x4f0414u,4u);
        mount(0x4ecbd0u,4u);
        mount(0x46a0d0u,0x60u);
        mount(data,0x1800u);
        put(0x46a0d0u,0x3f800000u);
        put(0x46a0ecu,0x358637bdu);
        put(0x46a11cu,0x40000000u);
        put(0x4f0414u,tags);
        put(0x4ecbd0u,data);
        put(data+0x44u,headers);
        put(headers+4u*12u+8u,test==Test::missing_object?0x70000000u:body);
        put(body,1u);
        const bool callback=test>=Test::callback && test<=Test::late_fault;
        put(body+4u,((seed&1u)<<10u)|Word(callback));
        put(body+0x14u,~0u);
        put(body+0xaau,std::uint8_t(2u));
        put(body+0x114u,std::uint16_t(3u*52u));
        put(body+0x116u,std::uint16_t(test==Test::missing_nodes?0x4000u:0x200u));
        put(body+0x11au,std::uint16_t(0x1c0u));
        if(test==Test::inherited) {
            constexpr auto child=data+0x1400u;
            put(headers+4u*12u+8u,child);
            put(headers+5u*12u+8u,body);
            put(child,1u);
            put(child+0x14u,0x37000005u);
            put(definition+2u,std::uint8_t(0x10u));
        }
        put(tags+0x18u,definition);
        put(definition+0x38u,2u);
        put(tags+0x28u,definition+0x80u);
        put(definition+0x84u,3u);
        put(tags+0x38u,model);
        put(model+0x58u,1u);
        put(model+0x5cu,test==Test::missing_groups?0x70000000u:groups);
        put(groups,name);
        const auto n=test==Test::maximum?68u:test==Test::empty?0u:test==Test::real?1u+seed%3u:3u;
        put(groups+4u,n);
        put(groups+8u,test==Test::missing_quaternion?data+0x17f0u:rows);
        for(Word i=0;i<3u*13u;++i)put(nodes+i*4u,random());
        for(Word i=0;i<n;++i) {
            auto row=rows+i*36u;
            put(row,std::uint8_t(0xff));
            put(row+2u,std::uint8_t(i%3u));
            for(Word j=4u;j<=32u;j+=4u)put(row+j,random());
            if((seed+i)%3u==0u)put(row+16u,std::array{0u,0u,0u,0x3f800000u});
        }
        if(test==Test::missing_quaternion)put(data+0x17f0u,std::uint8_t(0xff));
        for(auto &gp:initial.gp)gp=random();
        for(auto &vec:initial.xmm)for(auto &x:vec)x=random();
        initial.gp[0]=test==Test::unnamed?0u:test==Test::absent?name-1u:name;
        initial.gp[4]=test==Test::shifted?sp-4u:sp;
        initial.gp[6]=object;
        initial.eflags=(random()&0x8d5u)|2u;
        initial.fs_base=random();
        initial.x87_status=std::uint16_t(random()&0x7f3fu);
        initial.floating_point=SourcePhysicsFactoryFloatingPoint{0x37fu,0x1f80u|(random()&0xe07fu)};
        services.instruction=[this](Word next){pc=next;};
        services.instruction_cursor={&pc,&trace,&trace2,sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Child{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),this,
                                        &Child::matches};
        if(test!=Test::unsealed)PhysicsLiveWorldTu15::seal(services);
    }
    ~Fixture() {
        if(watched)source_runtime_unregister_write_observer(bank,&result);
        if(guarded)source_runtime_unregister_write_guard(bank,this);
    }
    static bool valid(const void *ctx,const transfer::Owner &owner,const Services &services)noexcept {
        const auto &f=*static_cast<const Fixture *>(ctx);
        return f.active && &f.services==&services && owner.receipts==ctx && &f.pc==&owner.cursor &&
               &owner.bank==&f.bank;
    }
    static bool unwatched(const void *ctx,Word at,std::size_t size)noexcept {
        const auto test=static_cast<const Fixture *>(ctx)->test;
        if(test==Test::refused_parent && at==sp-52u && size==16u)return false;
        if(test==Test::refused_output && at==output)return false;
        return test!=Test::anchored || at!=sp-32u;
    }
    void policies() {
        if(test==Test::wrong_owner)active=false;
        if(test==Test::trace)trace=true;
        if(test==Test::trace_second)trace2=true;
        if(test==Test::stale_service)services.required_owner_policy.owner=&bank;
        if(test==Test::wrong_thread)services.instruction_cursor.executor={};
        if(test==Test::x87){initial.x87_depth=1u;initial.x87[0]=-1.25L;}
        if(test==Test::direction)initial.eflags|=0x400u;
        if(test==Test::observed)observe=[this](const Store &event){result.observed.push_back(event);};
        if(test==Test::watched)watch();
        if(test>=Test::guard && test<=Test::reject_result) {
            source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t bytes) {
                result.events.insert(result.events.end(),{pc,at,Word(bytes)});
                if(test==Test::reject_limit && pc==0x41a17u)throw std::runtime_error("limit refused");
                if(test==Test::reject_name && pc==0x41a19u)throw std::runtime_error("name refused");
                if(test==Test::reject_object && pc==0x41a1au)throw std::runtime_error("object refused");
                if(test==Test::reject_push && pc==0x41a21u)throw std::runtime_error("call push refused");
                if(test==Test::reject_save && at==sp-32u)throw std::runtime_error("save refused");
                if(test==Test::reject_result && at>=output && at<top)throw std::runtime_error("result refused");
            });
            guarded=true;
        }
    }
    Result run(Mode mode,Word iterations=1u) {
        Serial counter(bank,Serial::Visibility::CallBoundary);
        transfer::Owner owner{bank,counter,this,pc,test==Test::short_stack?sp-24u:base,top+4096u,unwatched};
        WorldState state{bank,observe,services,SourcePhysicsContactImage::TitleUpdate15};
        auto route=[](WorldState &v,Word target,Word site){v.required(site,target,false);};
        schedule::Schedule<WorldState,decltype(route)> frame(state,&pc,nullptr,route);
        transfer::Scope scope(owner,services,this,valid,{},transfer::submit_marker);
        if(mode==Mode::direct && !transfer::reference()) {
            auto original=bank.checkpoint();
            auto caller=initial;caller.gp[4]=top;caller.gp[0]=0x1ca0u;
            state.load(caller);frame.load();
            check(scope.prepare(caller,{0u,object}),"41970 caller refused");
            frame.allocate();
            check(frame.reservation.accepted,"41970 reservation refused");
            bank.restore(original);
        }
        policies();
        std::optional<Serial> watch_serial;
        if(test==Test::every_store)watch_serial.emplace(bank);
        halo2::detail::SourceRuntimeDirtyPages dirty(bank);
        gather::Scope transforms(owner,services);
        const gather::Provider refuse{nullptr,nullptr,[](const void*,gather::Memory &,Abi &,const Services &,
                Word *,Word &,const Word *){return false;},
            [](const void*,gather::Memory &,Abi &,const Services &,Word *){return false;}};
        if(test==Test::gather_refused)gather::Provider::current=&refuse;
        const marker::Provider occupied{nullptr,nullptr};
        if(test==Test::occupied)marker::Provider::current=&occupied;
        const auto *old=marker::Provider::current;
        auto *stats=transfer::marker_metrics();
        auto *emission=marker::emission::counts();
        auto *parents=marker::metrics();
        auto *matrices=gather::metrics();
        const auto reads=stats?stats->inputs:0,calls=stats?stats->calls:0,emitted=emission?emission->calls:0;
        const auto selected=parents?parents->world:0,products=matrices?matrices->world_markers:0;
        const auto stores=counter.load();
        const auto start=std::chrono::steady_clock::now();
        try {
            for(Word i=0;i<iterations;++i) {
                state.load(initial);
                if(mode==Mode::literal) {literal(state);pc=0x41a26u;}
                else {
                    frame.load();frame.after_call();
                    logic::Walk walk{};
                    walk.object=initial.gp[6];walk.attachment=initial.gp[5];walk.index=initial.gp[7];
                    frame.find_markers(walk,initial.gp[0],initial.gp[4]+0x40u);
                    frame.publish(0x41a26u);
                }
            }
        } catch(const std::exception &e){result.fault=e.what();}
        const auto stop=std::chrono::steady_clock::now();
        check(marker::Provider::current==old,"marker authorization escaped its call");
        if(test==Test::occupied)marker::Provider::current=nullptr;
        result.abi=state.save();
        _mm_setcsr(0x1f80);
        result.elapsed=std::chrono::duration_cast<std::chrono::nanoseconds>(stop-start).count();
        result.pc=pc;result.bytes=bank.checkpoint();result.stores=counter.load()-stores;
        result.calls=stats?stats->calls-calls:0;result.inputs=stats?stats->inputs-reads:0;
        result.emissions=emission?emission->calls-emitted:0;
        result.parents=parents?parents->world-selected:0;
        check(!matrices || matrices->world_markers==products,"retried a gather decision");
        dirty.drain([&](Word at){result.pages.push_back(at);});
        return std::move(result);
    }
};

void equal(const Result &reference,const Result &actual,Test test,Word seed) {
    if(!same(reference.abi,actual.abi) || reference.bytes!=actual.bytes || reference.events!=actual.events ||
       reference.pc!=actual.pc || reference.observed!=actual.observed || reference.stores!=actual.stores ||
       reference.fault!=actual.fault || reference.pages!=actual.pages || reference.callback!=actual.callback ||
       reference.rotation!=actual.rotation || reference.product!=actual.product) {
        std::cerr<<"test "<<int(test)<<" seed "<<seed<<" ABI "<<same(reference.abi,actual.abi)
            <<" memory "<<(reference.bytes==actual.bytes)<<" events "<<(reference.events==actual.events)
            <<" writes "<<reference.stores<<'/'<<actual.stores<<" PC "<<std::hex<<reference.pc<<'/'<<actual.pc
            <<std::dec<<" error "<<reference.fault<<'/'<<actual.fault<<'\n';
        throw std::runtime_error("marker boundary changed");
    }
}
void validate(Word rounds) {
    std::uint64_t checks{},faults{},admitted{},parents{},emissions{},stores{},callbacks{},literal_checks{};
    for(auto index=0;index<int(Test::end);++index) {
        const auto test=Test(index);
        for(Word seed=0;seed<(test==Test::real?rounds:std::min(rounds,6u));++seed) {
            const auto ordinary=Fixture(test,seed).run(Mode::ordinary);
            const auto direct=Fixture(test,seed).run(Mode::direct);
            equal(ordinary,direct,test,seed);
            equal(Fixture(test,seed).run(Mode::literal),direct,test,seed);
            ++literal_checks;
            const bool fault=(test>=Test::late_fault && test<=Test::missing_nodes) ||
                             (test>=Test::reject_limit && test<=Test::reject_result);
            const bool fast=test<Test::observed && !transfer::reference() && !transfer::marker_reference();
            if(fault!=!direct.fault.empty() || direct.outer!=(fast?0u:ordinary.outer) ||
               direct.calls!=Word(fast) || direct.inputs!=direct.calls) {
                std::cerr<<"test "<<index<<" seed "<<seed<<" calls "<<direct.calls<<" inputs "<<direct.inputs
                    <<" outer "<<ordinary.outer<<'/'<<direct.outer<<" error "<<direct.fault<<'\n';
                throw std::runtime_error("unexpected marker route");
            }
            if(test>=Test::callback && test<=Test::late_fault)check(direct.callback==1u,"lost mode callback");
            if(test==Test::late_revoke || test==Test::late_policy || test==Test::late_watch)
                check(direct.group==1u && direct.emission==1u,"stale owner after callback");
            if(test==Test::mutate_name)check(!(direct.abi.gp[0]&65535u),"ignored live name");
            if(test==Test::mutate_limit)check((direct.abi.gp[0]&65535u)==1u,"ignored live capacity");
            if(test==Test::refused_parent)check(direct.parent==1u,"ignored parent rejection");
            if(test==Test::refused_output)check(direct.emission==1u,"ignored emission rejection");
            if(test==Test::gather_refused)check(direct.product==3u && direct.rotation==3u,"gather precedence");
            if(test==Test::maximum)check((direct.abi.gp[0]&65535u)==65u,"capacity overflow");
            if(test==Test::real) {
                check((direct.abi.gp[0]&65535u)==1u+seed%3u,"unexpected marker count");
                check(ordinary.outer==1u && ordinary.parent==1u && ordinary.group==1u &&
                      ordinary.emission==1u,"ordinary dispatcher control not reached");
                if(fast)check(!direct.parent && !direct.group && !direct.emission &&
                    direct.parents==1u && direct.emissions==1u,"typed child missing");
            }
            ++checks;faults+=fault;admitted+=direct.calls;parents+=direct.parents;
            emissions+=direct.emissions;stores+=direct.stores;callbacks+=direct.callback;
        }
    }
    std::cout<<"checks "<<checks<<" literal "<<literal_checks<<" faults "<<faults<<" direct "<<admitted
        <<" parents "<<parents<<" emissions "<<emissions<<" callbacks "<<callbacks<<" stores "<<stores<<'\n';
}
void timing(Word rounds) {
    constexpr Word iterations=2048;
    for(Word i=0;i<=rounds;++i) {
        for(auto test:{Test::real,Test::absent}) {
            Result ordinary,direct;
            auto benchmark=[&](Mode mode){return Fixture(test,0).run(mode,iterations);};
            if(i&1u) {ordinary=benchmark(Mode::ordinary);direct=benchmark(Mode::direct);}
            else {direct=benchmark(Mode::direct);ordinary=benchmark(Mode::ordinary);}
            equal(ordinary,direct,test,0);
            check(ordinary.fault.empty() && ordinary.outer==iterations && direct.outer==0u,"timing control");
            if(i)std::cout<<"pair "<<(test==Test::real?"one":"absent")<<' '
                <<ordinary.elapsed<<' '<<direct.elapsed<<' '<<iterations<<'\n';
        }
    }
}
}
int main(int argc,char **argv) {
    if(argc==3 && std::string(argv[1])=="timing")timing(std::stoul(argv[2]));
    else validate(argc==2?std::stoul(argv[1]):128u);
}
