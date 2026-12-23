#pragma once

// Physical checks shared by local vector and particle property calls.
// Each owner supplies its actual calling adapter, checked child and output
// stream. All mutations run once through each route on independent banks.
#include "native_tu15_motion_transfer_common.hpp"
#include "physics/runtime/native_tu15_frame_tick.hpp"

namespace local_vector_test {
using namespace motion_transfer_test;

enum class Mode {
    ordinary, observer, guarded, protected_arg, protected_slot, trace, stale, anchors,
    unmapped_constants, short_input, lost_stack, split_stack, read_only, per_store, composition,
    unaligned, unsealed, changed_executor, nested, active_fp, wrong_stack, rewrite_argument, count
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
template<class Kernel> struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observer;
    Mode mode;
    bool enabled,trace{},other_trace{},nested_caller_frame{},guarded{},registered{};
    unsigned execution_depth=1;
    std::vector<Word> vehicle_input_resets,events;
    std::vector<Store> records;
    Word pc{},external{},slot{},site{};
    bool inlined{};
    const Serial *serial{};

    struct Required {
        Fixture *owner;
        void operator()(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRuntimeCall &call,
                        Abi &packet,const Observer &o)const {
            if constexpr(requires { Kernel::required(*owner,memory,call,packet,o); })
                Kernel::required(*owner,memory,call,packet,o);
            else single(memory,call,packet,o);
        }
        void single(SourcePhysicsContactMemory &memory,const SourcePhysicsContactRuntimeCall &call,
                    Abi &packet,const Observer &o)const {
            require(&memory==&owner->bank && !call.tail && call.target==Kernel::target &&
                    call.instruction==owner->site,"Unexpected local vector call");
            ++owner->external;
            physics_step_detail::FpScope controls(*packet.floating_point);
            WorldState state{memory,o,owner->services,SourcePhysicsContactImage::TitleUpdate15};
            state.load(packet);
            auto body=Kernel::child(state,owner->pc);
            body.load();
            try {body.run();} catch(...) {packet=state.save();throw;}
            packet=state.save();
        }
        static bool matches(const Services::RequiredOwner &fn,const void *expected)noexcept {
            const auto *route=fn.target<Required>();
            return route && route->owner==expected;
        }
    };
    static bool valid_frame_transfer(const void *self,const native_frame_tick::Owner &owner,const Services &services)noexcept {
        const auto &f=*static_cast<const Fixture*>(self);
        return f.mode!=Mode::stale && owner.receipts==&f && &owner.bank==&f.bank &&
               &owner.serial==f.serial && &owner.cursor==&f.pc && &services==&f.services;
    }
    void put(Word address,Word value) {bank.write(address,std::as_bytes(std::span(&value,1)));}
    Fixture(const Json &row,Mode test,bool direct,bool outer)
        :mode(test),enabled(direct),site(Kernel::site(row)),inlined(outer) {
        input.gp=row.at("gp");input.xmm=row.at("xmm");input.eflags=row.at("eflags");
        floating(input,row.at("before_fp"));
        const auto top=input.gp[4];
        slot=top+Kernel::output_offset;
        for(const auto &region:row.at("banks")) {
            const Word base=region.at("address");
            auto bytes=decode(region.at("before"));
            if(test==Mode::unmapped_constants && base==0x46a000u)continue;
            if(test==Mode::ordinary && base==0x46a000u && row.at("id").get<unsigned>()%2u) {
                // The multiplayer bank exposes the individual literals
                // without granting a spanning view over their neighbours.
                const auto region=std::span(bytes);
                bank.mount(base,region.first(0xcc),Access::ReadWrite,"prefix");
                for(unsigned offset=0xcc;offset<0xec;offset+=4)
                    bank.mount(base+offset,region.subspan(offset,4),Access::ReadWrite,"individual word");
                bank.mount(base+0xec,region.subspan(0xec),Access::ReadWrite,"suffix");
                require(!bank.try_read_view(base+0xd0u,28),"Split constant view unexpectedly admitted");
            } else if(test==Mode::split_stack && base==stack) {
                const auto split=top-stack-Kernel::split_depth;
                bank.mount(base,std::span(bytes).first(split),Access::ReadWrite,"stack locals");
                bank.mount(base+split,std::span(bytes).subspan(split),Access::ReadWrite,"second mapping");
            } else if(test==Mode::lost_stack && base==stack) {
                bank.mount(top-Kernel::short_depth,std::span(bytes).subspan(top-stack-Kernel::short_depth),
                           Access::ReadWrite,"short stack");
            } else if(test==Mode::short_input && base==stack) {
                bank.mount(base,std::span(bytes).first(top-stack+Kernel::short_size),Access::ReadWrite,"short input");
            } else if(test==Mode::read_only && base==stack) {
                const auto at=slot-stack;
                bank.mount(base,std::span(bytes).first(at),Access::ReadWrite,"stack");
                bank.mount(slot,std::span(bytes).subspan(at),Access::ReadOnly,"output");
            } else bank.mount(base,bytes,Access::ReadWrite,"local vector");
        }
        if(test==Mode::unaligned)input.gp[4]+=Kernel::misalignment;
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
                   (mode==Mode::protected_slot && address==slot+8u))throw std::runtime_error("interrupted write");
            });
            guarded=true;
        }
        if(test==Mode::rewrite_argument) {
            // The validated receipts object is inert on an admitted interval.
            // An active observer has its own identity, as it does in World.
            source_runtime_register_write_observer(bank,&events,[this](Word address,std::size_t size) {
                events.insert(events.end(),{pc,address,Word(size)});
                Kernel::rewrite(*this,address);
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
        native_frame_tick::Owner permit{bank,count,this,pc,mode==Mode::wrong_stack?input.gp[4]-Kernel::limit:stack,stack+8192u,
            [](const void *context,Word address,std::size_t bytes)noexcept {
                const auto &f=*static_cast<const Fixture*>(context);
                return f.mode!=Mode::anchors || address>f.slot || f.slot-address>=bytes;
            }};
        WorldState state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        state.load(input);
        const auto start=count.load();
        std::string fault;
        {
            std::optional<typename Kernel::template Scope<Fixture>> provider,nested;
            if(enabled)provider.emplace(permit,services,*this);
            if(enabled && mode==Mode::nested)nested.emplace(permit,services,*this);
            try {Kernel::call(state,pc,input,site,inlined);} catch(const std::exception &error){fault=error.what();}
        }
        require(!Kernel::Provider::current,"Stale local vector provider");
        return {state.save(),pc,external,count.load()-start,bank.checkpoint(),events,records,fault};
    }
};

template<class Kernel>
void original(const Json &row,Fixture<Kernel> &fixture,const Outcome &actual,const Outcome &checked) {
    Abi expected=fixture.input;
    expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");expected.eflags=row.at("final_eflags");
    floating(expected,row.at("final_fp"));
    if(!same(expected,actual.abi)) {
        differences(expected,actual.abi);
        std::cerr<<"original case "<<row.at("id")<<", inlined "<<fixture.inlined<<"\n";
        throw std::runtime_error("Xbox vector state differs");
    }
    std::vector<Store> original;
    for(const auto &write:row.at("writes"))
        original.push_back({write.at("instruction"),write.at("address"),decode(write.at("before")),
                            decode(write.at("written"))});
    require(original==checked.observed && original.size()==actual.writes,"Xbox vector ordered writes");
    for(const auto &region:row.at("banks")) {
        const auto bytes=decode(region.at("after"));
        std::vector<std::byte> observed(bytes.size());
        fixture.bank.read(region.at("address").get<Word>(),observed);
        if(observed!=bytes) {
            const auto j=std::mismatch(bytes.begin(),bytes.end(),observed.begin()).first-bytes.begin();
            std::cerr<<"case "<<row.at("id")<<" address "<<std::hex<<region.at("address").get<Word>()+j
                     <<" expected "<<std::to_integer<unsigned>(bytes[j])
                     <<" observed "<<std::to_integer<unsigned>(observed[j])<<std::dec<<"\n";
            throw std::runtime_error("Xbox vector memory");
        }
    }
    // Confirm that the direct writes also retain the physical PCs and
    // order. The live window itself deliberately has no observer.
    physics_step_detail::FpScope controls(*fixture.input.floating_point);
    WorldState state{fixture.bank,fixture.observer,fixture.services,SourcePhysicsContactImage::TitleUpdate15};
    state.load(fixture.input);
    const auto top=fixture.input.gp[4];
    std::size_t index{};
    Kernel::write(state,fixture.bank,row,fixture.site,top,[&](Word pc,Word address,auto value){
        const auto &store=original.at(index++);
        require(store.instruction==pc && store.address==address &&
                std::ranges::equal(store.written,std::as_bytes(std::span(&value,1))),"Vector store ordering");
    });
    require(index==original.size(),"Missing vector write");
}

template<class Kernel>
int run(int argc,char **argv)try {
    require(argc==2,"expected physical fixture");
    const auto rows=Json::parse(std::ifstream(argv[1]));
    if constexpr(requires { Kernel::verify_extra(rows); }) Kernel::verify_extra(rows);
    unsigned direct{},compared{},faults{},ordered{};
    for(const auto &row:rows)for(bool outer:Kernel::routes) {
        for(unsigned test=0;test<(row.at("id").get<unsigned>()<9 ? unsigned(Mode::count) : 1u);++test) {
            const Mode mode=Mode(test);
            Fixture<Kernel> prior(row,mode,false,outer),current(row,mode,true,outer);
            const auto checked=prior.run();
            const auto actual = [&] {
                if constexpr(requires { Kernel::measured(current,row,mode); }) return Kernel::measured(current,row,mode);
                else return current.run();
            }();
            if(!same(checked.abi,actual.abi) || checked.memory!=actual.memory || checked.cursor!=actual.cursor ||
               checked.events!=actual.events || checked.writes!=actual.writes || checked.fault!=actual.fault ||
               (mode!=Mode::ordinary && checked.observed!=actual.observed)) {
                differences(checked.abi,actual.abi);
                std::cerr<<"case "<<row.at("id")<<" mode "<<test<<" cursor "<<checked.cursor<<"/"<<actual.cursor
                         <<" writes "<<checked.writes<<"/"<<actual.writes<<" errors "<<checked.fault<<"/"<<actual.fault<<"\n";
                throw std::runtime_error("Vector differs from checked dispatch");
            }
            const bool before_call = [&] {
                if constexpr(requires { Kernel::before_call(mode,row); })return Kernel::before_call(mode,row);
                return mode==Mode::protected_arg;
            }();
            require(checked.calls==(before_call ? 0u : 1u),"Unexpected checked dispatch count");
            if(mode==Mode::ordinary) {
                require(actual.fault.empty() && actual.cursor==Kernel::last(row),"Vector did not complete");
                original(row,current,actual,checked);
                ordered+=unsigned(actual.writes);
                direct+=actual.calls==0;
            } else {
                require(actual.calls==checked.calls,"Unexpected vector admission");
            }
            faults+=!actual.fault.empty();
            ++compared;
        }
    }
    std::cout<<Json{{"direct",direct},{"physical",rows.size()},{"ordered",ordered},{"comparisons",compared},
                   {"interrupted",faults}}.dump()<<'\n';
    return 0;
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
} // namespace local_vector_test
