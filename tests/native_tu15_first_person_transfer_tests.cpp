// Exercise the three live adapters and World bindings against unmodified
// TU1.5 i386 entry states. Only nested game services and the terminal
// animation factory are controlled. Composition uses the real observer.
#include "physics/runtime/native_tu15_first_person_transfer_kernel.hpp"
#include "gameplay/players/native_tu15_player_weapon_sync.hpp"
#include "gameplay/units/native_tu15_frame_death_inventory.hpp"
#include "gameplay/weapons/native_tu15_first_person_activity.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include "halo2/native_object_factory_nodebuild_tu15.hpp"
#include <map>

namespace {
using namespace halo2;
namespace transfer = native_first_person_transfer;
using namespace motion_transfer_test;
using Caller = transfer::Caller;
using State = transfer::State;
using Arithmetic = transfer::Arithmetic;
using Memory = SourcePhysicsContactMemory;
constexpr Word base=0x600ef000u, top=0x600eff90u;
Word word(const Memory &m,Word at) {return physics_step_detail::r(m,at,4);}
void put(Memory &m,Word at,Word value) {m.write(at,std::as_bytes(std::span(&value,1)));}
struct Factory {
    using AnimationResourceTouch=halo2::native_object_factory_tu15::AnimationResourceTouch;
    using AnimationResourceRequester=halo2::native_object_factory_tu15::AnimationResourceRequester;
    using FirstPersonResiduals=halo2::native_object_factory_tu15::FirstPersonResiduals;
    struct ObjectFunctionNamespace {explicit ObjectFunctionNamespace(bool){}};
    struct weapon_animation {using QueryNamespace=ObjectFunctionNamespace;};
    struct AnimationResourceReaderScope {explicit AnimationResourceReaderScope(int){}};
    static inline const AnimationResourceRequester *resource{};
    static inline const FirstPersonResiduals *hooks{};
    struct AnimationResourceRequesterScope {
        AnimationResourceRequesterScope(const Memory&,const AnimationResourceRequester& callback,bool) {resource=&callback;}
        ~AnimationResourceRequesterScope() {resource=nullptr;}
    };
    struct FirstPersonResidualScope {
        explicit FirstPersonResidualScope(const FirstPersonResiduals &callbacks) {hooks=&callbacks;}
        ~FirstPersonResidualScope() {hooks=nullptr;}
    };
    static void first_person_animation(auto&&...) {throw std::logic_error("unexpected animation");}
    static void first_person_rebuild(auto&&...) {throw std::logic_error("unexpected rebuild");}
    static void first_person_update(Memory &m,Word user,Arithmetic &state);
    static void first_person_state(Memory &m,Word key,Word user,Word slot,bool stop,Arithmetic &state);
    static void invoke(Memory &m,Word user,Arithmetic &state,bool sync);
};
enum class Test {
    clean, full, nested, owner_fault, resource_fault, residual_fault, bad_resource_pop, bad_residual_pop,
    composition_fault, composition_write, late_trace, copied_registers, unmasked_result,
    wrong_cursor, wrong_services, wrong_receipts, wrong_stack, short_stack, wrong_frame, wrong_pc,
    stale_policy, wrong_executor, replaced_owner, trace, anchored, registered_observer, guard,
    observer, throw_observer, changed_argument, changed_return, changed_input, reject_first, reject_slot,
    reject_user, reject_return, reject_body, extra_serial, split_stack, partial_stack, partial_input,
    live_mmx, live_x87, direction, changed_mode, stale_world, active_parent, bypass, unsealed,
    wrong_image, active_depth, pending_vehicle, misaligned, recording, count
};
struct Stats {
    std::map<Word,unsigned> sites;
    unsigned native{};
    bool operator==(const Stats&) const =default;
};
struct Result {
    Abi after{};
    std::optional<Abi> boundary;
    std::vector<Abi> nested;
    std::vector<Store> observed;
    std::vector<Word> events;
    Stats stats;
    std::string fault;
    Word pc{},external{},resume{},key{},user{},slot{},stop{};
    std::vector<Abi> composition;
    std::uint64_t writes{};
    SourceRuntimeMemory::Checkpoint memory;
};
struct Fixture {
    using native_object_factory_tu15=Factory;
    enum class NodeRebuildMode {native,differential};
    NodeRebuildMode node_rebuild_mode(bool) const {
        return test==Test::changed_mode?NodeRebuildMode::differential:NodeRebuildMode::native;
    }
    SourcePhysicsContactImage image=SourcePhysicsContactImage::TitleUpdate15;
    int execution_depth=1;
    bool nested_caller_frame{},trace{},trace2{},guarded{},watching{};
    bool node_rebuild_bypass{};
    std::vector<Word> vehicle_input_resets;
    struct Cache {bool is_mcc() const {return false;}} cache_owner;
    SourceRuntimeMemory bank;
    struct Mutations { Serial serial; } mutations{Serial(bank,Serial::Visibility::CallBoundary)};
    Word main_receipts{};
    Services active;
    SourcePhysicsFactoryFloatingPoint fp{0x27f,0x1f80};
    const Services& services() const {return active;}
    Observer observed;
    Result out;
    Stats &node_rebuild_stats=out.stats;
    Abi input{};
    State *running{};
    Test test;
    Caller caller;
    Word key,user,slot,stop,site,target,child,other_pc{};
    bool sync() const {return caller==Caller::update;}
    static inline Fixture *live{};
    transfer::Owner effect_frame_owner() {
        return {bank,mutations.serial,&main_receipts,out.pc,base,base+8192u,
            [](const void *p,Word at,std::size_t size) noexcept {
                const auto anchor=*static_cast<const Word*>(p);
                return anchor<at || anchor>=at+size;
            }};
    }

