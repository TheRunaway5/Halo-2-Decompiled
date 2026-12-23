// tools/validate_native_frame_first_person_models_tu15.py supplies an
// original TU1.5 player lookup and model call for each ordinary input.
#include "physics/runtime/native_tu15_frame_first_person_models_kernel.hpp"
#include "gameplay/animation/native_tu15_first_person_unit.hpp"
#include "gameplay/objects/native_tu15_first_person_model_preparation.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace halo2 {
namespace {
using LiveState = physics_world_runtime_detail::WorldState;
void dispatch(LiveState &, std::uint32_t, std::uint32_t, bool) {
    throw std::runtime_error("unexpected model child");
}
}
}
#include "gameplay/objects/native_tu15_frame_first_person_models_entry.hpp"

namespace {
using namespace motion_transfer_test;
namespace models = native_frame_first_person_models;
namespace unit = native_first_person_unit;
namespace controls = native_first_person_unit_detail;
namespace model = native_first_person_model_preparation;

enum class Mode {
    ordinary, missing_session, observer, guarded, protected_arg, protected_unit, protected_count,
    trace, stale, anchors, lost_stack, split_stack, read_only, per_store, composition,
    unsealed, changed_executor, nested, active_fp, wrong_stack, rewrite_argument, count, retained_view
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
    Word pc{},external{};
    const Serial *serial{};


