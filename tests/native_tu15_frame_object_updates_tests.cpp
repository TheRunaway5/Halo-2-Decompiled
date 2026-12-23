// Original instruction and forced-dispatch controls driven by
// tools/validate_native_frame_object_updates_tu15.py.
#include "physics/runtime/native_tu15_frame_object_updates_scope.hpp"
#include "physics/runtime/native_tu15_object_subtree.hpp"
#include "physics/runtime/native_tu15_object_component_tick.hpp"
#include "physics/runtime/native_tu15_component_transform.hpp"
#include "physics/runtime/native_tu15_entity_dirty_frame.hpp"
#include "physics/vehicles/native_tu15_vehicle_pose_update.hpp"
#include "physics/vehicles/native_tu15_vehicle_motion_updates.hpp"
#include "physics/vehicles/native_tu15_motion_transforms.hpp"
#include "physics/vehicles/physics_vehicle_motion_math_internal.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace halo2;
namespace updates = native_frame_object_updates;
namespace vehicle = native_vehicle_motion_updates;
namespace subtree = native_object_subtree_detail;
using physics_vehicle_motion_math_detail::MathState;
using physics_step_detail::r;
using physics_step_detail::w;
#include "object_island.inc"
using Motion = physics_vehicle_motion_detail::MotionState;
using State = updates::State;
using Services = updates::Services;
using Word = updates::Word;
using Access = SourceRuntimeMemory::Access;
using Page = std::array<std::byte,4096>;
constexpr Word stack = 0x600fe000, data = 0x61000000;
enum class Mode : Word {
    direct, alias, network, record, guard, observer, after, missing, readonly, bounds, watched, serial,
    trace, nested, changed, shadow, verify, presented, wrong_entry, wrong_component, no_journal, gap_watched
};
struct Event {
    Word site, at, bytes;
    std::array<std::byte,8> before, written;
};
static_assert(sizeof(Event) == 28);

void require(bool value, const char *message) {
    if (!value) throw std::logic_error(message);
}
template<class T> void get(T &value) {
    std::cin.read(reinterpret_cast<char *>(&value),sizeof(value));
    require(bool(std::cin),"Truncated object fixture");
}
template<class T> void send(const T &value) {
    std::cout.write(reinterpret_cast<const char *>(&value),sizeof(value));
    require(bool(std::cout),"Failed object result");
}

struct Required {
    Services *live;
    static bool matches(const Services::RequiredOwner &owner, const void *context) noexcept {
        const auto *p = owner.target<Required>();
        return p && p->live == context;
    }
    void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &,
                    SourcePhysicsWorldRuntimeAbi &, const SourcePhysicsContactRecordObserver &) const {
        throw std::logic_error("Unexpected external object call");
    }
};

// The selected Phantom Vehicle entries observe Map Pack PCs through the
// TU1.5 instruction map. Both store observers and the live instruction
// service receive the original TU1.5 PC after this relocation.
Word selected(Word site) {
    if ((site >= 0xb8630 && site <= 0xb86b1) || (site >= 0xbb050 && site <= 0xbb0b4))
        return site+0x1140;
    if ((site >= 0x143860 && site <= 0x143911) || (site >= 0x1441d0 && site <= 0x1442de))
        return site+0x1390;
    return site;
}
struct Route {
    Word &pc, &children, &notices;
    void operator()(State &s, Word target, Word site) const {
        ++children;
        Services services;
        services.instruction = [&](Word at){ pc = selected(at); };
        if (target == 0x1d9ec0u) {
            require(site == updates::tick_site || site == updates::cluster_site,"Wrong island caller");
            services.instruction_cursor = {&pc,nullptr,nullptr,native_census_detail::service_sites,
                                            std::this_thread::get_id(),&services.instruction.target_type(),true,true};
            services.required_owner = [&](auto &memory,const SourcePhysicsContactRuntimeCall &call,
                                           auto &abi,const auto &observer) {
                require(call.instruction == 0x1d9edd && call.target == 0x315c90 && !call.tail,"Wrong body query");
                ++notices;
                ObservedWorldState body{memory,observer,services,s.image};
                body.selected_observation_pcs = true;
                body.load(abi);
                try { run_3121a0(body); }
                catch (...) { abi = body.save(); throw; }
                abi = body.save();
            };
            MathState child{s.memory,s.observe,services,s.image};
            child.load(s.save());
            try { run_1d9ec0(child); }
            catch (...) { s.load(child.save()); throw; }
            s.load(child.save());
            return;
        }
        SourcePhysicsContactRecordObserver observe;
        if (s.observe) observe = [&](auto event){ event.instruction = selected(event.instruction); s.observe(event); };
        Motion child{s.memory,observe,services,s.image};
        child.load(s.save());
        try {
            if (target == 0xb9770) {
                require(site == 0xbe74e,"Wrong phantom caller");
                native_tu15_vehicle_pose_update::update(child,[&](Motion &v, Word dest, Word at, bool tail) {
                    require(dest == 0xb7e50 && at == 0xb86aa && !tail,"Wrong network transfer");
                    ++notices;
                    native_tu15_entity_dirty_detail::dispatch(v,[](Word p){return p;},services.instruction);
                });
            } else {
                require((site == updates::single_site || site == updates::multiple_site) &&
                        target == 0xbc190,"Wrong component caller");
                vehicle::Placement{{child}}.world([](Motion &v){ vehicle::Matrix{{v}}.basis(); },
                    [&](Motion &v){
                        using Frame = native_motion_transforms::Frame<Motion>;
                        const Frame frame{{v,&pc}};
                        Frame::Product{frame}.run();
                    });
            }
        } catch (...) { s.load(child.save()); throw; }
        s.load(child.save());
    }
};

