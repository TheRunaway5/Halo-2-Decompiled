// Driven by tools/validate_native_frame_phantom_channels_tu15.py. The caller
// below is the installed BE610 adapter. Its checked path enters the actual
// Scene functions extracted from the authenticated source by the driver.
#include "physics/runtime/native_tu15_frame_object_updates_scope.hpp"
#include "physics/runtime/native_tu15_object_subtree.hpp"
#include "rendering/models/native_tu15_model_light_source.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace halo2;
namespace updates = native_frame_object_updates;
namespace subtree = native_object_subtree_detail;
using WorldState = updates::State;
using Word = updates::Word;
using Services = updates::Services;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Access = SourceRuntimeMemory::Access;
using Page = std::array<std::byte,4096>;
constexpr Word stack = 0x600fe000, data = 0x61000000, globals = 0x474000;
enum class Mode : Word {
    direct, alias, record, guard, observer, after, missing, readonly, bounds, watched,
    serial, trace, nested, changed, shadow, verify, split, wrong_owner
};
void require(bool ok, const char *what) {
    if (!ok) throw std::logic_error(what);
}
template<class T> void get(T &v) {
    std::cin.read(reinterpret_cast<char *>(&v),sizeof(v));
    require(bool(std::cin),"Truncated channel fixture");
}
template<class T> void send(const T &v) {
    std::cout.write(reinterpret_cast<const char *>(&v),sizeof(v));
    require(bool(std::cout),"Truncated channel result");
}
namespace scene {
using namespace halo2::physics_world_runtime_detail;
using WorldState = updates::State;
Word selected(Word value, SourcePhysicsContactImage image) {
    require(image == SourcePhysicsContactImage::TitleUpdate15,"Wrong Scene image");
    return value;
}
#include "channels.inc"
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
        const bool angular = call.instruction == updates::angular_site;
        require((angular || call.instruction == updates::linear_site) && !call.tail &&
                call.target == (angular ? 0x1d8d80u : 0x1d8c80u),"Wrong Scene target");
        const auto &g = state.gp;
        require(g[0] == 0 && g[2] == g[5] && g[1] == g[4]+(angular ? 0x20u : 0x2cu) &&
                (angular || g[7] == 0) && (state.eflags & 0x8d5u) == 0x44u,"Wrong channel operands");
        ++*calls;
        physics_step_detail::FpScope fp(*state.floating_point);
        WorldState child{bank,o,*live,SourcePhysicsContactImage::TitleUpdate15};
        child.load(state);
        try {
            if (angular) scene::run_1d8d80(child);
            else scene::run_1d8c80(child);
        } catch (...) { state=child.save(); throw; }
        state=child.save();
    }
};
struct Event { Word site, address, before, after; };
static_assert(sizeof(Event)==16);

void run() {
    Word entry,stop,gap,trigger,pair,control,status,mxcsr;
    Mode mode;
    Abi input{};
    get(entry);get(mode);get(stop);get(gap);get(trigger);get(pair);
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
            if (mount) bank.mount(at+offset,span,access,"channel fixture");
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
    std::array<Event,8> events{};
    Services live;
    bool tracing=mode==Mode::trace;
    const std::array sites{0x38846eu,0x21f590u,0x33b595u};
    live.instruction=[&](Word site){pc=site;};
    live.instruction_cursor={&pc,&tracing,nullptr,sites,std::this_thread::get_id(),
                             &live.instruction.target_type(),true,true};
    live.required_owner=Required{&live,&children};
    live.required_owner_policy={&live.required_owner.target_type(),std::this_thread::get_id(),&live,Required::matches};
    SourcePhysicsContactRecordObserver observer;
    if (mode==Mode::record || mode==Mode::after)
        observer=[&](const SourcePhysicsContactRecordStore &item) {
            require(recorded<events.size() && item.before.size()==4 && item.written.size()==4,
                    "Unexpected channel store");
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
    updates::Owner owner{bank,serial,&mode,pc,mode==Mode::bounds ? input.gp[4] : stack,stack+4096,
        [](const void *p,Word,std::size_t width) noexcept {
            return *static_cast<const Mode *>(p)!=Mode::watched || width!=12;
        }};
    const auto valid = [](const void *p,const updates::Owner &permit,const Services &services) noexcept {
        return p==&services && Required::matches(services.required_owner,p) &&
               *static_cast<const Mode *>(permit.receipts)!=Mode::wrong_owner;
    };
    auto route=[](WorldState &s,Word target,Word site){s.required(site,target,false);};
    auto unused=[](auto &){throw std::logic_error("Unexpected cluster child");};
    native_object_tick_detail::Trace<WorldState> trace;
    auto *log=mode==Mode::verify ? &trace : nullptr;
    const auto *prior=updates::Provider::current;
    try {
        updates::Scope active(owner,live,&live,valid);
        Services other;
        std::optional<updates::Scope> nested;
        if (mode==Mode::nested) nested.emplace(owner,other,&other,valid);
        if (mode==Mode::changed) live.instruction=[&](Word site){pc=site;};
        if (mode==Mode::shadow) live.required_owner_policy.executor={};
        subtree::ClusterMoveBoundary caller{state,&pc,log,route,unused,unused,unused,unused,unused};
        caller.load();
        decltype(caller)::Kept kept{input.gp[6],0,input.gp[5],0};
        if (entry==0xbe70eu) {
            caller.move_phantom(kept);
            if (pair) {
                subtree::Memory<decltype(caller)> memory{caller};
                const auto flags=memory.load32(decltype(caller)::Access::second_flags,kept.record+4);
                if (!(flags&2u)) caller.move_second_phantom(kept);
            }
        } else {
            require(entry==0xbe727u && !pair,"Unexpected channel caller");
            caller.move_second_phantom(kept);
        }
        caller.publish(pc);
    } catch (const std::out_of_range &) {
        if (!stop || mode!=Mode::missing) throw;
        failed=1;
    } catch (const std::runtime_error &) {
        if (!stop || mode==Mode::missing) throw;
        failed=1;
    }
    if (mode==Mode::guard) source_runtime_unregister_write_guard(bank,&watch);
    if (mode==Mode::observer) source_runtime_unregister_write_observer(bank,&watch);
    require(prior==updates::Provider::current && bool(failed)==bool(stop),"Wrong channel scope or failure");
    const auto out=state.save();
    send(pc);send(Word(serial.load()));send(Word(out.x87_depth));send(out.gp);send(out.eflags);
    send(Word(out.floating_point->x87_control_word));send(Word(out.x87_status));send(out.floating_point->mxcsr);send(out.xmm);
    page(stack,frame,false);page(data,body,false);page(globals,constants,false);
    send(frame);send(body);send(constants);
    send(children);send(recorded);send(attempts);send(attempted);send(failed);send(events);
}
} // namespace

int main() try {
    while (std::cin.peek()!=EOF) run();
} catch (const std::exception &e) {
    std::cerr<<e.what()<<'\n';
    return 1;
}