    struct Required {
        Fixture *owner;
        void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                        Abi &packet, const Observer &o) const {
            require(&memory==&owner->bank && !call.tail && call.target==0x168dedu &&
                    (call.instruction==0x3d35au || call.instruction==0x168dedu), "Unexpected model target");
            ++owner->external;
            physics_step_detail::FpScope controls({0x27fu,0x1f80u});
            WorldState state{memory,o,owner->services,SourcePhysicsContactImage::TitleUpdate15};
            state.load(packet);
            auto route=[](auto &s, Word target, Word site){ dispatch(s,target,site,false); };
            try {
                if (owner->trace) {
                    model::Frame<WorldState,decltype(route),true> frame(state,nullptr,nullptr,route);
                    frame.run();
                } else {
                    model::Frame<WorldState,decltype(route),false> frame(state,&owner->pc,nullptr,route);
                    frame.run();
                }
            } catch (...) { packet=state.save();throw; }
            packet=state.save();
        }
        static bool matches(const Services::RequiredOwner &fn,const void *expected)noexcept {
            const auto *route=fn.target<Required>();
            return route && route->owner==expected;
        }
    };
    static bool valid_frame_transfer(const void *self,const models::Owner &owner,const Services &services)noexcept {
        const auto &f=*static_cast<const Fixture*>(self);
        return f.mode!=Mode::stale && owner.receipts==&f && &owner.bank==&f.bank &&
               &owner.serial==f.serial && &owner.cursor==&f.pc && &services==&f.services;
    }
    void put(Word address,Word value) {bank.write(address,std::as_bytes(std::span(&value,1)));}
    Fixture(const Json &row,Mode test,bool direct):mode(test),enabled(direct) {
        input.gp=row.at("gp");input.xmm=row.at("xmm");input.eflags=row.at("eflags");
        floating(input,row.at("before_fp"));
        const auto top=input.gp[4];
        for(const auto &region:row.at("banks")) {
            const Word base=region.at("address");
            auto bytes=decode(region.at("before"));
            if(test==Mode::split_stack && base==stack) {
                const auto split=top-stack-20u;
                bank.mount(base,std::span(bytes).first(split),Access::ReadWrite,"stack locals");
                bank.mount(base+split,std::span(bytes).subspan(split),Access::ReadWrite,"caller packet");
            } else if(test==Mode::lost_stack && base==stack) {
                bank.mount(top-16u,std::span(bytes).subspan(top-stack-16u),Access::ReadWrite,"short stack");
            } else bank.mount(base,bytes,test==Mode::read_only && base==0x4ce000u?
                               Access::ReadOnly:Access::ReadWrite,"session");
        }

        if(test==Mode::missing_session)put(0x4f3218u,0x7a000000u);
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

        if(test==Mode::guarded || test==Mode::protected_arg || test==Mode::protected_unit ||
           test==Mode::protected_count) {
            source_runtime_register_write_guard(bank,this,[this](Word address,std::size_t size) {
                events.insert(events.end(),{pc,address,Word(size)});
                if((mode==Mode::protected_arg && address==input.gp[4]-12u) ||
                   (mode==Mode::protected_unit && address==unit::globals::unit) ||
                   (mode==Mode::protected_count && address==unit::globals::count))
                    throw std::runtime_error("interrupted write");
            });
            guarded=true;
        }
        if(test==Mode::rewrite_argument) {
            source_runtime_register_write_observer(bank,&events,[this](Word address,std::size_t size) {
                events.insert(events.end(),{pc,address,Word(size)});
                if(address==unit::globals::unit)put(input.gp[4]-16u,0xffffffffu);
            });
            registered=true;
        }
    }
    ~Fixture() {
        if(guarded)source_runtime_unregister_write_guard(bank,this);
        if(registered)source_runtime_unregister_write_observer(bank,&events);
    }
    Outcome display(const Json &row) {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial count(bank,Serial::Visibility::CallBoundary);
        serial=&count;
        std::optional<Serial> per_store;
        if(mode==Mode::per_store)per_store.emplace(bank);
        const Word top=input.gp[4];
        models::Owner permit{bank,count,this,pc,mode==Mode::wrong_stack?top-64u:top-4096u,top+4096u,
            [](const void *ctx,Word,std::size_t)noexcept {
                return static_cast<const Fixture *>(ctx)->mode!=Mode::anchors;
            }};
        models::DisplayCall packet{{row.at("view"),row.at("unit"),4,0x60050000u}};
        auto abi=input;
        std::span<std::byte> retained;
        if(mode==Mode::retained_view)retained=bank.mutable_view(top+4u,4);
        const auto start=count.load();
        const bool prepared=enabled && !observer && models::prepare_display(permit,packet,top);
        if(!prepared) {
            const std::array<Word,5> args{0x60300000u,packet.input.view,packet.input.unit,4,0x60050000u};
            for(unsigned i=0;i<args.size();++i)put(top+4*i,args[i]);
        }
        require(count.load()==start+5,"Display did not publish five caller words");
        // Model setup can change a real caller word. An out-of-date packet
        // must not survive the intervening write or publish the prefix twice.
        if(mode==Mode::nested)put(top+4u,0xffffffffu);
        if(!retained.empty()) {
            const auto stamp=count.load();
            std::fill(retained.begin(),retained.end(),std::byte{255});
            require(count.load()==stamp,"Retained byte control changed the write count");
        }
        if(mode==Mode::trace)other_trace=true;
        const auto before=count.load();
        std::string fault;
        try {
            if(!prepared || !models::deliver_display(*this,permit,services,abi,*input.floating_point,packet,models::enter))
                Required{this}(bank,{0x168dedu,0x168dedu,false},abi,observer);
        } catch(const std::exception &error) {fault=error.what();}
        return {abi,pc,external,count.load()-before,bank.checkpoint(),events,records,fault};
    }
    Outcome run() {
        physics_step_detail::FpScope controls(*input.floating_point);
        Serial count(bank,Serial::Visibility::CallBoundary);
        serial=&count;
        std::optional<Serial> per_store;
        if(mode==Mode::per_store)per_store.emplace(bank);
        models::Owner permit{bank,count,this,pc,mode==Mode::wrong_stack?input.gp[4]-128u:stack,stack+8192u,
            [](const void *context,Word address,std::size_t)noexcept {
                const auto &f=*static_cast<const Fixture*>(context);
                return f.mode!=Mode::anchors || address!=unit::globals::unit;
            }};
        WorldState state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        state.load(input);

        auto route=[](WorldState &s, Word target, Word site){s.required(site,target,false);};
        controls::Adapter<WorldState, decltype(route)> frame(state,&pc,nullptr,route);
        frame.load();
        native_object_tick_detail::boundary::Memory<decltype(frame)> memory{frame};
        const auto start=count.load();
        std::string fault;
        {
            std::optional<models::Scope<Fixture>> provider,nested;
            if(enabled)provider.emplace(permit,services,*this,models::enter);
            if(enabled && mode==Mode::nested)nested.emplace(permit,services,*this,models::enter);
            try {
                unit::first_person_unit::gather_for_view(memory,frame,{unit::none,unit::none,input.gp[6]});
                frame.publish(pc);
            } catch(const std::exception &error){fault=error.what();}
        }
        require(!models::Provider::current,"stale model provider");
        return {state.save(),pc,external,count.load()-start,bank.checkpoint(),events,records,fault};
    }
};