    static bool valid_frame_transfer(const void *context,const transfer::Owner &o,const Services &s) {
        const auto &self=*static_cast<const Fixture*>(context);
        return self.test!=Test::stale_world && &self.active==&s && &self.bank==&o.bank &&
               &self.out.pc==&o.cursor && &self.main_receipts==o.receipts && &self.mutations.serial==&o.serial;
    }
    int node_resource_reader() const {return 0;}
    static Word source_object_function_compiled_symbol_tu15(Memory&,Word,Word key){return key;}
    struct CallerFrame {
        CallerFrame(Fixture& f,Word at){require(at==f.child,"Nested requester lost caller stack");}
    };
    Abi caller_abi() const {Abi a{};a.gp[4]=top-0x280u;return a;}
    void source_run_physics_live_support_tu15(Memory &m,Word target,Abi &a,
        SourcePhysicsFactoryFloatingPoint,const Services &s,const Observer&) {
        require(&m==&bank && &s==&active && target==0x126200u,"Wrong animation resource controller");
        out.pc=target;
        out.nested.push_back(a);
        out.events.insert(out.events.end(),{target,word(m,a.gp[4])});
        if(test==Test::resource_fault)throw FormatError("resource fault");
        if(test!=Test::bad_resource_pop)a.gp[4]+=4;
        a.x87_status^=0x4021u;
        a.floating_point->x87_control_word^=0x400u;
        a.floating_point->mxcsr^=0x2041u;
        _mm_setcsr(0x1fbfu);
    }
    void required_entry(Memory &m,const SourcePhysicsContactRuntimeCall &c,Abi &a,const Observer&) {
        const auto sp=((child-0x400u)&~15u)-4;
        require(&m==&bank && !c.tail && a.gp[4]==sp && word(m,sp)==c.instruction+5,"Residual frame");
        const auto &entry=*out.boundary;
        Word bytes{};
        switch(c.instruction) {
        case 0x16b223:case 0x16b237:
            require(c.target==0x17a570 && a.gp[7]==0x12345678 && a.gp[3]==entry.gp[3] &&
                    word(m,sp+4)==user && word(m,sp+8)==0x12345678 &&
                    word(m,sp+12)==Word(c.instruction==0x16b237),"Wrong effect arguments");
            bytes=12;break;
        case 0x16b30a:
            require(c.target==0x171440 && a.gp[7]==(entry.gp[7]&0xffff0000u) && word(m,sp+4)==0xcafef00du,
                    "Wrong prediction arguments");
            bytes=4;break;
        case 0x169a7d:
            require(c.target==0x128e70 && a.gp[3]==0x76543210 && a.gp[7]==entry.gp[7],"Wrong sound stop");break;
        case 0x169c02:
            require(c.target==0x18be50 && a.gp[3]==0x5555 && a.gp[0]==0x474d08 && a.gp[1]==0x474ce8 &&
                    word(m,sp+4)==0x24681357 && word(m,sp+8)==~0u && word(m,sp+12)==0x3f800000,"Wrong sound start");
            bytes=12;break;
        default:throw std::logic_error("Unexpected residual");
        }
        out.pc=c.target;
        out.nested.push_back(a);
        out.events.insert(out.events.end(),{c.target,c.instruction});
        if(test==Test::residual_fault)throw FormatError("residual fault");
        if(test!=Test::bad_residual_pop)a.gp[4]+=4u+bytes;
        a.gp[0]=0xaabbccddu;
        a.x87_status^=0x0820u;
        a.floating_point->x87_control_word^=0x800u;
        a.floating_point->mxcsr^=0x4040u;
        _mm_setcsr(0x7fbfu);
    }
#include "world_first_person_bindings.inc"
    struct Required {
        Fixture *self;
        bool replaced{};
        static bool matches(const Services::RequiredOwner &fn,const void *owner) noexcept {
            const auto *body=fn.target<Required>();
            return body && body->self==owner && !body->replaced;
        }
        void operator()(Memory &m,const SourcePhysicsContactRuntimeCall &c,Abi &a,const Observer &o) const {
            auto &f=*self;
            require(&m==&f.bank && c.instruction==f.site && c.target==f.target && !c.tail,"Wrong child");
            ++f.out.external;
            ++f.out.stats.sites[c.instruction];
            f.out.pc=c.target;
            f.checked_owner(m,c,a,o,true);
            ++f.out.stats.native;
        }
    };
    Fixture(const Json&,Caller,Test);
    ~Fixture() {
        if(guarded)source_runtime_unregister_write_guard(bank,this);
        if(watching)source_runtime_unregister_write_observer(bank,this);
        live=nullptr;
    }
    void call(State &state);
    Result run(bool direct);
};

void Factory::first_person_update(Memory &m,Word user,Arithmetic &state) {
    invoke(m,user,state,true);
}
void Factory::first_person_state(Memory &m,Word key,Word user,Word slot,bool stop,Arithmetic &state) {
    auto &out=Fixture::live->out;
    out.key=key;out.slot=slot;out.stop=stop;
    invoke(m,user,state,false);
}
void Factory::invoke(Memory &m,Word user,Arithmetic &state,bool sync) {
    auto &f=*Fixture::live;
    require(sync==f.sync() && &m==&f.bank && resource && hooks && bool(hooks->sampler_entry)==sync &&
            f.out.pc==f.target && (f.out.external || !transfer::Provider::current),"Wrong factory binding");
    f.out.user=user;
    f.out.boundary=f.running->save();
    if(f.test==Test::late_trace)f.trace2=true;
    put(m,base+4u,user);
    state.status^=0x7005u;
    state.mxcsr^=0x8020u;
    _mm_setcsr(0x7fbfu);
    if(f.test==Test::owner_fault)throw FormatError("factory fault");
    if(f.test==Test::unmasked_result)state.mxcsr&=~0x80u;
    if(f.test>=Test::nested && f.test<=Test::composition_write) {
        (*resource)(m,{0x12340000,0xcafeba00,0x98765432,0x83,AnimationResourceTouch::mode_load_return,
                       0x76543000,0x10040000,0x99,true});
        hooks->effects(user,0x12345678,false);
        hooks->effects(user,0x12345678,true);
        hooks->predict(0xcafef00du);
        hooks->sound_stop(0x76543210);
        require(hooks->sound_start(0x5555,0x24681357,0x474d08,0x474ce8)==0xaabbccddu,"Missing sound handle");
        if(sync)for(Word hand:{0u,1u})hooks->sampler_entry(user,hand);
    }
}

Fixture::Fixture(const Json &row,Caller source,Test variant)
    :test(variant),caller(source),key(row.at("key")),user(row.at("user")),slot(row.at("slot")),
     stop(row.at("stop")),site(row.at("site")),target(row.at("target")),child(top-(sync()?8u:16u)) {
    input.gp=row.at("gp");input.xmm=row.at("xmm");input.eflags=row.at("eflags");input.fs_base=0x60200000u;
    floating(input,row.at("before_fp"));
    if(test==Test::wrong_image)image=SourcePhysicsContactImage::MapPack11;
    if(test==Test::active_depth)execution_depth=2;
    if(test==Test::pending_vehicle)vehicle_input_resets.push_back(1);
    if(test==Test::misaligned)--input.gp[4];
    if(test==Test::live_x87){input.x87_depth=1;input.x87[0]=0.75L;}
    if(test==Test::live_mmx){input.active_mmx.emplace();input.x87_status=0;}
    if(test==Test::direction)input.eflags|=0x400u;
    if(test==Test::anchored)main_receipts=child+2u;
    if(test==Test::wrong_frame)input.gp[5]+=4u;
    node_rebuild_bypass=test==Test::bypass;
    nested_caller_frame=test==Test::active_parent;
    trace2=test==Test::trace;
    const std::array<std::byte,8192> bytes{};
    if(test==Test::split_stack || test==Test::partial_stack) {
        const auto left=child-base+(test==Test::split_stack?4u:0u);
        bank.mount(base,std::span(bytes).first(left),Access::ReadWrite,"stack low");
        bank.mount(child+4u,std::span(bytes).subspan(child+4u-base),Access::ReadWrite,"stack high");
    } else if(test==Test::partial_input) {
        bank.mount(base,std::span(bytes).first(top-base+20u),Access::ReadWrite,"missing last argument");
    } else bank.mount(base,bytes,Access::ReadWrite,"stack");
    if(!sync()) {
        put(bank,top,key);
        put(bank,top+12u,user);
        put(bank,top+16u,stop);
    }
    if(test!=Test::partial_input)put(bank,top+20u,sync()?user:slot);
    if(test==Test::full) {
        // Enter 168CA1 with two unchanged weapon slots or 16B736 with a
        // matched view. The opposite hand exercises the stop-sound bit.
        constexpr Word fields=0x2000000,record=0x2100000;
        bank.mount(0x4ec000u,std::vector<std::byte>(0xb000u),Access::ReadWrite,"globals");
        bank.mount(fields,bytes,Access::ReadWrite,"players");
        bank.mount(record,std::vector<std::byte>(0x9000u),Access::ReadWrite,"hand records");
        put(bank,0x4f6498u,record);
        if(sync()) {
            input.gp[4]=top+28u;
            put(bank,0x4f54f4u,fields);
            put(bank,fields+0x44u,fields+0x100u);
            put(bank,0x4ecbd0u,fields+0x400u);
            put(bank,fields+0x444u,fields+0x500u);
            put(bank,fields+0x508u,fields+0x700u);
        } else {
            input.gp[4]=top+8u;
            input.gp[3]=slot?11u:2u;
            const auto state=record+user*0x20ccu+slot*0x1010u+12u;
            put(bank,state+0x100cu,key^1u);
        }
    }
    active.instruction=[this](Word site){out.pc=site;};
    active.instruction_cursor={&out.pc,&trace,&trace2,literal_sites,std::this_thread::get_id(),
                               &active.instruction.target_type(),true,true};
    active.required_owner=Required{this,test==Test::replaced_owner};
    active.required_owner_policy={&active.required_owner.target_type(),std::this_thread::get_id(),
                                  this,&Required::matches};
    if(test==Test::stale_policy)active.required_owner_policy.owner=&bank;
    if(test==Test::wrong_executor)active.required_owner_policy.executor={};
    if(test>=Test::observer && test<=Test::changed_input) {
        observed=[this](const Store &s) {
            out.observed.push_back(s);
            if(test==Test::changed_input && s.instruction==0x16b7ecu)put(bank,top+20u,slot^1u);
            if(out.pc!=site)return;
            if(test==Test::throw_observer)throw FormatError("observer fault");
            if(test==Test::changed_return)put(bank,child,site+6u);
            if(test==Test::changed_argument)put(bank,child+4u,user^1u);
        };
    }
    if(test==Test::registered_observer) {
        source_runtime_register_write_observer(bank,this,[this](Word at,std::size_t size) {
            out.events.insert(out.events.end(),{out.pc,at,Word(size)});
        });
        watching=true;
    }
    if(test==Test::guard || (test>=Test::reject_first && test<=Test::reject_body)) {
        source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t size) {
            out.events.insert(out.events.end(),{out.pc,at,Word(size)});
            if((test==Test::reject_first && at==top-4u) || (test==Test::reject_slot && at==top-8u) ||
               (test==Test::reject_user && at==top-12u) || (test==Test::reject_return && at==child) ||
               (test==Test::reject_body && at==base+4u))throw FormatError("guard refusal");
        });
        guarded=true;
    }
    if(test!=Test::unsealed)PhysicsLiveWorldTu15::seal(active);
}

