// Standalone original-instruction comparison for the bare convex hull and
// sphere paths. Driven by tools/validate_native_frame_bare_hull_tu15.py.
#include "physics/runtime/native_tu15_frame_simplex_kernel.hpp"
#include "physics/runtime/native_tu15_simplex_owner_source.hpp"
#include "physics/runtime/native_tu15_contact_features_handoff_internal.hpp"
#include <iostream>
#include <stdexcept>

namespace {
using namespace halo2;
namespace solver = native_frame_simplex;
using Word = solver::Word;
using Services = solver::Services;
using Access = SourceRuntimeMemory::Access;
using Page = std::array<std::byte,4096>;
using Tables = std::array<std::byte,8192>;
enum class Control : Word { direct, alias, record, trace, guard, observer, after, missing, readonly, bounds, point };
struct Event {
    Word site, at, bytes;
    std::array<std::byte,16> before, written;
};
static_assert(sizeof(Event) == 44);
struct State : solver::State {
    using WorldState::WorldState;
    bool selected_observation_pcs = true;
    unsigned continuations{};
};
struct Required {
    Services *live;
    static bool matches(const Services::RequiredOwner &owner, const void *context) noexcept {
        const auto *p = owner.target<Required>();
        return p && p->live == context;
    }
    void operator()(SourcePhysicsContactMemory &, const SourcePhysicsContactRuntimeCall &,
                    SourcePhysicsWorldRuntimeAbi &, const SourcePhysicsContactRecordObserver &) const {
        throw std::logic_error("Unexpected external shape call");
    }
};
void require(bool value, const char *error) {
    if (!value) throw std::logic_error(error);
}
template<class T> void read_value(T &v) {
    std::cin.read(reinterpret_cast<char *>(&v),sizeof(v));
    require(bool(std::cin),"Truncated hull fixture");
}
template<class T> void write_value(const T &v) {
    std::cout.write(reinterpret_cast<const char *>(&v),sizeof(v));
    require(bool(std::cout),"Cannot write hull result");
}
void run(const Tables &tables, const std::array<std::byte,43> &routes) {
    constexpr Word stack = 0x600fe000, shape = 0x61000000;
    Control mode;
    Word entry, stop, gap, control, status, mxcsr;
    SourcePhysicsWorldRuntimeAbi input{};
    read_value(entry); read_value(mode); read_value(stop); read_value(gap);
    read_value(input.gp); read_value(input.eflags);
    read_value(control); read_value(status); read_value(mxcsr);
    read_value(input.xmm);
    input.floating_point = SourcePhysicsFactoryFloatingPoint{std::uint16_t(control), mxcsr};
    input.x87_status = status;
    Page frame, object;
    read_value(frame); read_value(object);

    SourceRuntimeMemory bank;
    auto mount = [&](Page &data, Word base) {
        if (gap >= base && gap - base < data.size() && mode != Control::bounds) {
            const auto i = gap - base;
            auto view = std::span(data);
            bank.mount(base, view.first(i), Access::ReadWrite, "before missing field");
            if (mode == Control::readonly)
                bank.mount(gap, view.subspan(i,4), Access::ReadOnly, "protected scratch");
            bank.mount(gap+4, view.subspan(i+4), Access::ReadWrite, "after missing field");
        } else bank.mount(base, data, Access::ReadWrite, "hull fixture");
    };
    mount(frame,stack);
    mount(object,shape);
    bank.mount(0x461000, tables, Access::ReadOnly, "TU1.5 shape vtables");
    bank.mount(0x307988, routes, Access::ReadOnly, "TU1.5 lane dispatch");
    Word pc = entry;
    bool tracing = mode == Control::trace;
    const std::array sites{0x38846eu,0x21f590u,0x33b595u};
    Services live;
    live.instruction = [&](Word at){
        pc = at;
        if (tracing && pc == stop) throw std::runtime_error("Trace interruption");
    };
    live.instruction_cursor = {&pc, &tracing, nullptr, sites, std::this_thread::get_id(),
                               &live.instruction.target_type(), true, true};
    live.required_owner = Required{&live};
    live.required_owner_policy = {&live.required_owner.target_type(), std::this_thread::get_id(),
                                  &live, Required::matches};
    live.reciprocal_sqrt = [](Word) -> Word { throw std::logic_error("Past feature boundary"); };
    SourcePhysicsContactRecordObserver observer;
    Word count{}, attempted{}, width{};
    std::array<Event,36> events{};
    if (mode == Control::record || mode == Control::after) {
        observer = [&](const SourcePhysicsContactRecordStore &store) {
            require(count < events.size() && store.before.size() == store.written.size() &&
                    store.written.size() <= 16 && pc == store.instruction, "Wrong store record");
            auto &event = events[count++];
            event.site = store.instruction;
            event.at = store.address;
            event.bytes = store.written.size();
            std::copy(store.before.begin(),store.before.end(),event.before.begin());
            std::copy(store.written.begin(),store.written.end(),event.written.begin());
            if (mode == Control::after && pc == stop) throw std::runtime_error("After store");
        };
    }
    auto watch = [&](Word at, std::size_t bytes) {
        if (pc == stop) {
            attempted = at;
            width = bytes;
            throw std::runtime_error("Before store");
        }
    };
    if (mode == Control::guard) source_runtime_register_write_guard(bank,&watch,watch);
    if (mode == Control::observer) source_runtime_register_write_observer(bank,&watch,watch);
    State s{bank, observer, live, SourcePhysicsContactImage::TitleUpdate15};
    physics_step_detail::FpScope environment(*input.floating_point);
    s.load(input);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    solver::Activity activity{};
    solver::Owner owner{bank, serial, &live, pc, stack, stack+4096,
        [](const void *, Word, std::size_t) noexcept { return true; }};
    NativeTu15ContactFeaturesHandoffPolicy policy{stack, stack+4096, true, &tracing,
        nullptr, live.instruction, &pc};
    if (mode == Control::bounds) policy.stack_first = gap + 4;
    if (mode == Control::record) policy.observers_read_only = false;
    solver::Features binding(bank, policy, &activity);
    const auto validate = [](const void *ctx, const solver::Owner &, const Services &table) noexcept {
        return ctx == &table && Required::matches(table.required_owner,ctx);
    };
    const auto stopped = [](solver::State &state) { ++static_cast<State &>(state).continuations; };
    bool failed = false;
    Word checked{};
    try {
        solver::Scope scope(owner, live, binding, activity, solver::Caller::pair, {&live,validate,stopped});
        if (entry == 0x2f8968) {
            struct Port {
                State &s;
                decltype(s.gp) gp;
                decltype(s.flags) flags;
                bool trace;
                Word *cursor;
            } port{s,s.gp,s.flags,false,&pc};
            require(solver::start_pair(port) && s.continuations == 1 && port.gp == s.gp &&
                    port.flags.bits() == s.flags.bits(),"Pair did not complete both feature calls");
        } else if (entry == 0x30e930) {
            native_simplex_source_owner_detail::NoInstructionHook silent;
            auto child = [&](State &state, Word target, Word at) {
                ++checked;
                require(physics_world_runtime_detail::handoff_native_contact_features(state,target,at),
                        "Unbound virtual call");
            };
            native_simplex_owner_retained_detail::Frame caller{s,child,silent};
            caller.initialize();
        } else {
            native_simplex_source_owner_detail::NoInstructionHook silent;
            const auto stage = entry == 0x30ee84 ? solver::Stage::first : solver::Stage::last_first;
            require(solver::run(s, silent, stage) == solver::Result::completed,
                    "Solver refused the bare hull");
        }
    } catch (const std::exception &) {
        if (!stop || stop != pc) {
            std::cerr << "control " << Word(mode) << " at " << std::hex << pc << " expected " << stop << '\n';
            throw;
        }
        failed = true;
    }
    if (mode == Control::guard) source_runtime_unregister_write_guard(bank,&watch);
    if (mode == Control::observer) source_runtime_unregister_write_observer(bank,&watch);
    require(failed == bool(stop), "Expected interruption was missed");
    require(checked == (mode == Control::direct ? 0u : stop >= 0x307900 ? 1u : 2u),
            "Wrong direct/checked transfer");
    require(!solver::Provider::current,"Leaked solver provider");
    const bool initializing = entry == 0x2f8968 || entry == 0x30e930;
    if (failed) require(activity.refusals == 1 && activity.completed+1 == checked, "Repeated failed call");
    else require(activity.completed == (initializing ? 2u : 0u) &&
            activity.soa_calls == unsigned(initializing) && activity.sphere_calls == unsigned(initializing) &&
            !activity.swept_calls && !activity.refusals,"Wrong shape feature route");
    const auto result = s.save();
    write_value(pc); write_value(Word(serial.load())); write_value(Word(result.x87_depth));
    write_value(result.gp); write_value(result.eflags);
    write_value(Word(result.floating_point->x87_control_word)); write_value(Word(result.x87_status));
    write_value(result.floating_point->mxcsr); write_value(result.xmm);
    const auto read = [&](Page &data, Word base) {
        if (gap >= base && gap - base < data.size() && mode != Control::bounds) {
            const auto i = gap - base;
            auto view = std::span(data);
            bank.read(base,view.first(i));
            if (mode == Control::readonly) bank.read(gap,view.subspan(i,4));
            bank.read(gap+4,view.subspan(i+4));
        } else bank.read(base,data);
    };
    read(frame,stack); read(object,shape);
    write_value(frame); write_value(object);
    write_value(count); write_value(attempted); write_value(width); write_value(events);
}
}
int main() try {
    Tables tables;
    std::array<std::byte,43> routes;
    read_value(tables); read_value(routes);
    while (std::cin.peek() != EOF) run(tables, routes);
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
