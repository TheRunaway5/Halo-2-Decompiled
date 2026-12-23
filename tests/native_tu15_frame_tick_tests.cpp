#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_tick_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include <iostream>
#include <map>
#include <random>

namespace {
using namespace halo2;
namespace frame=native_frame_tick;
namespace b=native_object_tick_detail;
namespace obj=native_object_update;
using State=physics_world_runtime_detail::WorldState;
using Storage=SourceRuntimeMemory;
using Phase=frame::Phase;
using Routes=frame::Actions<State>;
using U=std::uint32_t;
enum class Route {original,adapter,typed};
constexpr unsigned random_cases=384,nested_cases=8;
constexpr U players=0x1000000,globals=0x1010000,array=0x1020000,rows=0x1030000,
    mask=0x1040000,bodies=0x1050000,game=0x1060000,clusters=0x1070000,types=0x1080000,
    stack=0x600f0000;
void need(bool test,const char *text) {if(!test)throw std::runtime_error(text);}
void put(Storage& m,U at,U value,unsigned size=4) {
    m.write(at,std::as_bytes(std::span(&value,1)).first(size));
}
U get(Storage& m,U at) {
    U value;
    std::memcpy(&value,m.view(at,4).data(),4);
    return value;
}
struct Call {
    U target,flags;
    std::array<U,8> registers;
    std::array<U,8> words;
    bool operator==(const Call&)const=default;
};
struct Result {
    Storage::Checkpoint output;
    std::vector<Call> calls;
    std::string fault;
    U cursor{};
    std::uint64_t serial{};
    b::Registers<State> state;
    frame::Counts counts;
};
namespace original {
// Keep the original five function bodies untouched. Both executions call
// the same synthetic external children and capture their incoming state.
using namespace halo2::physics_world_runtime_detail;
Routes *actions{};
U sign_extend(U value,unsigned width) {
    if(width==1)return U(std::int32_t(std::int8_t(value)));
    if(width==2)return U(std::int32_t(std::int16_t(value)));
    throw std::runtime_error("Unexpected sign extension width");
}
void dispatch(WorldState& s,U target,U pc,bool){actions->dispatch(s,target,pc);}
void run_10e630(WorldState& s){actions->attach(s);}
void run_be850(WorldState& s){actions->move(s);}
void run_10e710(WorldState& s){actions->transform(s);}
void run_102910(WorldState& s){actions->finish(s);}
void run_ba3e0(WorldState& s){actions->detach(s);}
void run_ba490(WorldState& s){actions->release(s);}
void run_c13b0(WorldState& s){actions->tail(s);}
void run_1d5790(WorldState& s){actions->timers(s);}
void run_c0910(WorldState& s){actions->lights(s);}
void run_1d6fb0(WorldState& s){actions->cluster(s);}
#include "tick_reference.inc"
}
// Inject a failed data access at its original instruction, before the
// transfer. The compatibility stack has already passed admission.
struct FaultMemory final:SourcePhysicsContactMemory {
    Storage& data;
    U& cursor;
    using Site=std::pair<U,unsigned>;
    using Sites=std::map<Site,std::vector<unsigned>>;
    const Site fault;
    mutable std::map<U,unsigned> visits;
    Sites *sites;
    const unsigned seed;
    FaultMemory(Storage& storage,U& pc,Site at,Sites *log,unsigned value)
        :data(storage),cursor(pc),fault(at),sites(log),seed(value){}
    void check(U address) const {
        if(address>=stack-4096u && address<=stack+4u)return;
        if(!sites && cursor!=fault.first)return;
        const auto visit=++visits[cursor];
        // Repeat on a different activation or row, including a bit-vector
        // word boundary. The first four seeds retain the ordinary cases.
        if(sites && (visit==1 || visit==2 || visit==33)) {
            auto& seeds=(*sites)[{cursor,visit}];
            if(seeds.size()<4 || seed>=random_cases)seeds.push_back(seed);
        }
        if(cursor==fault.first && visit==fault.second)throw std::runtime_error("Injected data access");
    }
    void read(U at,std::span<std::byte> v) const override {check(at);data.read(at,v);}
    void write(U at,std::span<const std::byte> v) override {check(at);data.write(at,v);}
};
struct Fixture {
    Storage data;
    Result result;
    SourcePhysicsContactRecordObserver observer;
    const unsigned seed;
    Routes actions;
    static inline Fixture* live;
    explicit Fixture(unsigned seed,bool fragmented=false):seed(seed) {
        live=this;
        actions={reference_object,child<0x10e630u,4>,child<0xbe850u,4>,child<0x10e710u,0>,
            child<0x102910u,0>,child<0xba3e0u,8>,child<0xba490u,8>,child<0xc13b0u,0>,
            child<0x1d5790u,0>,reference_types,child<0xc0910u,4>,child<0x1d6fb0u,0>,
            [](State& s,U target,U){live->service(s,target,target==0xbda50u || target==0xb37a0u?0:4);}};
        std::mt19937 rng(seed);
        auto mount=[&](U start,U n) {
            data.mount(start,std::vector<std::byte>(n),Storage::Access::ReadWrite,"tick");
        };
        for(auto at:{obj::globals::object_globals,obj::globals::object_headers,obj::globals::clusters,
                     obj::globals::game_globals,obj::globals::player_roots})mount(at,4);
        mount(obj::globals::object_type_definitions,16);
        mount(players,0x2000);mount(globals,16);mount(game,32);mount(clusters,0x80);
        if(fragmented) {
            // Reject speculative whole-table and two-entry chain borrows.
            // Each scalar keeps exactly the storage of the ordinary case.
            mount(array,0x40);mount(array+0x40,0x10);
            for(U at=types;at<types+0x800;at+=0x200u) {
                mount(at,0x88);mount(at+0x88,4);mount(at+0x8c,4);mount(at+0x90,0x170);
            }
        } else {mount(array,0x50);mount(types,0x800);}
        mount(mask,12);mount(bodies,0x8000);mount(stack-4096u,8192u);
        if(seed%7==0) {mount(rows,12*5);mount(rows+12*5,12*59);}
        else mount(rows,12*64);
        put(data,obj::globals::player_roots,players);put(data,obj::globals::object_globals,globals);
        put(data,obj::globals::game_globals,game);put(data,game+12,4+seed%4);
        put(data,obj::globals::object_headers,array);put(data,obj::globals::clusters,clusters);
        put(data,clusters+0x44,clusters+0x50);
        const U limit=seed%13==0?0:34u+rng()%31;
        put(data,array+0x24,12);put(data,array+0x38,limit);
        put(data,array+0x44,rows);put(data,array+0x48,mask);
        put(data,mask,rng()|0x105u);put(data,mask+4,rng()&0x3fffffffu);
        for(U i=0;i<4;++i) {
            const auto definition=types+0x200u*i;
            put(data,obj::globals::object_type_definitions+4*i,definition);
            if(i)put(data,definition+0x84,definition+0x100);
            if(i>1)put(data,definition+0x140,0x300000u+i);
        }
        for(U i=0;i<64;++i) {
            const auto body=bodies+i*0x200u;
            auto flags=rng()&63u;
            if(i==0)flags=seed%2==0?3:11;
            put(data,rows+12*i,0x1234u+(flags<<16));put(data,rows+12*i+8,body);
            put(data,body+0xc,~0u);put(data,body+0x10,i==0?0x12340002u:~0u);
            put(data,body+0xaa,rng()%4u,1);
            put(data,body+0xb3,rng()%3u,1);
            put(data,body+0xb4,rng()%2u?~0u:0x22110000u);
            put(data,body+0xc0,i?(rng()&0x4cu):0x44u,1);
            put(data,body+0xd8,rng()%2u,1);
            put(data,body+0x12a,rng()%2u?0xffffu:0x150u,2);
            put(data,body+0x150u+0x68u,rng()%2u?~0u:0xabcdu);
        }
        put(data,players+0x1d80,seed%4);
        for(U i=0;i<3;++i)put(data,players+0x1d00+i*4,0x12340000u+i);
        put(data,stack,0x60300000u);
        if(seed%17==7)put(data,rows+8,0x13f0fc0u);
        if(seed%19==2)put(data,array+0x48,0xffffffffu);
        if(seed%23==3)put(data,players+0x1d00,0x1111ffffu);
        if(seed>=random_cases) {
            // An awake hierarchy with a sibling, a signed game mode and
            // a two-entry type chain. Unchanged children may go to sleep.
            put(data,game+12,0x80u,1);
            put(data,players+0x1d80,1);
            put(data,array+0x38,33);put(data,mask,1);put(data,mask+4,1);
            put(data,types+0x400+0x88,types+0x500);
            for(U i=0;i<8;++i) {
                const U body=bodies+i*0x200u;
                put(data,rows+12*i+2,seed%2?11:3,1);
                put(data,body+0x10,i<6?0x12340001u+i:~0u);
                put(data,body+0xaa,2,1);put(data,body+0xb3,0,1);
            }
            put(data,bodies+0x200+0xc,0x12340007u);
        }
    }
    template<U target,U bytes> static void child(State& s){live->service(s,target,bytes);}
    static void reference_types(State& s) {
        frame::TypesBase<State> f(s,&live->result.cursor,nullptr,live->actions.dispatch);
        f.load();f.run();
    }
    static void reference_object(State& s) {
        auto& a=live->actions;
        frame::ObjectBase<State> f(s,&live->result.cursor,nullptr,a.dispatch,a.timers,
                                    a.types,a.lights,a.update,a.cluster);
        f.load();f.run();
    }
    void service(State& s,U target,U bytes) {
        Call call{target,s.flags.bits(),s.gp,{}};
        for(U i=0;i<call.words.size();++i)call.words[i]=get(data,s.gp[4]+i*4u);
        result.calls.push_back(call);
        if(result.calls.size()>512)throw std::runtime_error("Excess calls");
        // A real child can alter the very next datum, the scan limit,
        // or the backing at the same address while the caller is suspended.
        if(result.calls.size()==1 && seed%5==1) {
            const U bits=get(data,mask);
            data.release(mask);
            data.mount(mask,std::vector<std::byte>(12),Storage::Access::ReadWrite,"rebound");
            put(data,mask,bits^0xf0u);put(data,array+0x38,30u);
            put(data,rows+12*4,0x30000u|0xbcdeu);
        }
        if(seed%11==2 && result.calls.size()==3)throw std::runtime_error("Child fault");
        const U v=target^U(result.calls.size())^seed;
        put(data,globals+8u,v);
        if(seed>=random_cases && (seed&2u) && target==0xc0910u) {
            const auto header=rows+12*obj::handle_index(call.words[1]);
            put(data,header+2,get(data,header+2)|obj::header_flags::moved,1);
        }
        s.gp[0]=(v<<8)|(seed>=random_cases?0u:v&1);s.gp[1]=~v;s.gp[2]=v*39;
        s.flags.load(v&0x8d5u);
        s.xmm[2]=_mm_castsi128_ps(_mm_set1_epi32(int(v)));
        s.gp[4]+=4u+bytes;
    }
    Result run(Phase phase,Route route,FaultMemory::Site fault={},FaultMemory::Sites *sites=nullptr,
               U admitted=4096u) {
        SourcePhysicsWorldRuntimeServices services;
        services.instruction=[&](U pc){result.cursor=pc;};
        FaultMemory probe{data,result.cursor,fault,sites,seed};
        SourcePhysicsContactMemory& storage=fault.first || sites?static_cast<SourcePhysicsContactMemory&>(probe):data;
        State state{storage,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        SourcePhysicsWorldRuntimeAbi abi{};
        abi.eflags=2;
        for(unsigned i=0;i<8;++i)abi.gp[i]=U(seed*123201+i*37u);
        abi.gp[4]=stack;
        state.load(abi);
        SourceRuntimeWriteSerial serial(data,SourceRuntimeWriteSerial::Visibility::CallBoundary);
        const frame::Owner owner{data,serial,this,result.cursor,stack-admitted,stack+4u};
        frame::Execution context{owner,&result.counts};
        auto& a=actions;
        try {
            if(route==Route::typed) {
                original::actions=&a;
                a.update=original::run_be4a0;
                frame::execute(context,phase,state,a);
            }
            else if(route==Route::original) {
                original::actions=&a;
                switch(phase) {
                case Phase::update:original::run_b8f40(state);break;
                case Phase::move:original::run_b9090(state);break;
                case Phase::late:original::run_b9180(state);break;
                }
            }
            else switch(phase) {
            case Phase::update: {
                frame::UpdateBase<State> f(state,&result.cursor,nullptr,a.update,a.attach);
                f.load();f.run();break;
            }
            case Phase::move: {
                frame::MoveBase<State> f(state,&result.cursor,nullptr,a.move,a.transform,a.finish);
                f.load();f.run();break;
            }
            case Phase::late: {
                frame::LateBase<State> f(state,&result.cursor,nullptr,a.update,a.move,a.finish,a.detach,a.release,a.tail);
                f.load();f.run();break;
            }
            }
        }catch(const std::exception& e){result.fault=e.what();}
        result.state=b::Registers<State>::capture(state);
        result.serial=serial.load();
        result.output=data.checkpoint();
        return std::move(result);
    }
};
void check(const Result& expected,const Result& result) {
    need(result.fault==expected.fault,"Different fault");
    need(result.cursor==expected.cursor,"Different final instruction");
    need(result.calls==expected.calls,"Different child inputs");
    need(result.output==expected.output,"Different storage or partial result");
    need(result.serial==expected.serial,"Lost observed writes");
    need(result.state.same(expected.state),"Different register, flag or arithmetic state");
}
// Give BE557 the same entry, descriptor and no-parameters return as the
// selected World damage owner. Stop at the first different continuation.
namespace damage_test {
using Services=SourcePhysicsWorldRuntimeServices;
using Serial=SourceRuntimeWriteSerial;
namespace entry=native_damage_update_entry_detail;
namespace finish=native_damage_update_return_detail;
enum class Case { ordinary, immunity, active, alias, missing, split, partial, anchor,
                  guard, observer, every, trace, entry_observer, wrapped, callback_fault };
struct Outcome {
    Result result;
    std::vector<U> pages,events;
    unsigned calls{};
};
struct Service {
    const Services *services;
    Outcome *out;
    void operator()(SourcePhysicsContactMemory& memory,const SourcePhysicsContactRuntimeCall& call,
                    SourcePhysicsContactRuntimeAbi& abi,const SourcePhysicsContactRecordObserver& observe)const {
        need(call.instruction==0xbe557u && call.target==0xd8330u && !call.tail,"Wrong damage call");
        ++out->calls;
        State s{memory,observe,*services,SourcePhysicsContactImage::TitleUpdate15};
        s.load(abi);
        auto describe=[](State& state) {
            physics_world_runtime_detail::damage_model_lookup_native_tu15(state,
                [&](U,U pc){state.services.instruction(pc);});
        };
        auto select=[](U key)->U {
            switch(key) {
            case 0x4e78d0u:return 0x4ecbd0u;
            case 0x4edf18u:return 0x4f3218u;
            case 0x4fcdbcu:return 0x5020bcu;
            case 0xd7160u:return 0xd80a0u;
            default:throw std::logic_error("Unknown damage operand");
            }
        };
        auto notify=[](State&){throw std::logic_error("Unexpected damage notification");};
        auto *pc=&out->result.cursor;
        auto next=entry::Resume::retained;
        try {
            entry::Frame<State,decltype(describe),decltype(select)> first{s,pc,nullptr,describe,select,next};
            first.load();first.run();
            if(next!=entry::Resume::finish)throw std::runtime_error("Active damage continuation");
            finish::Frame<State,decltype(notify)> last{s,pc,nullptr,notify,finish::Entry::unchanged};
            last.load();last.run();
        }catch(...){abi=s.save();throw;}
        abi=s.save();
    }
    static bool matches(const Services::RequiredOwner& callback,const void *owner)noexcept {
        const auto *child=callback.target<Service>();
        return child && child->services==owner;
    }
};

Outcome run(Case test,U seed,bool direct) {
    Outcome out;
    auto& result=out.result;
    Storage data;
    const U sp=stack+(seed*4u)%160u;
    const U handle=0xc0130003u,definition=types+0x400u,model=types+0x820u;
    auto mount=[&](U at,U size) {
        data.mount(at,std::vector<std::byte>(size,std::byte{0x96}),Storage::Access::ReadWrite,"damage");
    };
    for(U at:{0x4ecbd0u,0x4f0414u,0x4f3218u,0x5020bcu})mount(at,4);
    mount(array,0x50);mount(rows,0x80);mount(bodies,0x160);mount(types,0x1000);mount(game,0x40);
    if(test==Case::partial)mount(sp-128,144);
    else if(test==Case::split){mount(sp-180,99);mount(sp-81,97);}
    else mount(sp-180,196);
    put(data,0x4ecbd0u,array);put(data,array+0x44u,rows);put(data,rows+44u,bodies);
    put(data,bodies,0x89ae0002u);
    put(data,0x4f0414u,types);
    put(data,types+40u,test==Case::alias?sp-0x3cu:definition);
    put(data,definition+0x38u,seed%4?0x105b0003u:~0u);
    put(data,types+56u,test==Case::missing?0xfffffff0u:model);
    put(data,model+0x60u,seed%4==1?0x80000100u:seed%4==2?0u:0x12100u);
    put(data,model+0x64u,test==Case::active?types+0xb00u:0u);
    put(data,types+0xbbcu,0u);
    put(data,bodies+0xaau,test==Case::immunity?33u:seed/4u,1);
    put(data,0x4f3218u,game);put(data,game+8u,seed%3?1u:0u);
    put(data,0x5020bcu,seed%5?0x97u:0u,1);
    put(data,bodies+0x13cu,test==Case::immunity?123u:~0u);
    Services services;
    const std::array<U,3> sites{0x38846eu,0x21f590u,0x33b595u};
    bool trace{};
    services.instruction=[&](U pc){result.cursor=pc;if(trace)out.events.push_back(pc);};
    services.instruction_cursor={&result.cursor,&trace,nullptr,sites,std::this_thread::get_id(),
                                 &services.instruction.target_type(),true};
    services.required_owner=Service{&services,&out};
    services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                    &services,&Service::matches};
    SourcePhysicsContactRecordObserver observe;
    State s{data,observe,services,SourcePhysicsContactImage::TitleUpdate15};
    SourcePhysicsWorldRuntimeAbi abi{};
    abi.gp={seed*313u,0x124u,0x17f9u,0x47da8102u,sp,bodies,0xf70e3abcu,handle};
    abi.eflags=0x8d7u;
    s.load(abi);
    // Model policy changes, new observers or a replacement service after
    // the parent state has already cached its instruction cursor.
    trace=test==Case::trace;
    if(test==Case::wrapped || test==Case::callback_fault)
        services.required_owner=[&,child=services.required_owner](auto& m,const auto& c,auto& a,const auto& o) {
            child(m,c,a,o);
            if(test==Case::callback_fault){a.gp[2]=0x135bu;throw std::runtime_error("damage callback");}
        };
    if(test==Case::observer)observe=[&](const auto& event){out.events.push_back(event.instruction);};
    if(test==Case::guard)source_runtime_register_write_guard(data,&out,[&](U at,std::size_t){
        out.events.push_back(at);
        if(at==sp-136u)throw std::runtime_error("damage guard");
    });
    std::optional<SourcePhysicsEntryObserverBinding> binding;
    if(test==Case::entry_observer)binding.emplace(data,[&](bool start,U pc,const auto&){out.events.push_back(pc+start);});
    std::optional<Serial> every;
    if(test==Case::every)every.emplace(data);
    Serial serial(data,Serial::Visibility::CallBoundary);
    detail::SourceRuntimeDirtyPages dirty(data);
    const frame::Owner owner{data,serial,&test,result.cursor,sp-180u,sp+16u,
        [](const void *p,U,std::size_t)noexcept{return *static_cast<const Case*>(p)!=Case::anchor;}};
    frame::Execution execution{owner,&result.counts,direct?&services:nullptr};
    Routes actions{};
    actions.dispatch=[](State& state,U target,U pc){state.required(pc,target,false);};
    frame::Object<State> parent(execution,s,actions,handle,0xbe55cu,false);
    frame::Object<State>::Update update{handle,0,bodies,~0u,std::uint8_t(abi.gp[0]|abi.gp[3])};
    try {parent.damage(update);}catch(const std::exception& e){result.fault=e.what();}
    if(test==Case::guard)source_runtime_unregister_write_guard(data,&out);
    result.state=b::Registers<State>::capture(s);
    result.serial=serial.load();
    result.output=data.checkpoint();
    dirty.drain([&](U page){out.pages.push_back(page);});
    return out;
}

void check_calls() {
    unsigned admitted{},routed{};
    const auto compare=[&](Case test,U seed) {
        const auto expected=run(test,seed,false),actual=run(test,seed,true);
        check(expected.result,actual.result);
        need(actual.pages==expected.pages && actual.events==expected.events,"Damage pages or observation changed");
        const bool fast=test==Case::ordinary && !frame::damage::reference();
        const auto& counts=actual.result.counts;
        admitted+=counts.unchanged_damage;
        routed+=counts.routed_damage;
        need(counts.unchanged_damage==fast && counts.routed_damage==!fast &&
             counts.used==1 && counts.boundaries[0].route==(fast?frame::Route::direct:frame::Route::routed) &&
             expected.calls==1 && actual.calls==!fast,"Damage owner admission changed");
        if(test==Case::ordinary)need(actual.result.fault.empty() && actual.result.serial==9 &&
                                     actual.result.cursor==0xd8ba7u,"Damage residue or return changed");
        if(test==Case::immunity)need(actual.result.serial==10,"Missing immunity store");
        if(test==Case::active)need(actual.result.fault=="Active damage continuation","Lost damage continuation");
        if(test==Case::guard)need(actual.result.fault=="damage guard" && actual.result.cursor==0xd8358u,
                                  "Lost model call interruption");
        if(test==Case::entry_observer)need(actual.events==std::vector<U>{0xd80a1u,0xd80a0u},
                                          "Lost model entry observer");
        if(test==Case::callback_fault)need(actual.result.fault=="damage callback" &&
                                         actual.result.state.gp[2]==0x135bu,"Interrupted child state lost");
    };
    for(U i=0;i<1024u;++i)compare(Case::ordinary,i);
    for(auto test:{Case::immunity,Case::active,Case::alias,Case::missing,Case::split,Case::partial,Case::anchor,
                   Case::guard,Case::observer,Case::every,Case::trace,Case::entry_observer,Case::wrapped,Case::callback_fault})
        compare(test,7u);
    std::cout<<"BE557 damage comparisons: direct="<<admitted<<" routed="<<routed<<'\n';
}
} // namespace damage_test

void check_held_scan() {
    enum class Policy {ordinary,watched,rebound};
    const auto run=[](Route route,Policy policy) {
        Fixture f(1);
        put(f.data,array+0x38,64);put(f.data,mask,~0u);put(f.data,mask+4,~0u);
        for(U i=0;i<64;++i)put(f.data,rows+12*i+2,i%2?obj::header_flags::held:0,1);
        unsigned writes{};
        if(policy==Policy::watched) {
            source_runtime_register_write_observer(f.data,&writes,[&](U at,std::size_t n) {
                if(at>=rows && at<rows+12*64 && n==1)++writes;
            });
        }
        if(policy==Policy::rebound) {
            f.observer=[&](const auto& event) {
                if(event.instruction!=0xb9244u || ++writes!=1)return;
                f.data.release(mask);
                f.data.mount(mask,std::vector<std::byte>(12),Storage::Access::ReadWrite,"replaced");
                put(f.data,mask,5);
            };
        }
        auto result=f.run(Phase::late,route);
        if(policy==Policy::watched) {
            source_runtime_unregister_write_observer(f.data,&writes);
            need(writes==64,"Held stores bypassed a subscriber");
        }
        if(policy==Policy::rebound)need(writes==2,"Continued scanning a replaced bitmap");
        need(result.fault.empty(),"Unexpected fault in the dense post-update scan");
        return result;
    };
    const auto expected=run(Route::original,Policy::ordinary);
    const auto ordinary=run(Route::typed,Policy::ordinary);
    const auto watched=run(Route::typed,Policy::watched);
    check(expected,ordinary);check(expected,watched);
    check(run(Route::original,Policy::rebound),run(Route::typed,Policy::rebound));
    need(ordinary.counts.table_views+60<=watched.counts.table_views,"Held stores still rebind each row");
    std::cout<<"64 occupied rows, watched table views="<<watched.counts.table_views
             <<" ordinary table views="<<ordinary.counts.table_views<<'\n';
}
void check_sparse_scan() {
    enum class Bitmap {empty,sparse,missing};
    for(const auto phase:{Phase::update,Phase::move,Phase::late})
    for(const U limit:{1,31,32,33,45,63,64})
    for(const auto bitmap:{Bitmap::empty,Bitmap::sparse,Bitmap::missing}) {
        const auto run=[&](Route route) {
            Fixture f(0);
            put(f.data,array+0x38,limit);
            put(f.data,mask,bitmap==Bitmap::sparse?0xc0000000u:0u);
            put(f.data,mask+4,bitmap==Bitmap::sparse?0x80001001u:0u);
            if(bitmap==Bitmap::missing) {
                // No whole-bitmap view is possible. A fault can first
                // occur at the next word, after 32 successful probes.
                f.data.release(mask);
                f.data.mount(mask,std::vector<std::byte>(4),Storage::Access::ReadWrite,"short mask");
            }
            return f.run(phase,route);
        };
        const auto expected=run(Route::original);
        const auto result=run(Route::typed);
        check(expected,result);
        const bool fault=bitmap==Bitmap::missing && limit>32;
        need(!result.fault.empty()==fault,"Unexpected bitmap fault");
        if(fault)need(result.cursor==(phase==Phase::update?0xb8ff1u:
            phase==Phase::move?0xb9117u:0xb91c1u),"Wrong second-word instruction");
        if(bitmap==Bitmap::empty) {
            const U passes=phase==Phase::late?2:1;
            need(result.counts.table_fields==passes*(2+(limit+31)/32),"Re-read a clear bitmap word");
        }
    }
}
}
#include "native_tu15_type_update_tests.hpp"
#include "native_tu15_frame_update_calls_tests.hpp"
int main(int argc,char **argv)try {
    type_input_test::check_calls();
    update_call_test::check_calls();
    if(argc==2 && std::string_view(argv[1])=="--type-objects")return 0;
    // A service that unwinds must finish its own interval. Dropped
    // targets still increment the count and never consult the clock.
    {
        frame::Counts rows;
        static std::uint64_t now{};
        { const auto disabled=rows.visit(1,2,frame::Route::callback); }
        rows.sample=[]() noexcept {return now+=7u;};
        try {
            const auto call=rows.visit(1,2,frame::Route::callback);
            const auto nested=rows.visit(1,3,frame::Route::callback);
            throw 1;
        } catch(int) {}
        need(rows.used==2 && rows.boundaries[0].calls==2 &&
             rows.boundaries[0].elapsed_ns==21 && rows.boundaries[1].elapsed_ns==7,
             "Incorrect service interval");
        for(unsigned i=rows.used;i<rows.boundaries.size();++i) {
            const auto timing=rows.visit(2,i,frame::Route::direct);
        }
        const auto end=now;
        { const auto dropped=rows.visit(3,0,frame::Route::direct); }
        need(end==now && rows.omitted==1 && rows.services==rows.boundaries.size()+2,
             "Dropped service changed timing or accounting");
    }
    damage_test::check_calls();
    check_held_scan();
    check_sparse_scan();
    std::size_t calls{},faults{},objects{},types{},fields{};
    std::map<Phase,FaultMemory::Sites> sites;
    for(auto phase:{Phase::update,Phase::move,Phase::late})for(unsigned i=0;i<random_cases+nested_cases;++i) {
        const auto expected=Fixture(i).run(phase,Route::original,{},&sites[phase]);
        const auto result=Fixture(i).run(phase,Route::typed);
        try {
            check(expected,result);
            // The previous adapter only commits its temporary registers on
            // success. The original instructions define every fault prefix.
            if(expected.fault.empty())check(expected,Fixture(i).run(phase,Route::adapter));
            need(!result.counts.fallbacks,"Unexpected recursive fallback");
            need(!result.counts.stack_reads,"Typed walk read an argument back from the source stack");
            if(expected.fault.empty()) {
                const auto& counts=result.counts;
                need(!counts.omitted && counts.services==expected.calls.size(),"Lost service accounting");
                for(const auto& call:expected.calls) {
                    std::uint64_t total=0;
                    for(const auto& row:counts.boundaries)if(row.target==call.target)total+=row.calls;
                    need(total==std::uint64_t(std::count_if(expected.calls.begin(),expected.calls.end(),
                        [&](const Call& v){return v.target==call.target;})),"Incorrect service target");
                }
            }
            if((i==random_cases && phase==Phase::update) || (i==random_cases+1 && phase==Phase::late)) {
                const auto deep=Fixture(i).run(phase,Route::typed,{},nullptr,128u);
                check(expected,deep);
                need(deep.counts.fallbacks && deep.counts.objects,"Missing deep hierarchy handoff");
            }
        }catch(...) {
            std::cerr<<"phase="<<int(phase)<<" seed="<<i<<" expected="<<expected.fault
                     <<" actual="<<result.fault<<'\n';throw;
        }
        calls+=result.calls.size();faults+=!result.fault.empty();
        objects+=result.counts.objects;types+=result.counts.types;fields+=result.counts.table_fields;
    }
    need(faults && calls && objects && types && fields,"Incomplete phase coverage");
    unsigned failed_accesses{};
    for(const auto& [phase,visits]:sites)for(const auto& [site,seeds]:visits)for(const auto i:seeds) {
        const auto [pc,visit]=site;
        const auto expected=Fixture(i,true).run(phase,Route::original,site);
        const auto result=Fixture(i,true).run(phase,Route::typed,site);
        try {
            need(expected.fault=="Injected data access" && expected.cursor==pc,"Missing access");
            check(expected,result);
        }catch(...) {
            std::cerr<<"phase="<<int(phase)<<" seed="<<i<<" fault site="<<std::hex<<pc<<std::dec
                     <<" visit="<<visit<<'\n';
            throw;
        }
        ++failed_accesses;
    }
    need(failed_accesses>=552 && sites[Phase::update].contains({0xbe5f6u,1}) &&
         sites[Phase::late].contains({0x10dd63u,2}),"Incomplete injected access coverage");
    std::cout<<3*(random_cases+nested_cases)<<" object phase comparisons, faults="<<faults<<" children="<<calls
             <<" updates="<<objects<<" type_chains="<<types<<" direct_fields="<<fields
             <<" injected_accesses="<<failed_accesses<<'\n';
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
