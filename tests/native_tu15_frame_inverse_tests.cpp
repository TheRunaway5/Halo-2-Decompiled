// Driven by tools/validate_native_frame_inverse_tu15.py. Execute the real
// 1DC270 and 1E1390 adapters with MapWorldSupport's checked 144090 body.
#include "physics/runtime/native_tu15_frame_inverse_scope.hpp"
#include "physics/runtime/native_tu15_node_chain.hpp"
#include "physics/runtime/native_tu15_component_transform.hpp"
#include "physics/runtime/native_tu15_affine_inverse.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace halo2;
namespace updates = native_frame_object_updates;
namespace inverse = native_frame_inverse;
using WorldState = updates::State;
using Word = updates::Word;
using Services = updates::Services;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Access = SourceRuntimeMemory::Access;
using Page = std::array<std::byte,4096>;
constexpr Word stack = 0x600fe000, data = 0x61000000, globals = 0x46a000;
enum class Mode : Word {
    direct, alias, record, guard, observer, after, missing, readonly, bounds, watched,
    serial, trace, nested, changed, shadow, verify, split, wrong_owner, placement, wrong_component, wrong_frame, short_lease, reset, unsealed, stale, short_frame
};
void require(bool ok, const char *what) {
    if (!ok) throw std::logic_error(what);
}
template<class T> void get(T &v) {
    std::cin.read(reinterpret_cast<char *>(&v),sizeof(v));
    require(bool(std::cin),"Truncated inverse fixture");
}
template<class T> void send(const T &v) {
    std::cout.write(reinterpret_cast<const char *>(&v),sizeof(v));
    require(bool(std::cout),"Truncated inverse result");
}
namespace mapped {
using namespace halo2::physics_world_runtime_detail;
using WorldState = updates::State;
Word selected(Word value, SourcePhysicsContactImage image) {
    require(image == SourcePhysicsContactImage::TitleUpdate15,"Wrong MapWorldSupport image");
    return value;
}
#include "inverses.inc"
}
struct Required {
    Services *live;
    Word *calls;
    static bool matches(const Services::RequiredOwner &owner, const void *context) noexcept {
        const auto *p = owner.target<Required>();
        return p && p->live == context;
    }
    void operator()(SourcePhysicsContactMemory &bank, const SourcePhysicsContactRuntimeCall &call,
                    Abi &state, const SourcePhysicsContactRecordObserver &o) const {
        require((call.instruction==inverse::target || call.instruction==inverse::node ||
                 call.instruction==inverse::component) && !call.tail && call.target==0x144090u,"Wrong call");
        const auto &g = state.gp;
        const auto offset=call.instruction==inverse::target?0x10u:call.instruction==inverse::node?0x44u:0x40u;
        require(g[0] == g[4]+4+offset,"Wrong output");
        if (call.instruction==inverse::component) require(g[1]==g[4]+0xe0,"Wrong component matrix");
        if (call.instruction==inverse::node) require(g[1]==g[7],"Wrong node");
        ++*calls;
        physics_step_detail::FpScope fp(*state.floating_point);
        WorldState child{bank,o,*live,SourcePhysicsContactImage::TitleUpdate15};
        child.load(state);
        try {
            mapped::run_144090(child);
        } catch (...) { state=child.save(); throw; }
        state=child.save();
    }
};
struct World {
    Word execution_depth=1;
    bool nested_caller_frame{};
    std::vector<Word> vehicle_input_resets;
    const Services *wanted;
    explicit World(const Services &s) : wanted(&s) {}
    static bool valid_frame_transfer(const void *p, const updates::Owner &permit, const Services &services) noexcept {
        const auto &w=*static_cast<const World *>(p);
        return w.wanted==&services && Required::matches(services.required_owner,&services) &&
               services.immutable_instruction_cursor.identifies(services) &&
               *static_cast<const Mode *>(permit.receipts)!=Mode::wrong_owner;
    }
};
struct Event { Word site, address, before, after; };
static_assert(sizeof(Event)==16);
#ifdef HALO2_INVERSE_TRACE
struct Monitor {
    const std::byte *frame;
    Event *events;
    Word *count;
};
thread_local Monitor *monitor{};
#endif