void Fixture::call(State &s) {
    if(sync()) {
        namespace sync=native_player_weapon_sync_detail;
        auto player=[&](State &v){v.gp[0]=v.gp[1]==user?0u:~0u;v.gp[4]+=4;};
        auto update=[](State &v){v.required(0x168d55u,0x169c46u,false);};
        auto dispatch=[](State &v,Word target,Word site) {
            require(target==0xce230 && site==0x168d30,"Unexpected slot call");
            v.gp[0]=0;v.gp[4]+=4;
        };
        native_object_tick_detail::Trace<State> trace;
        using Frame=sync::Adapter<State,decltype(player),decltype(update),decltype(dispatch)>;
        Frame frame(s,&out.pc,test==Test::recording?&trace:nullptr,player,update,dispatch);
        frame.load();
        if(test==Test::full){frame.run();return;}
        if(test==Test::copied_registers){s.gp.fill(0x12345678u);s.flags.cf=!s.flags.cf;}
        native_object_tick_detail::boundary::Memory<Frame> memory{frame};
        const auto index=memory.load32(sync::Access::index_update,frame.local(native_player_weapon_sync::local::index));
        if(test==Test::wrong_pc)out.pc=0x168d50;
        sync::Kept held{};
        frame.updated(index,held);
        require(frame.previous==site && held.slot==s.gp[3] && held.record==s.gp[6] && held.mask==s.gp[7],
                "Lost retained player registers");
        if(test==Test::recording)require(trace.calls.size()==1,"Missing recorded child");
    } else if(caller==Caller::activity) {
        auto animate=[](State &v){v.required(0x16b7f5u,0x169863u,false);};
        if(test==Test::full) {
            auto symbol=[&](State &v){v.gp[0]=key;v.gp[4]+=4;};
            auto unused=[](State &){throw std::logic_error("Unexpected weapon child");};
            SourceFirstPersonActionObserverTu15::entry(s.memory,s.save(),s.services);
            native_tu15_first_person_activity::request(s,symbol,unused,animate,unused);
            return;
        }
        native_tu15_weapon_reload::Frame<State> frame{s};
        s.gp[0]=frame.read(0x16b7e4u,s.gp[5]-4u);
        frame.at(0x16b7e7u);s.flags.minus(s.gp[0],~0u,4);
        frame.at(0x16b7eau);
        if(test==Test::wrong_pc)out.pc=0x16b7e7;
        if(s.gp[0]!=~0u) {
            native_tu15_first_person_activity::enter_state(frame,animate);
            frame.at(0x16b7fau);
        }
    } else {
        auto route=[](State &v,Word pc,Word) {
            if(pc==0x16b73cu){v.gp[0]=live->key;v.gp[4]+=4;return;}
            v.required(pc,0x169863u,false);
        };
        native_frame_callbacks::DeathInventory frame{{{s,route,0x16b736,0x16b80c,0}}};
        if(test==Test::full){frame.start_action();return;}
        frame.cursor=&out.pc;
        s.gp[0]=frame.read(0x16b7e4,s.gp[5]-4u);
        if(test==Test::wrong_pc)out.pc=0x16b7e7;
        if(!frame.equal(s.gp[0],~0u))frame.enter_state();
    }
}

