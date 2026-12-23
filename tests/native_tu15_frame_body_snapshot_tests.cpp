// Extracted callers and installed World bodies come from
// tools/validate_native_frame_body_snapshot_tu15.py.
#include "physics/runtime/native_tu15_frame_body_snapshot_kernel.hpp"
#include "physics/runtime/native_tu15_component_body_position_frame.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include "snapshot_tick.inc"

namespace {
using namespace motion_transfer_test;
namespace snap=native_frame_body_snapshot;
#include "snapshot_owner.inc"

enum class Mode {
    ordinary, transform, observer, guarded, protected_arg, protected_slot, trace, stale, anchors,
    unmapped_body, unmapped_motion, lost_stack, split_stack, read_only, per_store, composition,
    alias_output, alias_input, unsealed, changed_executor, nested, active_fp, wrong_stack,
    rewrite_argument, count
};
struct Outcome {
    Abi abi;
    Word cursor,calls;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> events;
    std::vector<Store> observed;
    std::string fault;
};
struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observer;
    Mode mode;
    bool enabled,trace{},other_trace{},nested_caller_frame{},guarded{},registered{};
    unsigned execution_depth=1;
    std::vector<Word> vehicle_input_resets,events;
    std::vector<Store> records;
    Word pc{},external{},slot{};
    const Serial *serial{};

    struct Required {
        Fixture *owner;
        void operator()(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRuntimeCall &call,
                        Abi &packet,const Observer &o)const {
            require(&memory==&owner->bank && !call.tail && call.target==0x1d7260u &&
                    call.instruction==0x1d71ebu,"Unexpected body motion child");
            ++owner->external;
            physics_step_detail::FpScope controls({0x27fu,0x1f80u});
            ObservedWorldState state{memory,o,owner->services,SourcePhysicsContactImage::TitleUpdate15};
            state.load(packet);
            state.selected_observation_pcs=true;
            try {run_1d29a0(state);} catch(...) {packet=state.save();throw;}
            packet=state.save();
        }
        static bool matches(const Services::RequiredOwner &fn,const void *expected)noexcept {
            const auto *route=fn.target<Required>();
            return route && route->owner==expected;
        }
    };
    static bool valid_frame_transfer(const void *self,const snap::Owner &owner,const Services &services)noexcept {
        const auto &f=*static_cast<const Fixture*>(self);
        return f.mode!=Mode::stale && owner.receipts==&f && &owner.bank==&f.bank &&
               &owner.serial==f.serial && &owner.cursor==&f.pc && &services==&f.services;
    }
    void put(Word address,Word value) {bank.write(address,std::as_bytes(std::span(&value,1)));}
    Fixture(const Json &row,Mode test,bool direct):mode(test),enabled(direct) {
        input.gp=row.at("gp");input.xmm=row.at("xmm");input.eflags=row.at("eflags");
        floating(input,row.at("before_fp"));
        const auto top=input.gp[4];
        slot=0x61000400u+input.gp[5]*96u;
        for(const auto &region:row.at("banks")) {
            const Word base=region.at("address");
            auto bytes=decode(region.at("before"));
            if(test==Mode::split_stack && base==stack) {
                const auto split=top-stack-20u;
                bank.mount(base,std::span(bytes).first(split),Access::ReadWrite,"stack locals");
                bank.mount(base+split,std::span(bytes).subspan(split),Access::ReadWrite,"position");
            } else if(test==Mode::lost_stack && base==stack) {
                bank.mount(top-16u,std::span(bytes).subspan(top-stack-16u),Access::ReadWrite,"short stack");
            } else bank.mount(base,bytes,test==Mode::read_only && base==0x61000000u?
                               Access::ReadOnly:Access::ReadWrite,"body sample");
        }
        if(test==Mode::unmapped_body)put(slot+64u,0x70000000u);
        if(test==Mode::unmapped_motion)put(0x6100093cu,0x70000000u);
        if(test==Mode::transform)put(input.gp[7]+4u,64u);
        if(test==Mode::alias_input)put(0x6100093cu,top-0xb0u);
        if(test==Mode::alias_output) {
            put(input.gp[7]+0x70u,top-64u-input.gp[3]);
            put(top,0x61000900u);
        }
        if(test==Mode::active_fp) {input.x87_depth=1;input.x87[0]=-1.25L;}
        trace=test==Mode::trace;
        nested_caller_frame=test==Mode::composition;
        services.instruction=[this](Word value) {
            pc=value;
            if(trace)events.push_back(value);
        };
        services.instruction_cursor={&pc,&trace,&other_trace,literal_sites,std::this_thread::get_id(),
                                     &services.instruction.target_type(),true,true};
        services.required_owner=Required{this};
        services.required_owner_policy={&services.required_owner.target_type(),std::this_thread::get_id(),
                                        this,&Required::matches};
        if(test==Mode::changed_executor)services.required_owner_policy.executor={};
        if(test!=Mode::unsealed)PhysicsLiveWorldTu15::seal(services);
        if(test==Mode::observer || (!enabled && mode==Mode::ordinary))
            observer=[this](const Store &e){records.push_back(e);};
        if(test==Mode::guarded || test==Mode::protected_arg || test==Mode::protected_slot) {
            source_runtime_register_write_guard(bank,this,[this](Word address,std::size_t size) {
                events.insert(events.end(),{pc,address,Word(size)});
                if((mode==Mode::protected_arg && address==input.gp[4]-4u) ||
                   (mode==Mode::protected_slot && address==slot+16u))throw std::runtime_error("interrupted write");
            });
            guarded=true;
        }
        if(test==Mode::rewrite_argument) {
            // The validated receipts object is inert on an admitted interval.
            // An active observer has its own identity, as it does in World.
            source_runtime_register_write_observer(bank,&events,[this](Word address,std::size_t size) {
                events.insert(events.end(),{pc,address,Word(size)});
                if(address==input.gp[4]-8u)put(address+4u,0x71000000u);
            });
            registered=true;
        }
    }
    ~Fixture() {
        if(guarded)source_runtime_unregister_write_guard(bank,this);
        if(registered)source_runtime_unregister_write_observer(bank,&events);
    }
    Outcome run() {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial count(bank,Serial::Visibility::CallBoundary);
        serial=&count;
        std::optional<Serial> per_store;
        if(mode==Mode::per_store)per_store.emplace(bank);
        snap::Owner permit{bank,count,this,pc,mode==Mode::wrong_stack?input.gp[4]-32u:stack,stack+8192u,
            [](const void *context,Word address,std::size_t)noexcept {
                const auto &f=*static_cast<const Fixture*>(context);
                return f.mode!=Mode::anchors || address!=f.slot;
            }};
        WorldState state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        state.load(input);
        auto dispatch=[](WorldState &s,Word target,Word site,bool tail){s.required(site,target,tail);};
        native_object_component_tick::Frame<WorldState,decltype(dispatch)> frame(state,dispatch,nullptr,&pc);
        const auto start=count.load();
        std::string fault;
        {
            std::optional<snap::Scope<Fixture>> provider,nested;
            if(enabled)provider.emplace(permit,services,*this);
            if(enabled && mode==Mode::nested)nested.emplace(permit,services,*this);
            try {frame.snapshot_slice();} catch(const std::exception &error){fault=error.what();}
        }
        require(!snap::Provider::current,"stale motion provider");
        return {state.save(),pc,external,count.load()-start,bank.checkpoint(),events,records,fault};
    }
};