void run() {
    Word entry,stop,gap,trigger,reserved,control,status,mxcsr;
    Mode mode;
    Abi input{};
    get(entry);get(mode);get(stop);get(gap);get(trigger);get(reserved);
    get(input.gp);get(input.eflags);get(control);get(status);get(mxcsr);get(input.xmm);
    input.floating_point=SourcePhysicsFactoryFloatingPoint{std::uint16_t(control),mxcsr};
    input.x87_status=status;
    SourceRuntimeMemory bank;
    Page frame,body,constants;
    get(frame);get(body);get(constants);
    const auto page = [&](Word at, Page &bytes, bool mount) {
        const auto part = [&](Word offset, Word size, Access access) {
            if (!size) return;
            const auto span=std::span(bytes).subspan(offset,size);
            if (mount) bank.mount(at+offset,span,access,"inverse fixture");
            else bank.read(at+offset,span);
        };
        if (gap >= at && gap-at < bytes.size()) {
            const Word offset=gap-at;
            part(0,offset,Access::ReadWrite);
            if (mode==Mode::readonly) part(offset,1,Access::ReadOnly);
            if (mode==Mode::split) part(offset,1,Access::ReadWrite);
            part(offset+1,bytes.size()-offset-1,Access::ReadWrite);
        } else part(0,bytes.size(),Access::ReadWrite);
    };
    page(stack,frame,true);page(data,body,true);page(globals,constants,true);
    Word pc=entry,children{},recorded{},attempts{},attempted{},failed{};
    std::array<Event,15> events{};
    Services live;
    bool tracing=mode==Mode::trace;
    const std::array sites{0x38846eu,0x21f590u,0x33b595u};
    live.instruction=[&](Word site){pc=site;};
    live.instruction_cursor={&pc,&tracing,nullptr,sites,std::this_thread::get_id(),
                             &live.instruction.target_type(),true,true};
    live.required_owner=Required{&live,&children};
    live.required_owner_policy={&live.required_owner.target_type(),std::this_thread::get_id(),&live,Required::matches};
    if (mode!=Mode::unsealed) PhysicsLiveWorldTu15::seal(live);
    SourcePhysicsContactRecordObserver observer;
    if (mode==Mode::record || mode==Mode::after)
        observer=[&](const SourcePhysicsContactRecordStore &item) {
            require(recorded<events.size() && item.before.size()==4 && item.written.size()==4,
                    "Unexpected inverse store");
            auto &event=events[recorded++];
            event.site=item.instruction;
            event.address=item.address;
            std::memcpy(&event.before,item.before.data(),4);
            std::memcpy(&event.after,item.written.data(),4);
            if (item.instruction==stop) throw std::runtime_error("After store");
        };
    const auto watch = [&](Word at, std::size_t width) {
        require(width==4,"Changed register store width");
        if (++attempts==trigger) {
            attempted=at;
            throw std::runtime_error("Before store");
        }
    };
    if (mode==Mode::guard) source_runtime_register_write_guard(bank,&watch,watch);
    if (mode==Mode::observer) source_runtime_register_write_observer(bank,&watch,watch);
    physics_step_detail::FpScope fp(*input.floating_point);
    WorldState state{bank,observer,live,SourcePhysicsContactImage::TitleUpdate15};
    state.load(input);
    SourceRuntimeWriteSerial serial(bank,SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> extra;
    if (mode==Mode::serial) extra.emplace(bank);
    updates::Owner owner{bank,serial,&mode,pc,mode==Mode::bounds ? input.gp[4] : stack, mode==Mode::short_frame ? input.gp[4] : stack+4096,
        [](const void *p,Word,std::size_t width) noexcept {
            return *static_cast<const Mode *>(p)!=Mode::watched || width!=52;
        }};
    World world(live);
    if (mode==Mode::reset) world.vehicle_input_resets.push_back(0);
    if (mode==Mode::stale) world.nested_caller_frame=true;
    const std::array<const void*,2> inert{&mode,&world};
    struct Held {
        SourceRuntimeNativeWriteLease lease;
        Held(SourceRuntimeMemory &bank, const SourceRuntimeNativeWriteRange &range,
             SourceRuntimeWriteSerial &serial, const std::array<const void*,2> &inert)
            : lease(SourceRuntimeNativeWriteLease::for_call_boundary(bank,std::span(&range,1),serial,inert)) {}
    };
    std::optional<Held> held;
    std::optional<inverse::Placement> placement;
    if (mode==Mode::placement || mode==Mode::wrong_component || mode==Mode::wrong_frame ||
        mode==Mode::short_lease || mode==Mode::short_frame) {
        // WithinCall requires the same active policy holder. It checks
        // the actual window independently, even outside the outer range.
        const SourceRuntimeNativeWriteRange range{stack, mode==Mode::short_lease?0x800u:4096u};
        held.emplace(bank,range,serial,inert);
        if (held->lease) {
            placement.emplace(inverse::Placement{held->lease,&world,input.gp[4]+(mode==Mode::wrong_frame?0x140u:0x144u),
                                                 input.gp[7]+Word(mode==Mode::wrong_component)});
        } else {
            require(inverse::reference() && std::getenv("HALO2_REFERENCE_WRITE_DISPATCH"),"Absent placement lease");
        }
    }
    auto route=[](WorldState &s,Word target,Word site){s.required(site,target,false);};
    auto unused=[](auto &){throw std::logic_error("Unexpected chain child");};
    native_object_tick_detail::Trace<WorldState> trace;
    auto *log=mode==Mode::verify ? &trace : nullptr;
    const auto *prior=inverse::Provider::current;
    try {
        inverse::Scope<World> active(owner,live,world,placement);
        std::optional<inverse::Scope<World>> nested;
        if (mode==Mode::nested) nested.emplace(owner,live,world);
        if (mode==Mode::changed) live.instruction=[&](Word site){pc=site;};
        if (mode==Mode::shadow) live.required_owner_policy.executor={};
#ifdef HALO2_INVERSE_TRACE
        Monitor capture{nullptr,events.data(),&recorded};
        if (!inverse::reference() && (mode==Mode::direct || mode==Mode::placement || mode==Mode::short_lease)) {
            capture.frame=bank.try_write_extent(stack,4096).value().data();
            monitor=&capture;
        }
#endif
        if (entry==0x1dc357u) {
            using Component=native_object_motion_tail::transform::Component<0x1dc270u,WorldState,decltype(route)>;
            Component caller{state,&pc,log,route};
            caller.load();
            caller.inverse_body_frame();
            caller.publish(pc);
        } else {
            native_node_chain_detail::Chain caller{state,&pc,log,route,unused,unused,unused};
            caller.load();
            caller.depth=0xacu;
            decltype(caller)::Kept kept{};
            if (entry==0x1e13e9u) caller.copy_target(kept);
            else {
                require(entry==0x1e1403u,"Unexpected inverse caller");
                caller.copy_node(kept);
            }
            caller.publish(pc);
        }
    } catch (const std::out_of_range &) {
        if (!stop || mode!=Mode::missing) throw;
        failed=1;
    } catch (const std::runtime_error &) {
        if (!stop || mode==Mode::missing) throw;
        failed=1;
    }
#ifdef HALO2_INVERSE_TRACE
    monitor=nullptr;
#endif
    if (mode==Mode::guard) source_runtime_unregister_write_guard(bank,&watch);
    if (mode==Mode::observer) source_runtime_unregister_write_observer(bank,&watch);
    require(prior==inverse::Provider::current && bool(failed)==bool(stop),"Wrong inverse scope or failure");
    const auto out=state.save();
    send(pc);send(Word(serial.load()));send(Word(out.x87_depth));send(out.gp);send(out.eflags);
    send(Word(out.floating_point->x87_control_word));send(Word(out.x87_status));send(out.floating_point->mxcsr);send(out.xmm);
    page(stack,frame,false);page(data,body,false);page(globals,constants,false);
    send(frame);send(body);send(constants);
    send(children);send(recorded);send(attempts);send(attempted);send(failed);send(events);
}
} // namespace

#ifdef HALO2_INVERSE_TRACE
extern "C" void *__real_memmove(void *,const void *,std::size_t) noexcept;
extern "C" void *__wrap_memmove(void *dest,const void *src,std::size_t bytes) noexcept {
    Event *item{};
    if (monitor) {
        const auto offset=reinterpret_cast<std::uintptr_t>(dest)-reinterpret_cast<std::uintptr_t>(monitor->frame);
        if (offset<4096) {
            if (bytes!=4 || offset+bytes>4096 || *monitor->count>=15) std::terminate();
            item=&monitor->events[(*monitor->count)++];
            item->address=stack+Word(offset);
            std::memcpy(&item->before,dest,bytes);
        }
    }
    auto *value=__real_memmove(dest,src,bytes);
    if (item) std::memcpy(&item->after,dest,bytes);
    return value;
}
#endif

int main() try {
    while (std::cin.peek()!=EOF) run();
} catch (const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