Result Fixture::run(bool direct) {
    live=this;
    SourceFirstPersonCompositionObserverTu15 composition(bank,[&](const Memory &m,const Abi &entry,Word view,Word hand){
        require(&m==&bank && view==user && hand==out.composition.size(),"Wrong sampled user or hand");
        auto expected=*out.boundary;
        expected.gp[4]=(child-0x400u)&~15u;
        require(same(expected,entry),"Sampler must see the unmodified entry packet");
        out.composition.push_back(entry);
        if(test==Test::composition_fault)throw FormatError("sampler fault");
        if(test==Test::composition_write)put(bank,top,0u);
    });
    std::optional<Serial> watch;
    if(test==Test::extra_serial)watch.emplace(bank);
    const Services copy=active;
    auto owner=effect_frame_owner();
    transfer::Owner local{bank,owner.serial,test==Test::wrong_receipts?&other_pc:&main_receipts,
        test==Test::wrong_cursor?other_pc:out.pc,test==Test::wrong_stack?top:base,
        test==Test::short_stack?top:owner.high,owner.unwatched};
    State state{bank,observed,active,image};
    running=&state;
    state.load(input);
    put(bank,top,word(bank,top));    const auto before=owner.serial.load();
    {
        std::optional<transfer::Scope<Fixture>> scope;
        if(direct)scope.emplace(local,test==Test::wrong_services?copy:active,*this);
        try {call(state);}
        catch(const native_frame_world_queries::Resume &resume){out.resume=resume.pc;}
        catch(const std::exception &error){out.fault=error.what();}
    }
    require(!transfer::Provider::current && !Factory::resource && !Factory::hooks,"Stale animation binding");
    out.after=state.save();
    _mm_setcsr(0x1f80u);
    out.writes=owner.serial.load()-before;
    out.memory=bank.checkpoint();
    return std::move(out);
}

