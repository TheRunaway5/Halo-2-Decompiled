#include "native_tu15_particle_curve_fixture.hpp"
#include "rendering/effects/native_tu15_particle_swarm_step_flocking.hpp"
#include "core/native_tu15_authored_function_bridge.hpp"
#include "core/native_tu15_authored_cubic.hpp"
#include "core/native_tu15_authored_linear_ramp.hpp"
#include <iostream>
#include <optional>
#include <random>
#include <tuple>

namespace {
using namespace halo2;
namespace sample = native_particle_curve;
namespace parent = native_particle_property_detail;
namespace child = native_authored_function_detail;
using sample::State;
using sample::Word;
using particle_curve_fixture::Required;
using sample::Target;
using Abi = SourcePhysicsWorldRuntimeAbi;

enum class Variant { regular, alias, tracked, watch, service, rebound, foreign, fault, missing, full, late_fault, power,
                     child_fault };
constexpr Word stack = 0x6010000, data = 0x4620000, def = data + 0x100, properties = data + 0x80;
constexpr Word table = sample::function::jump_table, one = sample::function::one_address;
constexpr std::array modes{Target::first_parameter, Target::second_parameter, Target::zero,
                           Target::cubic, Target::linear, Target::ramp};
constexpr std::array numbers{0x80000000u, 0u, 0x7fc00001u, 0xff854321u, 1u, 0x80000001u,
    0x3f800000u, 0x7f800000u, 0xff800000u, 0xbef00000u, 0x40300000u, 0x3e800000u};

struct Output {
    Abi cpu{};
    std::array<std::byte,128> frame{};
    Word pc{}, calls{}, observed{};
    bool flocked{};
    std::uint64_t writes{};
    std::string error;
};

Output run(Word i, Variant variant, bool fast, bool flock = false) {
    std::mt19937 random(i + 0x250004u);
    SourceRuntimeMemory memory;
    Output result;
    constexpr auto rw = SourceRuntimeMemory::Access::ReadWrite;
    memory.mount(stack, std::vector<std::byte>(8192, std::byte{0x93}), rw, "curve stack");
    memory.mount(data, std::vector<std::byte>(4096), rw, "property");
    memory.mount(table & ~4095u, std::vector<std::byte>(4096), rw, "authored table");
    memory.mount(one & ~4095u, std::vector<std::byte>(4096), rw, "authored one");
    const Word top = stack + 4096 + (i % 20) * 4;
    const auto put = [&](Word address, Word value) {
        memory.write(address, std::as_bytes(std::span(&value, 1)));
    };
    const Word inputs = variant == Variant::alias ? top - 16 : data + 0x200;
    const Word kind = variant == Variant::power ? 10u : i % 15 == 10 ? 7 : i % 15;
    put(top, 0x2c2bd2);
    put(properties, 0x0001ffff);
    put(properties + 4, variant == Variant::late_fault ? (i % 2 ? 0x7fff0002u : 0x7fff0001u) :
        std::array{0xffff0000u, 0x00020001u, 0xfffe0002u, 0x00020002u, 0x00020003u}[i % 5]);
    put(properties + 8, variant == Variant::missing ? 16u : i % 23 == 4 ? 0u : i % 23 == 5 ? 0x80000000u : 16u);
    put(properties + 12, variant == Variant::missing ? 0x30000u : i % 23 == 6 ? 0u : def);
    // Each authored target needs both its base-only and blended form.
    put(def, kind | ((i / modes.size()) % 2) * 0x100 | ((i / 5) % 2) * 0x1000);
    put(def + 4, numbers[(i + 3) % numbers.size()]);
    put(def + 8, numbers[(i + 7) % numbers.size()]);
    put(inputs - 4, i % 3 ? numbers[(i / 3) % numbers.size()] : Word(random()));
    put(inputs + 4, i % 2 ? numbers[(i / 7) % numbers.size()] : Word(random()));
    put(inputs + 8, 0x3f000000u);
    put(one, i % 13 ? 0x3f800000u : 0x7f8000a5u);
    put(table + kind * 4, Word(variant == Variant::power ? Target::cubic : modes[i % modes.size()]));
    for (Word offset = 0x24; offset <= 0xb0; offset += 4)
        put(def + offset, i % 3 ? Word(random()) : numbers[(i + offset / 4) % numbers.size()]);
    particle_curve_fixture::Environment env(result.pc);
    auto &services = env.services;
    if (variant == Variant::foreign) services.required_owner_policy.executor = {};
    SourcePhysicsContactRecordObserver observe;
    State s(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
    if (variant == Variant::service || variant == Variant::child_fault) env.sites[0] = 0x13de7e;
    if (variant == Variant::rebound) services.required_owner = Required{nullptr};
    Abi start{};
    start.gp = {1, 2, 3, inputs, top, Word(random()), properties, Word(random())};
    for (auto &v : start.xmm) for (auto &lane : v) lane = Word(random());
    start.eflags = Word(random()) & 0xcd5u;
    start.x87_depth = variant == Variant::full ? 8 : i % 8;
    for (unsigned n = 0; n < start.x87_depth; ++n) start.x87[n] = n + 0.0625L;
    start.x87_status = std::uint16_t(random() & 0x7f3fu);
    start.floating_point = SourcePhysicsFactoryFloatingPoint{
        std::uint16_t(0x037fu | (i % 4) << 10), 0x1f80u | ((i / 7) % 4) << 13 | (i % 2 ? 0x8040u : 0u)};
    s.load(start);
    auto record = [&](Word, std::size_t) {
        if (++result.observed == (i % 10 + 1) && variant == Variant::fault)
            throw std::runtime_error("interrupted curve");
    };
    if (variant == Variant::tracked) source_runtime_register_write_observer(memory, &record, record);
    if (variant == Variant::fault) source_runtime_register_write_guard(memory, &record, record);
    SourceRuntimeWriteSerial serial(memory, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    const sample::Owner owner{memory, serial, &variant, result.pc, stack, stack + 8192,
        [](const void *key, Word, std::size_t) noexcept { return *static_cast<const Variant *>(key) != Variant::watch; }};
    std::optional<sample::Scope> scope;
    if (fast) scope.emplace(owner, services);
    auto dispatch = [&](State &caller, Word entry, Word site) {
        if (entry != 0x13de70 || site != 0x250004) throw std::runtime_error("Unexpected curve target");
        ++result.calls;
        if (variant == Variant::child_fault) {
            result.pc = 0x13de7e;
            caller.gp[0] = 0x12345678;
            caller.gp[4] -= 16;
            caller.gp[7] = 0x04801555;
            caller.flags.logic(0x80000000u, 4);
            throw std::runtime_error("interrupted child");
        }
        State nested(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
        nested.load(caller.save());
        auto resolve = [](Word t, SourcePhysicsContactImage) { return t; };
        Word continuation{};
        child::Adapter<State, decltype(resolve)> adapter(nested, &result.pc, nullptr, resolve, continuation);
        adapter.load();
        try {
            adapter.run();
            if (continuation == Word(Target::linear) || continuation == Word(Target::ramp)) {
                using namespace native_authored_linear_ramp;
                Adapter<State> step(nested, &result.pc, nullptr, static_cast<Kind>(continuation));
                step.load();
                step.run();
                child::Clamp<State> clamp(nested, &result.pc, nullptr);
                clamp.load();
                clamp.run();
                continuation = 0;
            } else if (continuation == Word(Target::cubic)) {
                using namespace native_authored_cubic;
                Continuation next{};
                auto part = [&](Entry entry) {
                    Adapter<State> step(nested, &result.pc, nullptr, entry, &next);
                    step.load();
                    step.run();
                };
                part(Entry::input);
                if (next != Continuation::polynomial) throw std::runtime_error("needs power owner");
                part(Entry::base);
                if (next == Continuation::blend) part(Entry::blend);
                child::Clamp<State> clamp(nested, &result.pc, nullptr);
                clamp.load();
                clamp.run();
                continuation = 0;
            }
        }
        catch (...) { caller.load(nested.save()); throw; }
        if (continuation) throw std::runtime_error("Unexpected continuation");
        caller.load(nested.save());
    };
    try {
        auto property = [&](State &active, Word target, Word) {
            if (target != 0x24ffe0u) throw std::runtime_error("Unexpected property target");
            parent::Adapter<State, decltype(dispatch)> adapter(active, &result.pc, nullptr, dispatch);
            adapter.load();
            adapter.run();
        };
        if (flock) {
            constexpr Word next[]{0x2c397d, 0x2c3992, 0x2c39a7, 0x2c39d2, 0x2c39e4,
                                  0x2c3a03, 0x2c3a25, 0x2c3a33, 0x2c3b19};
            const auto resume = next[i % std::size(next)];
            bool routed = false;
            auto route = [&](State &active, Word target, Word site) {
                routed = true;
                if (site != resume - 5) throw std::runtime_error("Wrong flock call site");
                property(active, target, site);
            };
            auto unused = [](State &) { std::abort(); };
            native_particle_swarm_step_flocking_detail::Adapter adapter(
                s, &result.pc, static_cast<native_object_tick_detail::Trace<State> *>(nullptr),
                route, unused, unused, unused, unused);
            adapter.load();
            adapter.gp[4] += 4;
            // The flock adapter has changed its locals since the previous
            // boundary. Reading EBP from WorldState would save the wrong word.
            adapter.gp[5] ^= 0x0a0b0c0du;
            adapter.call_24ffe0(resume - 5, resume, 0x24ffe0u);
            result.flocked = !routed;
        } else property(s, 0x24ffe0u, 0);
    } catch (const std::exception &e) { result.error = e.what(); }
    result.cpu = s.save();
    result.writes = serial.load();
    if (variant == Variant::tracked) source_runtime_unregister_write_observer(memory, &record);
    if (variant == Variant::fault) source_runtime_unregister_write_guard(memory, &record);
    memory.read(top - 96, result.frame);
    return result;
}

bool matches(const Output &x, const Output &y) {
    const auto &a = x.cpu, &b = y.cpu;
    if (x.frame != y.frame || x.pc != y.pc || x.writes != y.writes ||
        x.observed != y.observed || x.error != y.error ||
        a.gp != b.gp || a.xmm != b.xmm || a.eflags != b.eflags ||
        a.x87_depth != b.x87_depth || a.x87_status != b.x87_status ||
        a.floating_point->mxcsr != b.floating_point->mxcsr ||
        a.floating_point->x87_control_word != b.floating_point->x87_control_word) return false;
    for (unsigned j = 0; j < a.x87_depth; ++j)
        if (std::memcmp(&a.x87[j], &b.x87[j], 10)) return false;
    return true;
}
} // namespace

int main() try {
    unsigned total{}, direct{}, refusals{}, faults{}, linked{}, routed{};
    for (auto v : {Variant::regular, Variant::alias, Variant::tracked, Variant::watch, Variant::service,
                  Variant::rebound, Variant::foreign, Variant::fault, Variant::missing, Variant::full,
                  Variant::late_fault, Variant::power, Variant::child_fault}) {
        for (Word i = 0; i < (v == Variant::regular ? 8192u : 128u); ++i) {
            const auto serial = run(i, v, false);
            const auto fast = run(i, v, true);
            const auto baseline = run(i, v, false, true);
            const auto flock = run(i, v, true, true);
            if (flock.flocked) ++linked;
            else ++routed;
            if (!matches(baseline, flock) || baseline.flocked ||
                (flock.flocked && (flock.calls || !flock.error.empty() ||
                    (v != Variant::regular && v != Variant::power))) ||
                (v == Variant::regular && i % 23 != 6 && !flock.flocked)) {
                std::cerr << "Flock mismatch " << int(v) << '/' << i << " linked " << flock.flocked
                          << " calls " << baseline.calls << '/' << flock.calls << " writes "
                          << baseline.writes << '/' << flock.writes << " pc " << std::hex << baseline.pc
                          << '/' << flock.pc << " error " << baseline.error << '/' << flock.error << '\n';
                return 1;
            }
            ++total;
            // Check the original faulting instruction's visible state. Both
            // dispatch modes share the parent and can agree on a bad prefix.
            const auto &gp = fast.cpu.gp;
            const auto top = stack + 4096 + (i % 20) * 4;
            if (v == Variant::fault && !i &&
                (fast.error.empty() || fast.pc != 0x24ffed || gp[1] != 0xffffffffu || gp[4] != top - 8))
                throw std::runtime_error("Upper FSTP lost the allocated frame");
            if (v == Variant::fault && i == 5 &&
                (fast.error.empty() || fast.pc != 0x250004 || gp[4] != top - 24))
                throw std::runtime_error("CALL lost the interrupted push");
            if (v == Variant::regular && i % 23 == 6 &&
                (fast.error.empty() || fast.pc != 0x25000c || gp[7] || gp[4] != top - 12))
                throw std::runtime_error("Missing definition did not publish EDI");
            if (v == Variant::late_fault && i % 23 != 6 &&
                (fast.error.empty() || fast.pc != (i % 2 ? 0x250060u : 0x250073u) ||
                 (gp[0] & 0xffffu) != 0x7fffu || gp[1] != (i % 2 ? 0x7fffu : 0u) ||
                 (!(i % 2) && gp[2] != 0x7fffu) || gp[4] != top - 8 || (fast.cpu.eflags & 0x8d5u) != 0x44u))
                throw std::runtime_error("Modifier did not preserve the restored frame and DEC flags");
            if (v == Variant::child_fault &&
                (fast.error != "interrupted child" || fast.pc != 0x13de7e || gp[0] != 0x12345678 ||
                 gp[4] != top - 40 || gp[7] != 0x04801555 || (fast.cpu.eflags & 0x8c5u) != 0x84u))
                throw std::runtime_error("Child fault state was overwritten by its parent");
            const bool eligible = (v == Variant::regular || v == Variant::late_fault ||
                (v == Variant::power && (i % 23 == 4 || i % 23 == 5 || i % 23 == 6)));
            if (!matches(serial, fast) || (eligible && fast.calls) ||
                (!eligible && serial.calls != fast.calls) || (v == Variant::regular && i % 23 != 6 && !fast.error.empty())) {
                std::cerr << "case " << int(v) << " sample " << i << " calls " << serial.calls << '/' << fast.calls
                          << " writes " << serial.writes << '/' << fast.writes << " pc " << std::hex << serial.pc
                          << '/' << fast.pc << " fp " << serial.cpu.x87_status << '/' << fast.cpu.x87_status
                          << " error " << serial.error << '/' << fast.error << '\n';
                return 1;
            }
            if (eligible) ++direct;
            else ++refusals;
            faults += !fast.error.empty();
        }
    }
    if (!direct || !refusals || !faults || !linked || !routed) return 1;
    std::cout << "PASS " << linked << " flock properties linked, " << routed << " routed\n";
    std::cout << "PASS " << total << " particle curve pairs, " << direct << " direct, "
              << refusals << " refused, " << faults << " faults\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