void run(const Page &scale, const Page &table, const Page &network) {
    SourcePhysicsWorldRuntimeAbi input{};
    Word entry, stop, gap, control, status, mxcsr;
    Mode mode;
    get(entry); get(mode); get(stop); get(gap);
    get(input.gp); get(input.eflags); get(control); get(status); get(mxcsr); get(input.xmm);
    input.floating_point = SourcePhysicsFactoryFloatingPoint{std::uint16_t(control),mxcsr};
    input.x87_status = status;
    Page frame, objects;
    get(frame); get(objects);
    SourceRuntimeMemory bank;
    const auto page = [&](Word base, Page &bytes, bool mount) {
        const auto part = [&](Word offset, Word size, Access access) {
            const auto region = std::span(bytes).subspan(offset,size);
            if (mount) bank.mount(base+offset,region,access,"object fixture");
            else bank.read(base+offset,region);
        };
        if (gap >= base && gap-base < bytes.size()) {
            const Word at = gap-base;
            part(0,at,Access::ReadWrite);
            if (mode == Mode::readonly) part(at,4,Access::ReadOnly);
            part(at+4,bytes.size()-at-4,Access::ReadWrite);
        } else part(0,bytes.size(),Access::ReadWrite);
    };
    page(stack,frame,true); page(data,objects,true);
    bank.mount(0x46a000,scale,Access::ReadOnly,"unit scale");
    bank.mount(0x4ec000,table,Access::ReadOnly,"object datum table");
    bank.mount(0x4dc000,network,Access::ReadOnly,"network service");

    Word pc = entry, count{}, attempted{}, width{}, children{}, notices{};
    std::array<Event,40> events{};
    const bool velocity = entry == 0xbe74c;
    bool tracing = mode == Mode::trace;
    const std::array sites{0x38846eu,0x21f590u,0x33b595u};
    Services live;
    live.instruction = [&](Word at){ pc = at; };
    live.instruction_cursor = {&pc,&tracing,nullptr,sites,std::this_thread::get_id(),
                               &live.instruction.target_type(),true,true};
    live.required_owner = Required{&live};
    live.required_owner_policy = {&live.required_owner.target_type(),std::this_thread::get_id(),&live,Required::matches};
    SourcePhysicsContactRecordObserver observer;
    if (mode == Mode::record || mode == Mode::after) {
        observer = [&](const SourcePhysicsContactRecordStore &event) {
            require(count < events.size() && event.before.size() == event.written.size() &&
                    event.written.size() <= 8 && event.instruction == pc,"Wrong observed object store");
            auto &item = events[count++];
            item.site = pc;
            item.at = event.address;
            item.bytes = event.written.size();
            std::copy(event.before.begin(),event.before.end(),item.before.begin());
            std::copy(event.written.begin(),event.written.end(),item.written.begin());
            if (pc == stop) throw std::runtime_error("Stop after store");
        };
    }
    const auto watch = [&](Word at, std::size_t size) {
        if (pc == stop) {
            attempted = at;
            width = size;
            throw std::runtime_error("Stop before store");
        }
    };
    if (mode == Mode::guard) source_runtime_register_write_guard(bank,&watch,watch);
    if (mode == Mode::observer) source_runtime_register_write_observer(bank,&watch,watch);
    physics_step_detail::FpScope environment(*input.floating_point);
    State s{bank,observer,live,SourcePhysicsContactImage::TitleUpdate15};
    s.load(input);
    if (mode == Mode::changed) live.instruction = [&](Word at){ pc = at; };
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> other_serial;
    if (mode == Mode::serial) other_serial.emplace(bank);
    updates::Owner owner{bank,serial,&mode,pc,mode == Mode::bounds ? input.gp[4]-8 : stack,stack+4096,
        [](const void *context, Word, std::size_t bytes) noexcept {
            const auto m = *static_cast<const Mode *>(context);
            return m != Mode::watched && (m != Mode::gap_watched || bytes <= 52);
        }};
    const auto valid = [](const void *context, const updates::Owner &, const Services &actual) noexcept {
        return context == &actual && Required::matches(actual.required_owner,context);
    };
    Route route{pc,children,notices};
    native_object_tick_detail::Trace<State> trace;
    auto *log = mode == Mode::verify ? &trace : nullptr;
    bool failed{};
    const auto *prior = updates::Provider::current;
    try {
        const auto prepare = [&] {
            native_object_motion_tail::transform::Component<0x1dc270,State,Route> caller{s,&pc,log,route};
            caller.load();
            if (entry == 0x1dc34au) caller.multiple_body_frame();
            else caller.single_body_frame();
            caller.publish(pc);
        };
        if (mode >= Mode::presented) {
            const std::array range{SourceRuntimeNativeWriteRange{stack,4096u}};
            const std::array<const void *,2> inert{owner.receipts,&count};
            const auto lease = SourceRuntimeNativeWriteLease::for_call_boundary(bank,range,serial,inert);
            require(bool(lease),"Placement lease refused");
            updates::Scope placement(owner,live,&live,valid,
                updates::Placement{lease, mode == Mode::no_journal ? nullptr : &count,
                    input.gp[4]+0x144u+(mode == Mode::wrong_entry ? 4u : 0u),
                    input.gp[7]+(mode == Mode::wrong_component ? 4u : 0u)});
            const auto *binding = updates::Provider::current;
            require(!binding || (!binding->island && !binding->velocity),"Placement widened its authority");
            prepare();
        } else {
            updates::Scope scope(owner,live,&live,valid);
            std::optional<updates::Scope> nested;
            Services other;
            if (mode == Mode::nested) nested.emplace(owner,other,&other,valid);
            if (mode == Mode::shadow) live.required_owner_policy.executor = {};
            if (entry == 0x1d6fc1u) {
                auto dispatch = [&](State &state,Word target,Word site,bool tail) {
                    require(!tail,"Unexpected tail query"); route(state,target,site);
                };
                native_object_component_tick::Frame<State,decltype(dispatch)> caller{s,dispatch,nullptr,&pc};
                const bool active = caller.has_active_body();
                require(active == bool(s.gp[0]&255),"Wrong tick branch");
            } else if (entry == 0xbe653u) {
                auto unused = [](auto &){ throw std::logic_error("Unexpected cluster child"); };
                subtree::ClusterMoveBoundary caller{s,&pc,log,route,unused,unused,unused,unused,unused};
                caller.load();
                decltype(caller)::Kept kept{input.gp[3],input.gp[7],input.gp[2]+160u*(input.gp[0]&0xffffu),0};
                const auto active = caller.update_phantom(kept);
                caller.publish(pc);
                require(active == (s.gp[0]&255) && kept.record == s.gp[5] &&
                        kept.handle == s.gp[3] && kept.object == s.gp[7],"Wrong cluster handback");
            } else if (velocity) {
                auto unused = [](auto &){ throw std::logic_error("Earlier phantom child"); };
                subtree::ClusterMoveBoundary caller{s,&pc,log,route,unused,unused,unused,unused,unused};
                caller.load();
                decltype(caller)::Kept kept{input.gp[0],0,0,0};
                const bool moved = input.gp[1] == input.gp[4]+0x28;
                caller.finish_phantoms(kept,moved,input.gp[1]);
                caller.publish(pc);
            } else prepare();
        }
    } catch (const std::exception &error) {
        if (!stop || stop != pc) {
            std::cerr << "mode " << Word(mode) << " at " << std::hex << pc << " expected " << stop << '\n';
            throw;
        }
        failed = true;
    }
    if (mode == Mode::guard) source_runtime_unregister_write_guard(bank,&watch);
    if (mode == Mode::observer) source_runtime_unregister_write_observer(bank,&watch);
    require(updates::Provider::current == prior && failed == bool(stop),"Wrong scope or interrupted object exit");
    const auto result = s.save();
    send(pc); send(Word(serial.load())); send(Word(result.x87_depth)); send(result.gp); send(result.eflags);
    send(Word(result.floating_point->x87_control_word)); send(Word(result.x87_status));
    send(result.floating_point->mxcsr); send(result.xmm);
    page(stack,frame,false); page(data,objects,false);
    send(frame); send(objects);
    send(children); send(notices); send(count); send(attempted); send(width); send(events);
}
}
int main() try {
    Page scale, table, network;
    get(scale); get(table); get(network);
    while (std::cin.peek() != EOF) run(scale,table,network);
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
