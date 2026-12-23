// The validator extracts the World request and Havok bindings verbatim.
// The terminal node callback is controlled so it can force either nested
// owner, a partial update and an exception on any hardware.
#include "physics/runtime/native_tu15_node_rebuild_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_move_nodes_transfer_kernel.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_object_subtree.hpp"
#include "physics/runtime/native_tu15_object_motion_update.hpp"
#include "physics/runtime/native_tu15_presented_placement.hpp"
#include "halo2/native_object_factory_nodebuild_tu15.hpp"
#include "halo2/native_object_factory_havok_tu15.hpp"
#include "halo2/cache.hpp"
#include <fstream>
#include <iostream>
#include <map>
#include <nlohmann/json.hpp>

namespace {
using namespace halo2;
namespace transfer = native_node_rebuild_transfer;
namespace move_nodes = native_move_nodes;
using Word = transfer::Word;
using Abi = transfer::Abi;
using State = transfer::State;
using Services = transfer::Services;
using Arithmetic = transfer::Arithmetic;
using Serial = SourceRuntimeWriteSerial;
using Observer = SourcePhysicsContactRecordObserver;
using Store = SourcePhysicsContactRecordStore;
using Memory = SourcePhysicsContactMemory;
using Json = nlohmann::json;
constexpr Word stack=0x600f0000u, base=stack-4096u, top=stack-0x70u, child=top-8u;
constexpr std::array sites{0x38846eu,0x21f590u,0x33b595u};
void check(bool value,const char *why) {if(!value)throw std::runtime_error(why);}
Word word(const Memory &m,Word at) {return physics_step_detail::r(m,at,4);}
void put(Memory &m,Word at,Word value) {m.write(at,std::as_bytes(std::span(&value,1)));}
bool same(const Abi &a,const Abi &b) {
    if(a.gp!=b.gp || a.xmm!=b.xmm || a.eflags!=b.eflags || a.fs_base!=b.fs_base ||
       a.x87_depth!=b.x87_depth || a.x87_status!=b.x87_status ||
       a.floating_point->x87_control_word!=b.floating_point->x87_control_word ||
       a.floating_point->mxcsr!=b.floating_point->mxcsr ||
       bool(a.active_mmx)!=bool(b.active_mmx))return false;
    if(a.active_mmx && (a.active_mmx->physical!=b.active_mmx->physical ||
                        a.active_mmx->known_mask!=b.active_mmx->known_mask))return false;
    for(unsigned i=0;i<8;++i)if(std::memcmp(&a.x87[i],&b.x87[i],10))return false;
    return true;
}
struct Factory {
    using AnimationResourceTouch=halo2::native_object_factory_tu15::AnimationResourceTouch;
    using AnimationResourceRequester=halo2::native_object_factory_tu15::AnimationResourceRequester;
    using HavokPairContactCleanup=halo2::native_object_factory_tu15::HavokPairContactCleanup;
    using HavokModelConstraintRemoval=halo2::native_object_factory_tu15::HavokModelConstraintRemoval;
    using HavokVehicleShapeRefresh=halo2::native_object_factory_tu15::HavokVehicleShapeRefresh;
    struct ObjectFunctionNamespace {explicit ObjectFunctionNamespace(bool){}};
    struct weapon_animation {using QueryNamespace=ObjectFunctionNamespace;};
    struct AnimationResourceReaderScope {explicit AnimationResourceReaderScope(int){}};
    static inline const AnimationResourceRequester *resource{};
    static inline const HavokVehicleShapeRefresh *vehicle{};
    struct AnimationResourceRequesterScope {
        AnimationResourceRequesterScope(const Memory&,const AnimationResourceRequester& callback,bool) {resource=&callback;}
        ~AnimationResourceRequesterScope() {resource=nullptr;}
    };
    struct HavokComponentRemovalScope {
        HavokComponentRemovalScope(const HavokPairContactCleanup*,const HavokModelConstraintRemoval*,
                                   const HavokVehicleShapeRefresh *callback) {vehicle=callback;}
        ~HavokComponentRemovalScope() {vehicle=nullptr;}
    };
    static int havok_allocator(Memory&){throw std::logic_error("unused allocator");}
    static void object_rebuild_nodes(Memory&,Word,Arithmetic&);
    static void object_update_node_matrices(Memory& m,Word object,Arithmetic& state) {
        object_rebuild_nodes(m,object,state);
    }
    static bool object_update_bounds(Memory& m,Word object,Arithmetic& state) {
        object_rebuild_nodes(m,object,state);
        return object&1u;
    }
};
enum class Test {
    clean, nested, owner_fault, resource_fault, vehicle_fault, bad_resource_pop, bad_vehicle_pop,
    physics_update, unmasked_result, wrong_cursor, wrong_services, wrong_receipts, wrong_stack, stale_policy, wrong_executor,
    replaced_owner, trace, anchored, registered_observer, guard, observer, throw_observer,
    reject_argument, reject_return, reject_body, extra_serial, split_stack, partial_stack, live_mmx, live_x87,
    direction, changed_object, changed_return, changed_mode, stale_world, active_parent, bypass, unsealed,
    wrong_image, active_depth, pending_vehicle, wrong_pc, misaligned, recording, skipped, count
};
struct Stats {
    std::map<Word,unsigned> sites;
    unsigned native{};
    bool operator==(const Stats&) const =default;
};
struct Result {
    Abi after{};
    std::vector<Abi> nested;
    std::vector<Store> observed;
    std::vector<Word> events;
    Stats stats;
    std::string fault;
    Word pc{},external{},object{};
    std::uint64_t writes{};
    SourceRuntimeMemory::Checkpoint memory;
};
struct Fixture {
    using native_object_factory_tu15=Factory;
    enum class NodeRebuildMode {native, differential};
    NodeRebuildMode mode=NodeRebuildMode::native;
    NodeRebuildMode node_rebuild_mode(bool) const {return mode;}
    SourcePhysicsContactImage image=SourcePhysicsContactImage::TitleUpdate15;
    int execution_depth=1;
    bool nested_caller_frame{},current=true,trace{},trace2{},anchor{},guarded{},watching{};
    std::vector<Word> vehicle_input_resets;
    struct Cache {bool is_mcc() const {return false;}} cache_owner;
    SourceRuntimeMemory bank;
    Services active;
    SourcePhysicsFactoryFloatingPoint fp{0x27f,0x1f80};
    const Services& services() const {return active;}
    Observer observed;
    const Serial *serial{};
    Result out;
    Stats &node_rebuild_stats=out.stats;
    Abi input{},boundary{};
    State *running{};
    Test test;
    bool presentation;
    Word object,other_pc{};
    Word site=transfer::site,target=transfer::target;
    bool node_rebuild_bypass{};
    bool moving() const {return site!=transfer::site;}
    bool bounds() const {return site==move_nodes::bounds_site;}
    static inline Fixture *live{};
    static bool valid_frame_transfer(const void *context,const transfer::Owner &o,const Services &s) {
        const auto &self=*static_cast<const Fixture*>(context);
        return self.current && &self.active==&s && &self.bank==&o.bank && &self.out.pc==&o.cursor &&
               &self.anchor==o.receipts && self.serial==&o.serial;
    }
    int node_resource_reader() const {return 0;}
    static Word source_object_function_compiled_symbol_tu15(Memory&,Word,Word key){return key;}
    struct CallerFrame {
        CallerFrame(Fixture&,Word at){check(at==child,"Nested requester lost node stack");}
    };
    Abi caller_abi() const {Abi a{};a.gp[4]=stack-0x280u;return a;}
    static void native_tu15_cleanup_object_factory_contact(auto&&...){throw std::logic_error("unused cleanup");}
    static int native_tu15_bind_model_constraint_removal(auto&&...){throw std::logic_error("unused bind");}
    static void native_tu15_remove_model_constraint(auto&&...){throw std::logic_error("unused constraint");}
    void source_run_physics_live_support_tu15(Memory &m,Word target,Abi &a,
        SourcePhysicsFactoryFloatingPoint,const Services&,const Observer&) {
        check(&m==&bank && (target==0x126200u || target==0x1dd9a0u),"Unknown nested node callback");
        out.pc=target;
        out.nested.push_back(a);
        out.events.insert(out.events.end(),{target,word(m,a.gp[4])});
        const bool vehicle=target==0x1dd9a0u;
        if(test==(vehicle?Test::vehicle_fault:Test::resource_fault))throw FormatError("nested fault");
        if(test!=(vehicle?Test::bad_vehicle_pop:Test::bad_resource_pop))a.gp[4]+=4;
        a.x87_status^=0x4021u;
        a.floating_point->x87_control_word^=0x400u;
        a.floating_point->mxcsr^=0x2041u;
        _mm_setcsr(0x1fbfu);
    }
#include "world_node_bindings.inc"
    struct Required {
        Fixture *self;
        bool replaced{};
        static bool matches(const Services::RequiredOwner &fn,const void *owner) noexcept {
            const auto *body=fn.target<Required>();
            return body && body->self==owner && !body->replaced;
        }
        void operator()(Memory &m,const SourcePhysicsContactRuntimeCall &c,Abi &a,const Observer &o) const {
            auto &f=*self;
            check(&m==&f.bank && c.instruction==f.site && c.target==f.target && !c.tail,"Wrong child");
            ++f.out.external;
            ++f.out.stats.sites[c.instruction];
            f.out.pc=c.target;
            f.checked_owner(m,c,a,o);
            ++f.out.stats.native;
        }
    };
    Fixture(const Json&,Test,bool);
    ~Fixture() {
        if(guarded)source_runtime_unregister_write_guard(bank,this);
        if(watching)source_runtime_unregister_write_observer(bank,this);
        live=nullptr;
    }
    void notice() {
        switch(test) {
        case Test::changed_mode:mode=NodeRebuildMode::differential;break;
        case Test::stale_world:current=false;break;
        case Test::active_parent:nested_caller_frame=true;break;
        case Test::bypass:node_rebuild_bypass=true;break;
        case Test::anchored:anchor=true;break;
        case Test::trace:trace2=true;break;
        case Test::replaced_owner:active.required_owner=Required{this,true};break;
        case Test::stale_policy:active.required_owner_policy.owner=&bank;break;
        case Test::wrong_executor:active.required_owner_policy.executor={};break;
        default:break;
        }
    }
    Result run(bool direct);
    void run_move(State& state);

};

void Factory::object_rebuild_nodes(Memory &m,Word object,Arithmetic &state) {
    auto &f=*Fixture::live;
    check(&m==&f.bank && resource && bool(vehicle)==(!f.moving() || f.bounds()),"Wrong node callback context");
    check(f.out.pc==f.target && (f.out.external || (!transfer::Provider::current && !move_nodes::Provider::current)),
          "Wrong nested cursor or leaked provider");
    f.out.object=object;
    if(f.running)f.boundary=f.running->save();
    put(m,base+4u,object);
    state.status^=0x7005u;
    state.mxcsr^=0x8020u;
    _mm_setcsr(0x7fbfu);
    if(f.test==Test::owner_fault)throw FormatError("factory fault");
    if(f.test==Test::unmasked_result)state.mxcsr&=~0x80u;
    if(f.test>=Test::nested && f.test<=Test::bad_vehicle_pop) {
        for(const auto address:{0x1e5cfeu,0x1e5d3du,AnimationResourceTouch::mode_load_return,
                                AnimationResourceTouch::mode_unload_return}) {
            (*resource)(m,{0x12340000,0xcafeba00,0x98765432,0x83,address,
                           0x76543000,0x10040000,0x99,true});
        }
        if(vehicle)for(const auto active:{false,true})(*vehicle)(0x6789abcd,0x12344321,0x81000800,active,state);
    }
    put(m,base+8u,state.mxcsr);
}

Fixture::Fixture(const Json &row,Test variant,bool placement):test(variant),presentation(placement) {
    using Access=SourceRuntimeMemory::Access;
    input.gp=row.at("gp");input.xmm=row.at("xmm");input.eflags=row.at("eflags");input.fs_base=0x60200000u;
    const auto &words=row.at("before_fp");
    input.floating_point=SourcePhysicsFactoryFloatingPoint{words[0].get<std::uint16_t>(),words[2].get<Word>()};
    input.x87_status=words[1];
    object=row.at("object");
    site=row.value("site",transfer::site);
    target=row.value("target",transfer::target);
    if(test==Test::wrong_image)image=SourcePhysicsContactImage::MapPack11;
    if(test==Test::active_depth)execution_depth=2;
    if(test==Test::pending_vehicle)vehicle_input_resets.push_back(1);
    if(test==Test::misaligned)--input.gp[4];
    if(test==Test::live_x87){input.x87_depth=1;input.x87[0]=0.75L;}
    if(test==Test::live_mmx){input.active_mmx.emplace();input.x87_status=0;}
    if(test==Test::direction)input.eflags|=0x400u;
    const std::array<std::byte,8192> bytes{};
    if(test==Test::split_stack || test==Test::partial_stack) {
        const auto left=child-base+(test==Test::split_stack?4u:0u);
        bank.mount(base,std::span(bytes).first(left),Access::ReadWrite,"stack low");
        bank.mount(child+4u,std::span(bytes).subspan(child+4u-base),Access::ReadWrite,"stack high");
    } else bank.mount(base,bytes,Access::ReadWrite,"stack");
    if(moving()) {
        put(bank,base+0x283u,row.at("header"));
        put(bank,base+0x440u,row.at("flags"));
    }
    put(bank,top+0x18u,object);
    put(bank,top+0x2cu,test==Test::skipped?0u:1u);
    if(test==Test::physics_update || (test>=Test::stale_policy && test<=Test::anchored) ||
       (test>=Test::changed_mode && test<=Test::active_parent))put(bank,top+0x30u,1u);
    active.instruction=[this](Word site){out.pc=site;};
    active.instruction_cursor={&out.pc,&trace,&trace2,sites,std::this_thread::get_id(),
                               &active.instruction.target_type(),true,true};
    active.required_owner=Required{this};
    active.required_owner_policy={&active.required_owner.target_type(),std::this_thread::get_id(),
                                  this,&Required::matches};
    if(test==Test::observer || test==Test::throw_observer ||
       (!presentation && (test==Test::changed_return || test==Test::changed_object))) {
        observed=[this](const Store &s){
            out.observed.push_back(s);
            if(out.pc!=site)return;
            if(test==Test::throw_observer)throw FormatError("observer fault");
            if(test==Test::changed_return)put(bank,child,site+6u);
            if(test==Test::changed_object)put(bank,child+4u,object^1u);
        };
    }
    if(test==Test::registered_observer) {
        source_runtime_register_write_observer(bank,this,[this](Word at,std::size_t size) {
            out.events.insert(out.events.end(),{out.pc,at,Word(size)});
        });
        watching=true;
    }
    if(test==Test::guard || (test>=Test::reject_argument && test<=Test::reject_body)) {
        source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t size) {
            out.events.insert(out.events.end(),{out.pc,at,Word(size)});
            if((test==Test::reject_argument && at==child+4u) ||
               (test==Test::reject_return && at==child) || (test==Test::reject_body && at==base+4u))
                throw FormatError("guard refusal");
        });
        guarded=true;
    }
}