struct Summary {
    std::string_view mode;
    unsigned comparisons{},admissions{},declined{},physical{},faults{},nested{},direct_faults{},fallbacks{},sampler{},resumes{},stores{};
    bool enabled(Caller caller) const {
        if(mode=="sync" || mode=="verify_sync")return caller!=Caller::update;
        if(mode=="callbacks")return caller!=Caller::inventory;
        return mode=="direct";
    }
    void verify_entry(const Json &row,const Fixture &f,const Result &got) {
        require(got.fault.empty() && got.stats.native==1 && got.boundary && got.user==f.user &&
                got.writes==row.at("writes").size()+1 && got.after.gp[4]==top,"First-person entry");
        if(!f.sync())require(got.key==f.key && got.slot==f.slot && got.stop==bool(f.stop&255u),"State arguments");
        const auto &a=*got.boundary;
        auto expected=f.input;
        expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");expected.eflags=row.at("final_eflags");
        floating(expected,row.at("final_fp"));
        if(!same(expected,a)) {
            differences(expected,a);
            throw std::runtime_error("First-person entry differs from physical TU1.5");
        }
        const auto reference=Fixture(row,f.caller,Test::observer).run(false);
        require(reference.observed.size()==row.at("writes").size(),"Missing original store");
        for(unsigned i=0;i<reference.observed.size();++i) {
            const auto &x=row.at("writes").at(i);
            const auto &record=reference.observed[i];
            require(record.written.size()==4 && record.before==std::vector<std::byte>(4),"Unexpected preimage");
            Word value{};
            std::memcpy(&value,record.written.data(),4);
            require(x[0]==record.instruction && x[1]==record.address && x[2]==value &&
                    word(f.bank,record.address)==value,"Caller write differs from physical TU1.5");
        }
        ++physical;
    }
    void compare(const Json &row,Caller caller,Test test) {
        const auto ref=Fixture(row,caller,test).run(false);
        Fixture fixture(row,caller,test);
        const auto got=fixture.run(true);
        if(!same(ref.after,got.after) || bool(ref.boundary)!=bool(got.boundary) ||
           (ref.boundary && !same(*ref.boundary,*got.boundary)) || ref.events!=got.events ||
           ref.pc!=got.pc || ref.memory!=got.memory || ref.observed!=got.observed || ref.stats!=got.stats ||
           ref.resume!=got.resume || ref.writes!=got.writes || ref.key!=got.key || ref.user!=got.user ||
           ref.slot!=got.slot || ref.stop!=got.stop || ref.fault!=got.fault ||
           !std::equal(ref.nested.begin(),ref.nested.end(),got.nested.begin(),got.nested.end(),same) ||
           !std::equal(ref.composition.begin(),ref.composition.end(),got.composition.begin(),got.composition.end(),same)) {
            std::cerr<<"Writes "<<ref.writes<<'/'<<got.writes<<" pc "<<ref.pc<<'/'<<got.pc
                     <<" faults "<<ref.fault<<'/'<<got.fault<<'\n';
            differences(ref.after,got.after);
            throw std::runtime_error("First-person caller differs from ordinary owner");
        }
        const bool expected=enabled(caller) && test<=Test::unmasked_result;
        if(expected?ref.external!=1 || got.external!=0:ref.external!=got.external) {
            std::cerr<<"External calls "<<ref.external<<'/'<<got.external<<" fault "<<got.fault<<'\n';
            throw std::runtime_error("Unexpected direct admission");
        }
        if(test==Test::clean)verify_entry(row,fixture,got);
        if(test==Test::full) {
            require(got.fault.empty() && got.stats.native==1 && !got.resume && got.user==fixture.user &&
                    got.after.gp[4]==top+(fixture.sync()?32u:24u),"Failed full caller");
            if(!fixture.sync())require(got.key==fixture.key && got.slot==fixture.slot &&
                    got.stop==!fixture.slot && word(fixture.bank,top+16u)==((fixture.stop&0xffffff00u)|got.stop),
                    "Action lost full weapon word");
        }
        if(test==Test::nested)require(got.fault.empty() && got.nested.size()==6 &&
                got.composition.size()==(fixture.sync()?2u:0u),"Missing nested callbacks");
        if(test==Test::late_trace && caller==Caller::inventory)
            require(got.resume==0x16b7fa,"Did not resume DeathInventory at the return address");
        if(test==Test::changed_argument)require(got.user==(fixture.user^1u),"Changed user ignored");
        if(test==Test::changed_input)require(got.slot==(fixture.slot^1u),"Changed hand ignored");
        if(test==Test::composition_write)require(got.fault.find("borrowed authority")!=std::string::npos,
                                               "Composition accepted a write");
        if((test>=Test::owner_fault && test<=Test::composition_write) || test==Test::unmasked_result ||
           (test>=Test::reject_first && test<=Test::reject_body) || test==Test::changed_return ||
           test==Test::throw_observer || test==Test::partial_stack || test==Test::partial_input)
            require(!got.fault.empty(),"Fault path did not fail");
        ++comparisons;
        admissions+=expected;
        stores+=expected?(fixture.sync()?2u:4u):0;
        declined+=enabled(caller) && !expected && test!=Test::recording && !(test==Test::partial_input && fixture.sync());
        fallbacks+=got.external;
        nested+=got.nested.size();
        sampler+=got.composition.size();
        resumes+=bool(got.resume);
        faults+=!got.fault.empty();
        direct_faults+=expected && !got.fault.empty();
    }
};
}

