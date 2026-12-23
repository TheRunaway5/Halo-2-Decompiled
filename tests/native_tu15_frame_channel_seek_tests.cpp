// tools/validate_native_frame_channel_seek_tu15.py supplies the original
// TU1.5 seek through the boundary of the first animation event.
#include "gameplay/animation/native_tu15_frame_channel_seek_kernel.hpp"
#include "gameplay/animation/native_tu15_frame_channel_seek_entry.hpp"
#include "gameplay/animation/native_tu15_channel_seek.hpp"
#include "physics/runtime/native_tu15_node_descriptor_lookup.hpp"
#include "physics/runtime/native_tu15_node_resource_lifecycle.hpp"
#include "physics/runtime/native_tu15_node_resource.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace channel = native_frame_channel_seek;
namespace advance = native_channel_advance_detail;
namespace seek = native_channel_seek_detail;

enum class Mode {
    ordinary, missing_graph, observer, guarded, protected_arg, protected_channel, protected_child,
    trace, stale, anchors, lost_stack, split_stack, read_only, per_store, composition,
    unsealed, changed_executor, nested, active_fp, wrong_stack, rewrite_argument,
    replaced, changed_step, resource_gate, count
};
thread_local Mode mode_now;
void unexpected(WorldState &) { throw std::runtime_error("unexpected child"); }
void run_1e3270(WorldState &s) { unexpected(s); }
void run_126200(WorldState &s) { unexpected(s); }
namespace original_resource {
#include "resource_child.inc"
}
thread_local Word seek_top, updates;
void run_1e5af0(WorldState &s) {
    if (mode_now == Mode::resource_gate && ++updates == 2u) {
        // The second lookup runs in 1CE950, after the seek published all six words.
        w(s.memory, s.observe, 0x1e5af0u, seek_top - 16u, 4u, 0x40800000u);
        w(s.memory, s.observe, 0x1e5af0u, seek_top - 8u, 4u, 0x82828282u);
        w(s.memory, s.observe, 0x1e5af0u, seek_top - 4u, 4u, 0xa2a2a2a2u);
    }
    original_resource::run_1e5af0(s);
}
static void run_1e5c80(WorldState &);
void dispatch(WorldState &s, Word target, Word, bool tail) {
    if (!tail && target == 0x1e5af0u) return run_1e5af0(s);
    require(!tail && target == 0x1e5c80u, "Unexpected descriptor dispatch");
    run_1e5c80(s);
}
#include "channel_children.inc"

// Only the two callback tests go beyond the original instruction interval.
// Model replacement of the active animation and a changed step separately.
void event(WorldState &s) {
    if (mode_now == Mode::resource_gate) {
        require(updates == 2u && s.gp[3] == 0x82828282u &&
                r(s.memory, s.gp[4]+20u,4u) == 0x40800000u &&
                r(s.memory, s.gp[4]+24u,4u) == 0xa2a2a2a2u, "Stale arguments after resource callback");
        throw std::runtime_error("event reached");
    }
    if (mode_now == Mode::replaced)
        w(s.memory, s.observe, 0x1cf700u, s.gp[5] + 4u, 2u, 0x4321u);
    else if (mode_now == Mode::changed_step)
        w(s.memory, s.observe, 0x1cf700u, s.gp[4] + 60u, 4u, 0xc0300000u);
    else throw std::runtime_error("event reached");
    s.gp[0] = 0x83u;
    s.gp[4] += 28u;
}
void place(WorldState &s) {
    require(mode_now == Mode::changed_step && r(s.memory, s.gp[4]+4u,4u) == 0xc0300000u,
            "Stale step after animation event");
    s.gp[4] += 8u;
}