// Enter the live adapter at the original header test or parent clear.
// On policy-change cases run the preceding real call boundary as well.
void Fixture::run_move(State& state) {
    state.load(input);
    running=&state;
    put(bank,top,word(bank,top)); // A normal preceding stack store warms private dispatch.
    auto required=[](State& s,Word target,Word site){s.required(site,target,false);};
    auto unused=[](State&){throw std::logic_error("Unexpected move child");};
    auto callback=[this](State& s) {
        notice();
        s.gp[4]+=bounds()?4u:8u;
        s.gp[7]^=0x54120000u;
        s.gp[0]^=0xaabbcc00u;
        s.xmm[4]=_mm_set1_ps(2.f);
        s.fp.status^=0x20u;
    };
    using No=decltype(unused);
    using Move=native_object_subtree_detail::ObjectMoveBoundary<State,decltype(required),decltype(callback),
                     No,decltype(callback),No,No,No>;
    native_object_tick_detail::Trace<State> recording;
    Move frame(state,&out.pc,test==Test::recording?&recording:nullptr,required,callback,unused,callback,unused,unused,unused);
    frame.load();
    Move::Kept held{object,input.gp[6],input.gp[5],0};
    if(test==Test::physics_update || (test>=Test::stale_policy && test<=Test::anchored) ||
       (test>=Test::changed_mode && test<=Test::bypass)) {
        if(bounds())frame.move_types(held);
        else frame.move_cluster(held);
    }
    const auto expected=held;
    native_object_tick_detail::boundary::Memory<Move> fields{frame};
    if(bounds()) {
        const auto at=held.object+0xc0u;
        const auto current=fields.load8(Move::Access::parent_clear,at);
        fields.store8(Move::Access::parent_clear,at,current&0xfbu);
        if(test==Test::wrong_pc)out.pc^=1u;
        const auto changed=frame.update_bounds(held);
        check(changed==std::uint8_t(state.gp[0]) && changed==(out.object&1u),"Bounds result lost");
    } else {
        fields.load8(Move::Access::header_type,held.header+3u);
        if(test==Test::wrong_pc)out.pc^=1u;
        frame.rebuild_node_matrices(held);
        check(frame.hit&(std::uint64_t{1}<<native_object_subtree_detail::j_nodes),"Missing node branch count");
    }
    check(frame.previous==site,"Move lost final CALL edge");
    if(test==Test::recording)
        check(recording.calls.size()==1 && recording.events.size()==(bounds()?4u:3u),"Move trace changed");
    check(held.handle==expected.handle && held.object==expected.object && held.header==expected.header,
          "Move lost callee-saved registers");
}

