// Compare the five live TU1.5 PUSH/CALL adapters with the checked BF050
// owner extracted from World. The terminal callback controls nested requests,
// pose sampling and faults. The entry observations come from physical i386.
#include "physics/runtime/native_tu15_node_rebuild_transfer_kernel.hpp"
#include "physics/runtime/native_tu15_frame_codec_kernel.hpp"
#include "physics/runtime/native_tu15_device_update.hpp"
#include "physics/runtime/native_tu15_update_scale_service.hpp"
#include "physics/runtime/native_tu15_update_attach.hpp"
#include "gameplay/objects/native_tu15_factory_completion.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include "halo2/native_object_factory_nodebuild_tu15.hpp"
#include "halo2/native_object_factory_havok_tu15.hpp"
#include <map>

namespace {
using namespace halo2;
namespace transfer = native_node_rebuild_transfer;
using namespace motion_transfer_test;
using Caller = transfer::Caller;
using State = transfer::State;
using Arithmetic = transfer::Arithmetic;
using Memory = SourcePhysicsContactMemory;
constexpr Word base=0x600ef000u, top=0x600eff90u, child=top-8u;
Word word(const Memory &m,Word at) {return physics_step_detail::r(m,at,4);}
void put(Memory &m,Word at,Word value) {m.write(at,std::as_bytes(std::span(&value,1)));}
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
    body_pose, codec_busy, nodes_busy, unobserved_blocked, late_trace, copied_registers, reload_handle, unmasked_result,
    wrong_cursor, wrong_services, wrong_receipts, wrong_stack, stale_policy, wrong_executor,
    replaced_owner, trace, anchored, registered_observer, guard, observer, throw_observer,
    reject_argument, reject_return, reject_body, extra_serial, split_stack, partial_stack, live_mmx, live_x87,
    direction, changed_object, changed_return, changed_mode, stale_world, active_parent, bypass, unsealed,
    wrong_image, active_depth, pending_vehicle, misaligned, recording,
    wrong_machine_pc, stale_machine_handle, anchored_byte, reject_byte, short_machine, count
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
    Word pc{},external{},object{},resume{};
    bool sampler{};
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
    bool body_pose_publication_active{},node_rebuild_bypass{};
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
    Word object,site,other_pc{};
    static inline Fixture *live{};
    transfer::Owner effect_frame_owner() {
        return {bank,mutations.serial,&main_receipts,out.pc,base,base+8192u,
            [](const void *p,Word at,std::size_t size) noexcept {
                const auto anchor=*static_cast<const Word*>(p);
                return anchor<at || anchor>=at+size;
            }};
    }
    bool unobserved_render_context(int depth) const {
        return depth==execution_depth && test!=Test::unobserved_blocked;
    }
    bool unobserved_render_root(const Abi &a) const {
        return a.floating_point && !a.x87_depth && !a.active_mmx && unobserved_render_context(1);
    }
    static bool valid_frame_transfer(const void *context,const transfer::Owner &o,const Services &s) {
        const auto &self=*static_cast<const Fixture*>(context);
        return self.test!=Test::stale_world && &self.active==&s && &self.bank==&o.bank &&
               &self.out.pc==&o.cursor && &self.main_receipts==o.receipts && &self.mutations.serial==&o.serial;
    }
    int node_resource_reader() const {return 0;}
    static Word source_object_function_compiled_symbol_tu15(Memory&,Word,Word key){return key;}
    struct CallerFrame {
        CallerFrame(Fixture&,Word at){require(at==child,"Nested requester lost node stack");}
    };
    Abi caller_abi() const {Abi a{};a.gp[4]=top-0x280u;return a;}
    static void native_tu15_cleanup_object_factory_contact(auto&&...){throw std::logic_error("unused cleanup");}
    static int native_tu15_bind_model_constraint_removal(auto&&...){throw std::logic_error("unused bind");}
    static void native_tu15_remove_model_constraint(auto&&...){throw std::logic_error("unused constraint");}
    void source_run_physics_live_support_tu15(Memory &m,Word target,Abi &a,
        SourcePhysicsFactoryFloatingPoint,const Services&,const Observer&) {
        require(&m==&bank && (target==0x126200u || target==0x1dd9a0u),"Unknown nested node callback");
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
            require(&m==&f.bank && c.instruction==f.site && c.target==transfer::target && !c.tail,"Wrong child");
            ++f.out.external;
            ++f.out.stats.sites[c.instruction];
            f.out.pc=c.target;
            f.checked_owner(m,c,a,o,true);
            ++f.out.stats.native;
        }
    };
    Fixture(const Json&,Test);
    ~Fixture() {
        if(guarded)source_runtime_unregister_write_guard(bank,this);
        if(watching)source_runtime_unregister_write_observer(bank,this);
        live=nullptr;
    }
    void call(State &state);
    Result run(bool direct);
};