void enter(WorldState &s, Word *pc, const channel::Input &a) {
    channel::deliver<WorldState>(s, pc, a, run_1cee60, run_1e3150, event, unexpected, unexpected, place);
}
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
            require(&memory == &owner->bank && !call.tail && call.target == 0x1ce950u &&
                    call.instruction == 0x1cec4au, "Unexpected advance target");
            ++owner->external;
            WorldState state{memory,o,owner->services,SourcePhysicsContactImage::TitleUpdate15};
            state.load(packet);
            advance::Adapter frame(state,&owner->pc,static_cast<native_object_tick_detail::Trace<WorldState> *>(nullptr),
                                   run_1cee60,run_1e3150,event,unexpected,unexpected,place);
            try {
                frame.load();
                frame.run();
            } catch (...) { packet=state.save();throw; }
            packet=state.save();
        }
        static bool matches(const Services::RequiredOwner &fn,const void *expected)noexcept {
            const auto *route=fn.target<Required>();
            return route && route->owner==expected;
        }
    };
    static bool valid_frame_transfer(const void *self,const channel::Owner &owner,const Services &services)noexcept {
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
            } else bank.mount(base,bytes,test==Mode::read_only && base==0x61000000u?
                               Access::ReadOnly:Access::ReadWrite,"session");
        }

        if(test==Mode::missing_graph)put(input.gp[6],0x8000ffffu);
        if(test==Mode::resource_gate) {
            put(0x51df20u,0x101u);
            const Word index=r(bank,input.gp[6]+6u,2u);
            put(input.gp[6]+4u,(index<<16u)|0xffffu);
            const Word node=0x61000800u+index*0x6cu;
            put(node+0x14u,r(bank,node+0x14u,2u));
            put(node+0x30u,0xffffffffu);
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

        if(test==Mode::guarded || test==Mode::protected_arg || test==Mode::protected_channel ||
           test==Mode::protected_child) {
            source_runtime_register_write_guard(bank,this,[this](Word address,std::size_t size) {
                events.insert(events.end(),{pc,address,Word(size)});
                if((mode==Mode::protected_arg && address==input.gp[4]-12u) ||
                   (mode==Mode::protected_channel && address==input.gp[6]+20u) ||
                   (mode==Mode::protected_child && address==input.gp[4]-60u))
                    throw std::runtime_error("interrupted write");
            });
            guarded=true;
        }
        if(test==Mode::rewrite_argument) {
            source_runtime_register_write_observer(bank,&events,[this](Word address,std::size_t size) {
                events.insert(events.end(),{pc,address,Word(size)});
                if(pc==0x1cec47u && address==input.gp[4]-12u)put(input.gp[4]-4u,0x31415926u);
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
        channel::Owner permit{bank,count,this,pc,mode==Mode::wrong_stack?input.gp[4]-64u:stack,stack+8192u,
            [](const void *context,Word address,std::size_t)noexcept {
                const auto &f=*static_cast<const Fixture*>(context);
                return f.mode!=Mode::anchors || address!=f.input.gp[6];
            }};
        WorldState state{bank,observer,services,SourcePhysicsContactImage::TitleUpdate15};
        state.load(input);

        auto route=[](WorldState &s, Word target, Word site){if (target == 0x1e3150u) run_1e3150(s);
            else s.required(site,target,false);};
        seek::Adapter<WorldState, decltype(route)> frame(state,&pc,nullptr,route);
        frame.load();
        mode_now = mode;
        seek_top=input.gp[4];
        updates=0;
        const auto start=count.load();
        std::string fault;
        {
            std::optional<channel::Scope<Fixture>> provider,nested;
            if(enabled)provider.emplace(permit,services,*this,enter);
            if(enabled && mode==Mode::nested)nested.emplace(permit,services,*this,enter);
            try {
                frame.run();
            } catch(const std::exception &error){fault=error.what();}
        }
        require(!channel::Provider::current,"stale seek provider");
        return {state.save(),pc,external,count.load()-start,bank.checkpoint(),events,records,fault};
    }
};

void original(const Json &row,Fixture &fixture,const Outcome &actual,const Outcome &checked) {
    Abi expected=fixture.input;
    expected.gp=row.at("final_gp");expected.xmm=row.at("final_xmm");expected.eflags=row.at("final_eflags");
    floating(expected,row.at("final_fp"));
    if(!same(expected,actual.abi)) {
        differences(expected,actual.abi);
        throw std::runtime_error("Xbox channel state differs");
    }
    std::vector<Store> original;
    for(const auto &write:row.at("writes"))
        original.push_back({write.at("instruction"),write.at("address"),decode(write.at("before")),
                            decode(write.at("written"))});
    if (original != checked.observed || original.size() != actual.writes) {
        std::cerr << "row " << row.at("id") << " stores " << original.size() << " "
                  << checked.observed.size() << " " << actual.writes << '\n';
        for (std::size_t i = 0; i < std::min(original.size(),checked.observed.size()); ++i) {
            const auto &a=original[i], &b=checked.observed[i];
            if (a!=b) std::cerr<<i<<" "<<std::hex<<a.instruction<<"/"<<a.address<<" expected, "
                               <<b.instruction<<"/"<<b.address<<" observed\n";
            if (a != b) {
                for (const auto *part : {&a.before,&a.written,&b.before,&b.written}) {
                    for (auto byte : *part) std::cerr << " " << unsigned(byte);
                    std::cerr << " | ";
                }
                std::cerr << '\n';
            }
        }
        throw std::runtime_error("Xbox channel ordered writes");
    }
    for(const auto &region:row.at("banks")) {
        const auto bytes=decode(region.at("after"));
        const auto span=fixture.bank.view(region.at("address").get<Word>(),bytes.size());
        require(std::ranges::equal(span,bytes),"Xbox channel memory");
    }

    const auto start = std::ranges::find(original, 0x1cec41u, &Store::instruction);
    require(start != original.end() && original.end() - start >= 6, "Missing seek arguments");
    auto i = start;
    auto gp = fixture.input.gp;
    gp[2]=row.at("arguments").at(4);
    gp[0]=row.at("arguments").at(3);
    gp[1]=row.at("arguments").at(2);
    const auto args = channel::publish(gp[4], gp, [&](Word pc, Word address) {
        require(pc == 0x1cec42u && address == gp[4]+4u && i == start+1, "Seek load order");
        return row.at("arguments").at(1).get<Word>();
    }, [&](Word pc, Word address, Word value) {
        require(i->instruction == pc && i->address == address &&
                std::ranges::equal(i->written, std::as_bytes(std::span(&value,1))), "Seek store order");
        ++i;
    });
    require(i == start + 6 && args.channel == gp[6], "Incomplete seek prefix");
}
}

int main(int argc,char **argv) try {
    require(argc==2,"expected physical fixture");
    const auto rows=Json::parse(std::ifstream(argv[1]));
    unsigned direct{},compared{},faults{},ordered{},callbacks{};
    for(const auto &row:rows) {
        for(unsigned test=0;test<(row.at("id").get<unsigned>()<8 ? unsigned(Mode::count) : 1u);++test) {
            const Mode mode=Mode(test);
            Fixture prior(row,mode,false),current(row,mode,true);
            const auto checked=prior.run(),actual=current.run();
            if(!same(checked.abi,actual.abi) || checked.memory!=actual.memory || checked.cursor!=actual.cursor ||
               checked.events!=actual.events || checked.writes!=actual.writes || checked.fault!=actual.fault ||
               (mode==Mode::observer && checked.observed!=actual.observed)) {
                std::cerr<<"row "<<row.at("id")<<" mode "<<test<<" targets "<<checked.calls<<" "<<actual.calls
                         <<" pc "<<std::hex<<checked.cursor<<" "<<actual.cursor<<" "<<checked.fault<<" "<<actual.fault<<'\n';
                differences(checked.abi,actual.abi);
                throw std::runtime_error("Seek differs from standard dispatch");
            }
            if (mode==Mode::ordinary) {
                require(checked.calls==1 && actual.fault=="event reached" && actual.cursor==0x1ce9ffu,
                        "Seek did not reach the event");
                original(row,current,actual,checked);
                ordered+=unsigned(actual.writes);
                direct+=actual.calls==0;
            } else if (mode==Mode::resource_gate) {
                require(checked.calls==1 && actual.fault=="event reached" && actual.cursor==0x1ce9ffu,
                        "Resource callback did not reach the event");
                callbacks+=actual.calls==0;
            } else if (mode==Mode::replaced || mode==Mode::changed_step) {
                require(checked.calls==1 && actual.fault.empty() && actual.cursor==0x1cec4fu &&
                        actual.abi.gp[4]==current.input.gp[4]+20u, "Event callback returned stale data");
                callbacks+=actual.calls==0;
            } else require(actual.calls==checked.calls, "Unexpected seek admission");
            faults+=!actual.fault.empty() && actual.fault!="event reached";
            ++compared;
        }
    }
    std::cout<<Json{{"direct",direct},{"physical",rows.size()},{"ordered",ordered},{"comparisons",compared},
                   {"faults",faults},{"callbacks",callbacks}}.dump()<<'\n';
} catch(const std::exception &e) {std::cerr<<e.what()<<'\n';return 1;}