void original(const Json &row,Fixture &fixture,const Outcome &actual,const Outcome &checked) {
    Abi expected=fixture.input;
    expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");expected.eflags=row.at("final_eflags");
    floating(expected,row.at("final_fp"));
    if(!same(expected,actual.abi)) {
        differences(expected,actual.abi);
        throw std::runtime_error("Xbox model state differs");
    }
    std::vector<Store> original;
    for(const auto &write:row.at("writes"))
        original.push_back({write.at("instruction"),write.at("address"),decode(write.at("before")),
                            decode(write.at("written"))});
    require(original==checked.observed && original.size()==actual.writes,"Xbox model ordered writes");
    for(const auto &region:row.at("banks")) {
        const auto bytes=decode(region.at("after"));
        const auto span=fixture.bank.view(region.at("address").get<Word>(),bytes.size());
        require(std::ranges::equal(span,bytes),"Xbox model memory");
    }

    if(row.contains("view"))return;
    std::size_t i{};
    models::Input args{expected.gp[6],row.at("unit"),4,unit::globals::models};
    models::publish(fixture.input.gp[4],args,[&](Word pc,Word address,Word value) {
        const auto &store=original.at(i++);
        require(store.instruction==pc && store.address==address &&
                std::ranges::equal(store.written,std::as_bytes(std::span(&value,1))),"Caller store order");
    });
    require(i==6u,"Missing caller store");
}

// In a populated view the first child may overwrite caller arguments.
// Run the actual call helper and check both future loads and a relocated EBP.
void reloaded_arguments() {
    SourceRuntimeMemory bank;
    bank.mount(stack,std::vector<std::byte>(8192),Access::ReadWrite,"first-person stack");
    Services services;
    Observer observer;
    WorldState state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
    Word pc{};
    const models::Input input{3u,7u,4u,unit::globals::models};
    auto change=[](WorldState &child, Word target, Word site) {
        require(target==0xbac30u && site==0x168f0du,"unexpected replacement");
        child.gp[4]+=4u;
        child.gp[5]+=0x80u;
        const std::array<Word,4> changed{2u,21u,1u,stack+0x1000u};
        child.memory.write(child.gp[5]+8u,std::as_bytes(std::span(changed)));
    };
    model::Frame<WorldState,decltype(change),false> frame(state,&pc,nullptr,change,&input);
    state.gp[4]=stack+0x500u;
    state.gp[5]=stack+0x700u;
    require(frame.get(0x168e17u,model::view)==3u && frame.get(0x168e6cu,model::unit)==7u,"initial direct inputs");
    frame.child(0x168f0du,0x168f12u,0xbac30u);
    require(frame.get(0x168f84u,model::capacity)==1u && frame.get(0x168fbdu,model::records)==stack+0x1000u &&
            frame.get(0x1690ffu,model::view)==2u,"stale first-person frame");
}
void display_cases(const Json &rows) {
    unsigned direct{}, ordered{}, faults{}, interrupted{}, comparisons{};
    const std::array modes{Mode::ordinary,Mode::missing_session,Mode::observer,Mode::guarded,Mode::trace,
        Mode::stale,Mode::anchors,Mode::per_store,Mode::composition,Mode::unsealed,Mode::changed_executor,
        Mode::nested,Mode::active_fp,Mode::wrong_stack,Mode::rewrite_argument,Mode::retained_view};
    for(const auto &row:rows) {
        for(auto mode:modes) {
            if(row.at("id").get<unsigned>()>=8 && mode!=Mode::ordinary)continue;
            Fixture checked(row,mode,false),actual(row,mode,true);
            const auto a=checked.display(row),b=actual.display(row);
            if(!same(a.abi,b.abi) || a.memory!=b.memory || a.cursor!=b.cursor ||
               a.events!=b.events || a.fault!=b.fault || a.writes!=b.writes ||
               (mode!=Mode::ordinary && a.observed!=b.observed)) {
                differences(a.abi,b.abi);
                std::cerr<<"display "<<row.at("id")<<" mode "<<unsigned(mode)<<" cursor "<<a.cursor
                         <<"/"<<b.cursor<<" writes "<<a.writes<<"/"<<b.writes<<" errors "<<a.fault<<"/"<<b.fault<<"\n";
                throw std::runtime_error("Standalone model differs from checked dispatch");
            }
            if(mode==Mode::ordinary) {
                require(a.calls==1 && b.fault.empty() && b.cursor==0x16910fu,"Standalone model completion");
                original(row,actual,b,a);
                ordered+=unsigned(b.writes);
                direct+=b.calls==0;
            } else if(mode==Mode::missing_session) {
                require(!b.fault.empty() && b.cursor==0x168dffu,"Standalone model interrupted");
                interrupted+=b.calls==0;
            } else require(b.calls==1,"Unexpected standalone model admission");
            faults+=!b.fault.empty();
            ++comparisons;
        }
    }
    std::cout<<Json{{"direct",direct},{"physical",rows.size()},{"ordered",ordered},
                   {"comparisons",comparisons},{"faults",faults},{"interrupted",interrupted}}.dump()<<'\n';
}
} // namespace