Result Fixture::run(bool direct) {
    live=this;
    Serial counter(bank,Serial::Visibility::CallBoundary);
    serial=&counter;
    std::optional<Serial> watch;
    if(test==Test::extra_serial)watch.emplace(bank);
    const Services copy=active;
    transfer::Owner owner{bank,counter,test==Test::wrong_receipts?static_cast<const void*>(this):&anchor,
        test==Test::wrong_cursor?other_pc:out.pc,test==Test::wrong_stack?top:base,stack+4u,
        [](const void *p,Word,std::size_t) noexcept {return !*static_cast<const bool*>(p);}};
    if(moving() && test!=Test::unsealed)PhysicsLiveWorldTu15::seal(active);
    State state{bank,observed,active,image};
    Abi packet=input;
    {
        std::optional<transfer::Scope<Fixture>> scope;
        std::optional<move_nodes::Scope<Fixture>> move;
        if(direct && moving())move.emplace(owner,test==Test::wrong_services?copy:active,*this);
        else if(direct)scope.emplace(owner,test==Test::wrong_services?copy:active,*this);
        try {
            if(moving())run_move(state);
            else if(presentation) {
                const std::array scratch{SourceRuntimeNativeWriteRange{base,8192u}};
                const auto lease=transfer::Lease::for_call_boundary(bank,scratch,counter,std::array{owner.receipts});
                const native_presented_placement::Placement pose{stack,object,0x110000u,0x120000u,0x130000u,0x100u};
                native_presented_placement::PhysicsMove move{};
                if(word(bank,top+0x30u))move={0x81000001,0x61102000,0};
                pose.prepare_nodes(move,0x41000000u,packet,[&](Word a,Word v){put(bank,a,v);},[&] {
                    notice();packet.gp[4]=stack-0x80u;packet.gp[0]^=0xfedc0000u;
                    packet.xmm[4]={0x40000000u};packet.x87_status^=0x20u;
                });
                if(test==Test::changed_return)put(bank,child,0xb95a2u);
                if(test==Test::changed_object)put(bank,child+4u,object^1u);
                if(!scope || !scope->placement(packet,object,stack,lease,this))
                    active.required_owner(bank,{transfer::site,transfer::target,false},packet,{});
            } else {
                running=&state;
                state.load(input);
                auto bad=[](State&){throw std::logic_error("Unexpected relocation callback");};
                auto update=[this](State &s){
                    notice();
                    if(test==Test::physics_update)put(bank,top+0x18u,object^0x54120000u);
                    s.gp[4]+=12u;
                    s.xmm[4]=_mm_set_ss(15.75f);
                    s.fp.status^=0x20u;
                };
                native_object_motion_update_detail::Adapter<State,decltype(bad),decltype(bad),decltype(update),decltype(bad)>
                    frame{state,&out.pc,nullptr,bad,bad,update,bad};
                frame.load();
                frame.finish_relocation();
            }
        } catch(const std::exception &error){out.fault=error.what();}
    }
    check(!transfer::Provider::current && !move_nodes::Provider::current && !Factory::resource && !Factory::vehicle,
          "Stale provider");
    out.after=presentation?packet:state.save();
    _mm_setcsr(0x1f80u);
    out.writes=counter.load();
    out.memory=bank.checkpoint();
    return std::move(out);
}