void Factory::object_rebuild_nodes(Memory &m,Word object,Arithmetic &state) {
    auto &f=*Fixture::live;
    require(&m==&f.bank && resource && vehicle,"Wrong node callback context");
    require(f.out.pc==transfer::target && (f.out.external || !transfer::Provider::current),
            "Wrong nested cursor or leaked provider");
    f.out.object=object;
    f.out.boundary=f.running->save();
    const auto *codec=native_frame_codec::Provider::for_memory(m);
    f.out.sampler=codec && codec->context;
    if(f.test==Test::late_trace)f.trace2=true;
    put(m,base+4u,object);
    state.status^=0x7005u;
    state.mxcsr^=0x8020u;
    _mm_setcsr(0x7fbfu);
    if(f.test==Test::owner_fault)throw FormatError("factory fault");
    if(f.test==Test::reload_handle)put(m,top+0x30u,object^0x54120000u);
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

Fixture::Fixture(const Json &row,Test variant):test(variant),object(row.at("object")),site(row.at("site")) {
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
    if(test==Test::anchored_byte)main_receipts=top+0x13u;
    body_pose_publication_active=test==Test::body_pose;
    node_rebuild_bypass=test==Test::bypass;
    nested_caller_frame=test==Test::active_parent;
    trace2=test==Test::trace;
    const std::array<std::byte,8192> bytes{};
    if(test==Test::split_stack || test==Test::partial_stack) {
        const auto left=child-base+(test==Test::split_stack?4u:0u);
        bank.mount(base,std::span(bytes).first(left),Access::ReadWrite,"stack low");
        bank.mount(child+4u,std::span(bytes).subspan(child+4u-base),Access::ReadWrite,"stack high");
    } else bank.mount(base,bytes,Access::ReadWrite,"stack");
    if(site==Word(Caller::device))put(bank,input.gp[4]+0x30u,object);
    if(site==Word(Caller::machine))put(bank,input.gp[4]+0xdcu,object);
    active.instruction=[this](Word site){out.pc=site;};
    active.instruction_cursor={&out.pc,&trace,&trace2,literal_sites,std::this_thread::get_id(),
                               &active.instruction.target_type(),true,true};
    active.required_owner=Required{this,test==Test::replaced_owner};
    active.required_owner_policy={&active.required_owner.target_type(),std::this_thread::get_id(),
                                  this,&Required::matches};
    if(test==Test::stale_policy)active.required_owner_policy.owner=&bank;
    if(test==Test::wrong_executor)active.required_owner_policy.executor={};
    if(test==Test::observer || test==Test::throw_observer || test==Test::changed_return ||
       test==Test::changed_object) {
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
    if(test==Test::guard || test==Test::reject_byte || (test>=Test::reject_argument && test<=Test::reject_body)) {
        source_runtime_register_write_guard(bank,this,[this](Word at,std::size_t size) {
            out.events.insert(out.events.end(),{out.pc,at,Word(size)});
            if((test==Test::reject_argument && at==child+4u) || (test==Test::reject_byte && at==top+0x13u) ||
               (test==Test::reject_return && at==child) || (test==Test::reject_body && at==base+4u))
                throw FormatError("guard refusal");
        });
        guarded=true;
    }
    if(test!=Test::unsealed)PhysicsLiveWorldTu15::seal(active);
}

void Fixture::call(State &state) {
    auto route=[](State &s,Word target,Word site){s.required(site,target,false);};
    auto next=[this](State &s) {
        require(test==Test::reload_handle && s.gp[0]==(object^0x54120000u) &&
                s.gp[4]==child && word(bank,child)==0x10bdd7u && word(bank,child+4u)==1,
                "1181F0 missed the post-rebuild handle");
        out.events.push_back(s.gp[0]);
        s.gp[4]+=8;
    };
    struct Children { decltype(route) dispatch; decltype(next) attach; } children{route,next};
    native_object_tick_detail::Trace<State> recording;
    auto *record=test==Test::recording?&recording:nullptr;
    // DevicePort owns the live GP and flags until a child boundary.
    // A stale State must not supply either the stack or the child flags.
    auto stale=[&] {
        if(test==Test::copied_registers) {
            state.gp.fill(0x12345678u);
            state.flags.cf=!state.flags.cf;
        }
    };
    switch(Caller(site)) {
    case Caller::machine: {
        using Frame=native_device_update_detail::MachineBoundary<State,Children>;
        Frame frame(state,&out.pc,record,children);
        frame.load();
        stale();
        Frame::Kept held{};
        held.handle=frame.handle_again();
        held.object=input.gp[5];held.moved=(input.gp[3]>>2)&1u;
        require(held.handle==object && held.moved,"Machine failed to load the live handle");
        if(test==Test::wrong_machine_pc)out.pc=0x118082u;
        if(test==Test::stale_machine_handle)held.handle^=1;
        frame.notify_moved(held);
        constexpr auto moved=native_device_update_detail::h_moved_flag;
        require((frame.covered[moved/64]&(std::uint64_t{1}<<(moved%64))) && frame.previous==site &&
                held.handle==(object^(test==Test::stale_machine_handle)) &&
                held.object==input.gp[5] && held.moved==1,
                "Machine caller lost retained registers");
        break;
    }
    case Caller::device: {
        using Frame=native_device_update_detail::DeviceBoundary<State,Children>;
        Frame frame(state,&out.pc,record,children);
        frame.load();
        stale();
        Frame::Kept held{};
        held.row=input.gp[3];held.object=input.gp[5];
        if(test==Test::reload_handle)frame.notify_machine(held);
        else frame.rebuild_machine(held);
        require(frame.previous==(test==Test::reload_handle?0x10bdd2u:site) &&
                held.row==input.gp[3] && held.object==input.gp[5],
                "Device caller lost retained registers");
        break;
    }
    case Caller::factory: {
        native_tu15_factory_completion::Completion<State,decltype(route)> frame{{state},route};
        frame.rebuild_nodes();
        break;
    }
    case Caller::scale: {
        native_move_queries::Frame<State> frame(state,&out.pc,record);
        native_update_common::actions::ScaleService<0xb96b0,State,decltype(route)> scale{{{frame,route}}};
        scale.rebuild_nodes();
        break;
    }
    case Caller::attach: {
        native_move_queries::Frame<State> frame(state,&out.pc,record);
        native_update_common::actions::Attach<State,decltype(route)> attach{{frame,route}};
        attach.rebuild_nodes();
        break;
    }
    default:throw std::logic_error("Unknown caller");
    }
    if(record)require(recording.calls.size()==1,"Missing recorded call");
}

Result Fixture::run(bool direct) {
    live=this;
    std::optional<Serial> watch;
    if(test==Test::extra_serial)watch.emplace(bank);
    const Services copy=active;
    auto owner=effect_frame_owner();
    transfer::Owner local{bank,owner.serial,test==Test::wrong_receipts?&other_pc:&main_receipts,
        test==Test::wrong_cursor?other_pc:out.pc,test==Test::wrong_stack?top:base,
        test==Test::short_machine?top:owner.high,owner.unwatched};
    State state{bank,observed,active,image};
    running=&state;
    state.load(input);
    put(bank,top,word(bank,top));
    const auto before=owner.serial.load();
    {
        std::optional<transfer::Scope<Fixture>> scope;
        if(direct)scope.emplace(local,test==Test::wrong_services?copy:active,*this);
        native_frame_codec::Provider busy{&bank,nullptr,nullptr,nullptr,nullptr,nullptr};
        native_frame_nodes::Provider nodes{&bank,nullptr,nullptr,nullptr,nullptr,nullptr};
        if(test==Test::codec_busy)native_frame_codec::Provider::current=&busy;
        if(test==Test::nodes_busy)native_frame_nodes::Provider::current=&nodes;
        try {call(state);}
        catch(const native_move_queries::Resume &resume){out.resume=resume.pc;}
        catch(const std::exception &error){out.fault=error.what();}
        if(test==Test::codec_busy) {
            require(native_frame_codec::Provider::current==&busy,"Existing codec owner displaced");
            native_frame_codec::Provider::current=nullptr;
        }
        if(test==Test::nodes_busy) {
            require(native_frame_nodes::Provider::current==&nodes,"Existing node owner displaced");
            native_frame_nodes::Provider::current=nullptr;
        }
    }
    require(!transfer::Provider::current && !native_frame_codec::Provider::current &&
            !Factory::resource && !Factory::vehicle,"Stale node provider");
    out.after=state.save();
    _mm_setcsr(0x1f80u);
    out.writes=owner.serial.load()-before;
    out.memory=bank.checkpoint();
    return std::move(out);
}

struct Summary {
    std::string_view mode;
    unsigned comparisons{},admissions{},declined{},physical{},faults{},nested{},direct_faults{},fallbacks{},sampler{},resumes{};
    bool enabled(Caller caller) const {
        if(mode=="devices" || mode=="verify_devices")return caller!=Caller::machine && caller!=Caller::device;
        if(mode=="updates" || mode=="verify_updates")return caller!=Caller::scale && caller!=Caller::attach;
        return mode=="direct";
    }
    void verify_entry(const Json &row,const Fixture &fixture,const Result &got) {
        const bool machine=fixture.site==Word(Caller::machine);
        require(got.fault.empty() && got.stats.native==1 && got.boundary && got.object==fixture.object &&
                got.writes==4u+machine && got.after.gp[4]==top && got.sampler==machine,
                "Clean rebuild failed to publish the expected frame");
        const auto &a=*got.boundary;
        const auto &fp=row.at("final_fp");
        require(a.gp==row.at("final_gp").get<decltype(a.gp)>() &&
                a.xmm==row.at("final_xmm").get<decltype(a.xmm)>() && a.eflags==row.at("final_eflags") &&
                !a.x87_depth && !a.active_mmx && a.x87_status==fp[1] &&
                a.floating_point->mxcsr==fp[2] && a.floating_point->x87_control_word==fp[0],
                "BF050 entry differs from physical TU1.5");
        // Direct stores retain the physical bytes. The observed route also
        // exposes the original instruction order, widths and preimages.
        const auto reference=Fixture(row,Test::observer).run(false);
        require(reference.observed.size()==row.at("writes").size(),"Missing original store");
        for(unsigned i=0;i<reference.observed.size();++i) {
            const auto &x=row.at("writes").at(i);
            const auto &record=reference.observed[i];
            const auto width=x.at(3).get<unsigned>();
            require((width==1 || width==4) && record.written.size()==width &&
                    record.before==std::vector<std::byte>(width),"Unexpected preimage");
            Word value{};
            std::memcpy(&value,record.written.data(),width);
            require(x[0]==record.instruction && x[1]==record.address && x[2]==value &&
                    physics_step_detail::r(fixture.bank,record.address,width)==value,
                    "Caller write differs from physical TU1.5");
        }
        ++physical;
    }
    void compare(const Json &row,Test test) {
        const auto ref=Fixture(row,test).run(false);
        Fixture fixture(row,test);
        const auto got=fixture.run(true);
        const Caller caller=Caller(fixture.site);
        if(!same(ref.after,got.after) || bool(ref.boundary)!=bool(got.boundary) ||
           (ref.boundary && !same(*ref.boundary,*got.boundary)) || ref.events!=got.events ||
           ref.pc!=got.pc || ref.memory!=got.memory || ref.observed!=got.observed || ref.stats!=got.stats ||
           ref.resume!=got.resume || ref.sampler!=got.sampler || ref.writes!=got.writes ||
           ref.object!=got.object || ref.fault!=got.fault ||
           !std::equal(ref.nested.begin(),ref.nested.end(),got.nested.begin(),got.nested.end(),same)) {
            std::cerr<<"Writes "<<ref.writes<<'/'<<got.writes<<" pc "<<ref.pc<<'/'<<got.pc
                     <<" faults "<<ref.fault<<'/'<<got.fault<<'\n';
            differences(ref.after,got.after);
            throw std::runtime_error("Node caller differs from ordinary owner");
        }
        const bool expected=enabled(caller) && test<=Test::unmasked_result;
        if(expected?ref.external!=1 || got.external!=0:ref.external!=got.external) {
            std::cerr<<"External calls "<<ref.external<<'/'<<got.external<<" fault "<<got.fault<<'\n';
            throw std::runtime_error("Unexpected direct admission");
        }
        if(test==Test::clean)verify_entry(row,fixture,got);
        if(test==Test::nested)require(got.fault.empty() && got.nested.size()==6,"Missing nested request");
        if(test==Test::late_trace && (caller==Caller::scale || caller==Caller::attach))
            require(got.resume==fixture.site+5u,"Trace failed to resume at the return instruction");
        if(test==Test::reload_handle)
            require(got.fault.empty() && got.events==std::vector{fixture.object^0x54120000u},
                    "Missing device continuation");
        if(test==Test::stale_machine_handle)
            require(got.object==fixture.object && got.fault.empty(),"Stale retained handle replaced PUSH ESI");
        if(test==Test::unmasked_result)
            require(!got.fault.empty() && got.after.gp[4]==top,"Invalid controls must fault after RET 4");
        if(test==Test::changed_object)require(got.object==(fixture.object^1u),"Observer's handle ignored");
        if(test==Test::changed_return)require(!got.fault.empty(),"Observer's changed return escaped");
        if(test==Test::owner_fault || test==Test::resource_fault || test==Test::vehicle_fault ||
           test==Test::bad_resource_pop || test==Test::bad_vehicle_pop)
            require(!got.fault.empty() && got.after.gp[4]==child,"Fault lost the live caller frame");
        if(test>=Test::body_pose && test<=Test::unobserved_blocked)
            require(!got.sampler,"Contended sampler was installed");
        ++comparisons;
        admissions+=expected;
        declined+=enabled(caller) && !expected && test!=Test::recording && test!=Test::stale_machine_handle;
        nested+=got.nested.size();
        sampler+=got.sampler;
        resumes+=got.resume!=0;
        fallbacks+=got.external;
        faults+=!got.fault.empty();
        direct_faults+=expected && !got.fault.empty();
    }
};
}

int main(int argc,char **argv) try {
    require(argc==3,"Expected cases and mode");
    const Json rows=Json::parse(std::ifstream(argv[1]));
    Summary summary{argv[2]};
    for(const auto &row:rows) {
        const auto site=row.at("site").get<Word>();
        for(int n=0;n<int(Test::count);++n) {
            const auto test=Test(n);
            if(n && row.at("seed")>=8)break;
            if(site!=Word(Caller::machine) && test>=Test::wrong_machine_pc)continue;
            if(site!=Word(Caller::machine) && site!=Word(Caller::device) && test==Test::copied_registers)continue;
            if(site!=Word(Caller::device) && test==Test::reload_handle)continue;
            if(site==Word(Caller::factory) && test==Test::recording)continue;
            try {summary.compare(row,test);}
            catch(...) {
                std::cerr<<"Mode "<<summary.mode<<" case "<<row.at("name")<<" variant "<<n<<'\n';
                throw;
            }
        }
    }
    std::cout<<Json{{"comparisons",summary.comparisons},{"admissions",summary.admissions},
                    {"physical",summary.physical},{"faults",summary.faults},{"direct_faults",summary.direct_faults},
                    {"nested_callbacks",summary.nested},{"fallbacks",summary.fallbacks},
                    {"sampler",summary.sampler},{"resumes",summary.resumes},{"declined",summary.declined}}.dump()<<'\n';
    return 0;
} catch(const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