int main(int argc,char **argv)try {
    require(argc==2,"expected physical fixture");
    reloaded_arguments();
    const auto rows=Json::parse(std::ifstream(argv[1]));
    if(rows.at(0).contains("view")) {display_cases(rows);return 0;}
    unsigned direct{},compared{},faults{},ordered{},interrupted{};
    for(const auto &row:rows) {
        for(unsigned test=0;test<(row.at("id").get<unsigned>()<8 ? unsigned(Mode::count) : 1u);++test) {
            const Mode mode=Mode(test);
            Fixture prior(row,mode,false),current(row,mode,true);
            const auto checked=prior.run(),actual=current.run();
            if(!same(checked.abi,actual.abi) || checked.memory!=actual.memory || checked.cursor!=actual.cursor ||
               checked.events!=actual.events || checked.writes!=actual.writes || checked.fault!=actual.fault ||
               (mode!=Mode::ordinary && checked.observed!=actual.observed)) {
                differences(checked.abi,actual.abi);
                std::cerr<<"case "<<row.at("id")<<" mode "<<test<<" cursor "<<checked.cursor<<"/"<<actual.cursor
                         <<" writes "<<checked.writes<<"/"<<actual.writes<<" errors "<<checked.fault<<"/"<<actual.fault<<"\n";
                throw std::runtime_error("Model call differs from checked dispatch");
            }

            if(mode==Mode::ordinary) {
                require(checked.calls==1 && actual.fault.empty() && actual.cursor==0x3d35fu,"Model did not complete");
                original(row,current,actual,checked);
                ordered+=unsigned(actual.writes);
                direct+=actual.calls==0;
            } else if(mode==Mode::missing_session) {
                require(!actual.fault.empty() && checked.calls==1 && actual.cursor==0x168dffu,"Model interruption");
                interrupted+=actual.calls==0;
            } else require(actual.calls==checked.calls,"Unexpected model admission");
            faults+=!actual.fault.empty();
            ++compared;
        }
    }
    std::cout<<Json{{"direct",direct},{"physical",rows.size()},{"ordered",ordered},{"comparisons",compared},
                   {"faults",faults},{"interrupted",interrupted}}.dump()<<'\n';
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