struct Summary {
    unsigned comparisons{},admissions{},physical{},faults{},nested{},direct_faults{},fallbacks{};
    bool enabled;
    void compare(const Json &row,Test test,bool placement) {
        const auto ref=Fixture(row,test,placement).run(false);
        Fixture fixture(row,test,placement);
        const auto got=fixture.run(true);
        if(!same(ref.after,got.after) || ref.events!=got.events || ref.pc!=got.pc ||
           ref.memory!=got.memory || ref.observed!=got.observed || ref.stats!=got.stats ||
           ref.writes!=got.writes || ref.object!=got.object || ref.fault!=got.fault ||
           !std::equal(ref.nested.begin(),ref.nested.end(),got.nested.begin(),got.nested.end(),same)) {
            std::cerr<<"Mismatch "<<int(test)<<" placement "<<placement<<" writes "<<ref.writes<<'/'<<got.writes
                     <<" pc "<<ref.pc<<'/'<<got.pc<<" fp "<<ref.after.x87_status<<'/'<<got.after.x87_status
                     <<" faults "<<ref.fault<<'/'<<got.fault<<'\n';
            throw std::runtime_error("Node call transfer differs");
        }
        const bool expected=enabled && test<=Test::unmasked_result;
        if((ref.external!=got.external)!=expected) {
            std::cerr<<"Eligibility "<<int(test)<<" placement "<<placement<<" external "<<ref.external<<'/'
                     <<got.external<<" fault "<<got.fault<<'\n';
            throw std::runtime_error("Unexpected direct admission");
        }
        if(test==Test::nested)check(got.fault.empty() &&
            got.nested.size()==(fixture.site==move_nodes::matrices_site?4u:6u),"Missing nested callback");
        if(test==Test::physics_update && !placement)
            check(got.object==(fixture.object^0x54120000u),"Object loaded before physics notice");
        if(test==Test::clean) {
            check(got.fault.empty() && got.stats.native==1 &&
                  got.writes==4u+fixture.moving()+fixture.bounds() && got.object==fixture.object,
                  "Clean call did not finish");
            check(word(fixture.bank,child)==fixture.site+5u && word(fixture.bank,child+4u)==fixture.object,
                  "Lost caller stack");
            if(!placement) {
                const auto &a=fixture.boundary;
                const auto &fp=row.at("final_fp");
                check(a.gp==row.at("final_gp").get<decltype(a.gp)>() &&
                      a.xmm==row.at("final_xmm").get<decltype(a.xmm)>() && a.eflags==row.at("final_eflags") &&
                      a.x87_status==fp[1] && a.floating_point->mxcsr==fp[2] && a.floating_point->x87_control_word==fp[0],
                      "Node entry differs from physical original");
                const auto observed=Fixture(row,Test::observer,false).run(false);
                check(observed.observed.size()==row.at("writes").size(),"Missing original caller store");
                for(unsigned i=0;i<observed.observed.size();++i) {
                    const auto &x=row.at("writes").at(i);
                    const auto &record=observed.observed[i];
                    Word value{};
                    const auto before=fixture.bounds() && !i
                        ?std::vector{std::byte(row.at("flags").get<unsigned>())}:std::vector<std::byte>(4);
                    check(record.written.size()==before.size() && record.before==before,"Incorrect preimage");
                    std::memcpy(&value,record.written.data(),before.size());
                    check(x[0]==record.instruction && x[1]==record.address && x[2]==value,"Changed store order");
                }
                ++physical;
            }
        }
        ++comparisons;
        admissions+=expected;
        nested+=got.nested.size();
        fallbacks+=got.external;
        faults+=!got.fault.empty();
        direct_faults+=expected && !got.fault.empty();
    }
};
}
int main(int argc,char **argv) try {
    check(argc==3,"Expected cases and mode");
    const Json rows=Json::parse(std::ifstream(argv[1]));
    Summary summary{.enabled=std::string_view(argv[2])=="direct"};
    for(const auto &row:rows) {
        const bool moving=row.contains("site");
        for(bool placement:{false,true}) {
            if(moving && placement)continue;
            summary.compare(row,Test::clean,placement);
            if(row.at("id")>=(moving?16:8))continue;
            for(auto n=1;n<int(Test::count);++n) {
                const auto test=Test(n);
                if(!moving && (test==Test::unmasked_result || (test>=Test::bypass && test<Test::skipped)))continue;
                if(moving && test==Test::skipped)continue;
                if(moving && row.at("site")==move_nodes::matrices_site &&
                   (test==Test::vehicle_fault || test==Test::bad_vehicle_pop))continue;
                if(placement && (test==Test::observer || test==Test::throw_observer || test==Test::skipped))continue;
                summary.compare(row,test,placement);
            }
        }
    }
    std::cout<<Json{{"comparisons",summary.comparisons},{"admissions",summary.admissions},
                    {"physical",summary.physical},{"faults",summary.faults},{"direct_faults",summary.direct_faults},
                    {"nested_callbacks",summary.nested},{"fallbacks",summary.fallbacks}}.dump()<<'\n';
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