void original(const Json &row,Fixture &fixture,const Outcome &actual,const Outcome &checked) {
    Abi expected=fixture.input;
    expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");expected.eflags=row.at("final_eflags");
    floating(expected,row.at("final_fp"));
    if(!same(expected,actual.abi)) {
        differences(expected,actual.abi);
        throw std::runtime_error("Xbox snapshot state differs");
    }
    std::vector<Store> original;
    for(const auto &write:row.at("writes"))
        original.push_back({write.at("instruction"),write.at("address"),decode(write.at("before")),
                            decode(write.at("written"))});
    require(original==checked.observed && original.size()==actual.writes,"Xbox snapshot ordered writes");
    for(const auto &region:row.at("banks")) {
        const auto bytes=decode(region.at("after"));
        const auto span=fixture.bank.view(region.at("address").get<Word>(),bytes.size());
        require(std::ranges::equal(span,bytes),"Xbox snapshot memory");
    }
    // Exercise the same schedule independently with the three completed
    // vectors, checking even the store PC suppressed by the unobserved window.
    const auto slot=fixture.slot;
    const auto vectors=fixture.bank.view(slot,36);
    const snap::Sample result{slot,snap::read<snap::Vector>(vectors),snap::read<snap::Vector>(vectors,12),
                              snap::read<snap::Vector>(vectors,24),!row.at("stationary").get<bool>()};
    WorldState state{fixture.bank,fixture.observer,fixture.services,SourcePhysicsContactImage::TitleUpdate15};
    state.gp=fixture.input.gp;
    std::size_t index{};
    result.write(state,{state.gp[7],state.gp[5]},[&](Word pc,Word address,Word value){
        const auto &store=original.at(index++);
        require(store.instruction==pc && store.address==address &&
                std::ranges::equal(store.written,std::as_bytes(std::span(&value,1))),"Snapshot store ordering");
    });
    require(index==original.size(),"Missing snapshot write");
}
} // namespace

int main(int argc,char **argv)try {
    require(argc==2,"expected physical fixture");
    const auto rows=Json::parse(std::ifstream(argv[1]));
    unsigned direct{},compared{},faults{},ordered{},composed{};
    for(const auto &row:rows) {
        for(unsigned test=0;test<(row.at("id").get<unsigned>()<9 ? unsigned(Mode::count) : 1u);++test) {
            const Mode mode=Mode(test);
            Fixture prior(row,mode,false),current(row,mode,true);
            const auto checked=prior.run(),actual=current.run();
            if(!same(checked.abi,actual.abi) || checked.memory!=actual.memory || checked.cursor!=actual.cursor ||
               checked.events!=actual.events || checked.writes!=actual.writes || checked.fault!=actual.fault ||
               (mode!=Mode::ordinary && checked.observed!=actual.observed)) {
                differences(checked.abi,actual.abi);
                std::cerr<<"case "<<row.at("id")<<" mode "<<test<<" cursor "<<checked.cursor<<"/"<<actual.cursor
                         <<" writes "<<checked.writes<<"/"<<actual.writes<<" errors "<<checked.fault<<"/"<<actual.fault<<"\n";
                throw std::runtime_error("Snapshot differs from checked dispatch");
            }
            require(checked.calls==(mode==Mode::protected_arg ? 0u : 1u),"Unexpected checked dispatch count");
            if(mode==Mode::ordinary) {
                require(actual.fault.empty() && actual.cursor==0x1d7350u,"Snapshot did not complete");
                original(row,current,actual,checked);
                ordered+=unsigned(actual.writes);
                direct+=actual.calls==0;
            } else {
                require(actual.calls==checked.calls,"Unexpected snapshot admission");
                if(mode==Mode::transform) {
                    require(actual.fault=="composed child","Composed child was not entered");
                    ++composed;
                }
            }
            faults+=!actual.fault.empty();
            ++compared;
        }
    }
    std::cout<<Json{{"direct",direct},{"physical",rows.size()},{"ordered",ordered},{"comparisons",compared},
                   {"interrupted",faults},{"composed",composed}}.dump()<<'\n';
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