int main(int argc,char **argv) try {
    require(argc==3,"Expected cases and mode");
    const Json rows=Json::parse(std::ifstream(argv[1]));
    Summary summary{argv[2]};
    for(const auto &row:rows)for(Caller caller:{Caller::update,Caller::activity,Caller::inventory}) {
        const bool sync=caller==Caller::update;
        if(sync!=(row.at("site")==0x168d55u))continue;
        for(int n=0;n<int(Test::count);++n) {
            const auto test=Test(n);
            if(n && row.at("seed")>=8)break;
            if(!sync && (test==Test::recording || test==Test::copied_registers ||
                         test==Test::composition_fault || test==Test::composition_write))continue;
            if(sync && (test==Test::reject_slot || test==Test::reject_user || test==Test::changed_input))continue;
            try {summary.compare(row,caller,test);}
            catch(...) {
                std::cerr<<"Mode "<<summary.mode<<" case "<<row.at("name")<<" caller "<<int(caller)<<" variant "<<n<<'\n';
                throw;
            }
        }
    }
    std::cout<<Json{{"comparisons",summary.comparisons},{"admissions",summary.admissions},
                    {"physical",summary.physical},{"faults",summary.faults},{"direct_faults",summary.direct_faults},
                    {"nested_callbacks",summary.nested},{"fallbacks",summary.fallbacks},{"direct_stores",summary.stores},
                    {"sampler",summary.sampler},{"resumes",summary.resumes},{"declined",summary.declined}}.dump()<<'\n';
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
