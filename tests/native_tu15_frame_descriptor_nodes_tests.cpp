#include "physics/runtime/native_tu15_frame_descriptor_nodes_kernel.hpp"
#include "physics/runtime/native_tu15_node_descriptor_lookup.hpp"
#include "physics/runtime/native_tu15_node_resource.hpp"
#include "gameplay/units/native_tu15_animation_clamp.hpp"
#include "gameplay/animation/native_tu15_event_window.hpp"
#include "gameplay/animation/native_tu15_channel_advance.hpp"
#include "gameplay/animation/native_tu15_channel_seek.hpp"
#include "gameplay/animation/native_tu15_animation_step.hpp"
#include "gameplay/units/native_tu15_animation_fraction.hpp"
#include "gameplay/units/native_tu15_animation_record.hpp"
#include "physics/runtime/native_tu15_object_animation_delivery_abi.hpp"
#include "gameplay/weapons/native_tu15_weapon_body_animation_channels.hpp"
#include "gameplay/units/native_tu15_animation_mask.hpp"
#include <iostream>
#include <random>

namespace {
using namespace halo2;
using namespace native_frame_descriptor_nodes;
using Snapshot = native_object_tick_detail::Registers<State>;
void require(bool condition, const char *reason) { if (!condition) throw std::logic_error(reason); }

namespace original {
using namespace physics_world_runtime_detail;
void run_126200(WorldState &) { throw std::runtime_error("Resource callback"); }
void run_1d3660(WorldState &) { throw std::logic_error("Unexpected variant"); }
void run_b8780(WorldState &) { throw std::logic_error("Unexpected replacement"); }
void dispatch(WorldState &, Word, Word, bool) { throw std::logic_error("Unexpected callback"); }
#include "descriptor_nodes_reference.inc"
}

void descriptor(State &s) {
    auto route = [](State &state, Word target, Word, bool) {
        require(target == 0x1e5c80, "Wrong descriptor owner");
        auto resource = [](State &v, Word destination, Word) {
            if (destination == 0x1e3270) return original::run_1e3270(v);
            if (destination == 0x126200) return original::run_126200(v);
            require(destination == 0x1e5af0, "Wrong lifecycle owner");
            if (!native_node_resource_detail::bridge(v, original::run_126200)) original::run_1e5af0(v);
        };
        if (!native_node_resource_lifecycle_detail::bridge(state, resource)) original::run_1e5c80(state);
    };
    if (!native_node_descriptor_lookup_detail::bridge(s, route)) original::run_1e3150(s);
}
void window(State &s) {
    require(native_event_window_detail::bridge(s, original::run_1cec60, descriptor), "Event window declined");
}
void clamp(State &s) {
    require(native_animation_clamp_detail::bridge(s, original::run_1ce810, descriptor, window), "Clamp declined");
}
void advance(State &s) {
    require(native_channel_advance_detail::bridge(s, original::run_1ce950, original::run_1cee60, descriptor,
            original::run_1cf700, original::run_1d3660, original::run_b8780, clamp), "Advance declined");
}

constexpr Word stack = 0x600ee000, arena = 0x12000000, channel = arena + 0x100;
struct Counted : SourcePhysicsContactMemory {
    SourceRuntimeMemory &bank;
    mutable unsigned reads{}, writes{};
    explicit Counted(SourceRuntimeMemory &memory) : bank(memory) {}
    void read(Word at, std::span<std::byte> bytes) const override {
        reads += at >= stack - 256 && at < stack + 64;
        bank.read(at, bytes);
    }
    void write(Word at, native_frame_inputs::Bytes bytes) override {
        writes += at >= stack - 256 && at < stack + 64;
        bank.write(at, bytes);
    }
};

enum class Path { argument, entry, event, placement, playback, seek, fraction, record, mask,
                  selection, delivery, step, weapon };
enum class Test {
    regular, table_alias, flag_alias, resource_alias, global_alias, foreign, enabled, successor, cycle,
    missing, read_only, reserved, guard, observe, trace, second_trace, cursor, service, swapped, visitor,
    receipt, small_stack, misaligned, other_thread, other_image, mmx, serial, other_bank, verifier
};
struct Result {
    Snapshot regs;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<SourcePhysicsContactRecordStore> observed;
    std::string error;
    Word cursor;
    std::uint64_t writes;
    unsigned reads, stores;
};

Result run(Word seed, bool direct, Path path, Test test = Test::regular) {
    std::mt19937 rng(seed);
    const bool ordinary = test == Test::regular;
    const bool entering = path == Path::entry;
    const bool caller = path >= Path::event;
    const Word sp = (test == Test::global_alias ? 0x51df2c : stack) + (test == Test::misaligned);
    const Word frame = sp - (entering ? 0 : 8);
    const auto index = ordinary && !caller ? std::array{0, 1, 2, 0x7fff, -2, -32768, -1}[seed % 7] : 1;
    const Word handle = (Word(index) << 16) | (test == Test::foreign ? 0 : 0xffff);
    const Word graph = test == Test::table_alias ? frame - 4 - 0x30 : arena + 0x300;
    const Word root = test == Test::flag_alias ? frame - 8 - 0x16 :
                      test == Test::missing ? 0x31010000 : arena + 0x800 + seed % 4;
    const Word table = root - Word(index) * 108;
    const Word resources = test == Test::resource_alias ? frame - 4 - 16 : arena + 0xd00 + seed % 3;
    constexpr std::array returns{0x1ce839u, 0x1cec91u, 0x1ce995u, 0x1e5908u, 0x1d5176u, 0x1d5387u,
                                 0x1cf1c3u, 0x10323eu, 0x116633u, 0x1ce7d6u, 0x10f415u};
    const Word resume = returns[seed % returns.size()];
    SourceRuntimeMemory bank;
    const auto mount = [&](Word at, Word size, bool readonly = false) {
        bank.mount(at, std::vector<std::byte>(size), readonly ? SourceRuntimeMemory::Access::ReadOnly :
                   SourceRuntimeMemory::Access::ReadWrite, "node fixtures");
    };
    const auto put = [&](Word at, Word value, unsigned size = 4) {
        bank.write(at, std::as_bytes(std::span(&value, 1)).first(size));
    };
    mount(arena, 4096);
    mount(0x51df00, 128);
    if (test == Test::reserved) bank.reserve(stack - 4096, 4096, 4096, "Uncommitted stack");
    else mount(stack - 256, 512, test == Test::read_only);
    if (caller) {
        mount(0x46a000, 1024);
        mount(0x4f0414, 4);
        put(0x4f0414, arena);
        put(arena + 8, graph);
        put(channel + 4, handle);
        put(channel + 0x12, seed % 2, 1);
        put(channel + 0x18, 0x3f000000);
        put(channel + 0x1c, 0x3f800000);
        put(0x51df54, arena + 0x200);
        put(arena + 0x204, 0x3d088889);
        put(0x46a0d0, 0x3f800000);
        put(0x46a0ec, 0x3a83126f);
        put(0x46a20c, 0x41f00000);
        put(sp + 4, path == Path::placement ? 0x3fc00000 : channel);
        put(sp + 8, 0x3fc00000);
    }
    if (entering) { put(sp, resume); put(sp + 4, handle); }
    if (test == Test::foreign) {
        mount(0x4f0414, 4);
        put(0x4f0414, arena); put(arena + 8, graph);
        put(graph + 0x4c, 1); put(graph + 0x50, channel); put(channel + 4, 0);
    }
    const bool zero = ordinary && !caller && seed % 23 == 3;
    put(graph + 0x30, zero ? 0u - Word(index) * 108 : table);
    put(0x51df20, ordinary && seed % 13 == 4 ? 0 : ordinary && seed % 11 == 3 ? 1 : 0x101, 2);
    put(graph + 0xb0, resources);
    if (test != Test::missing) {
        put(root + 0x14, 36, 2);
        put(root + 0x16, test == Test::enabled || test == Test::resource_alias || (ordinary && seed % 3 == 1) ? 16 : 0, 1);
        put(root + 0x24, 0);
        put(resources + 16, test == Test::enabled, 1);
        const auto link = [&](Word at, int head, int next) {
            put(at + 0x30, Word(head), 2); put(at + 0x32, Word(next), 2);
        };
        link(root, -1, -1);
        if (test == Test::cycle) link(root, -1, index);
        if ((ordinary && index == 1) || test == Test::successor) {
            link(root, seed % 2 ? 2 : -1, 3);
            link(root + 108, -1, 3);
            link(root + 216, -1, seed % 4 ? 4 : -1);
            link(root + 324, -1, -1);
            put(root + 216 + 0x16, 16, 1);
            put(root + 216 + 0x24, 1);
            put(resources + 36, test == Test::successor, 1);
        }
    }

    Word cursor{}, interruptions{};
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](Word pc) { cursor = pc; };
    const std::array sites{test == Test::service ? 0x1e5c9au : 0x38846eu, 0x21f590u, 0x33b595u};
    bool trace = test == Test::trace, second = test == Test::second_trace;
    services.instruction_cursor = {&cursor, &trace, &second, sites, std::this_thread::get_id(),
                                   &services.instruction.target_type(), true, true};
    SourcePhysicsContactRecordObserver observer;
    std::vector<SourcePhysicsContactRecordStore> events;
    if (test == Test::visitor) observer = [&](const auto &event) { events.push_back(event); };
    Counted counted(bank);
    State s(direct ? static_cast<SourcePhysicsContactMemory &>(bank) : counted, observer, services,
            test == Test::other_image ? SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &value : abi.gp) value = rng();
    abi.eflags = (rng() & 0x8d5u) | 2;
    abi.gp[0] = channel; abi.gp[2] = graph; abi.gp[4] = sp; abi.gp[6] = channel;
    if (test == Test::table_alias) abi.gp[3] = table;
    if (test == Test::flag_alias) abi.gp[6] = 0;
    if (test == Test::global_alias) abi.gp[3] = 0x101;
    s.load(abi);
    for (auto &value : s.xmm) value = _mm_castsi128_ps(_mm_set1_epi32(int(rng())));
    if (test == Test::mmx) s.active_mmx.emplace();
    if (test == Test::swapped) services.instruction = [&](Word pc) { cursor = pc; };
    auto stop = [&](Word, std::size_t) {
        if (++interruptions == 1 + seed % 9) throw std::runtime_error("Interrupted store");
    };
    if (test == Test::guard) source_runtime_register_write_guard(bank, &stop, stop);
    if (test == Test::observe) source_runtime_register_write_observer(bank, &stop, stop);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watch;
    if (test == Test::serial) watch.emplace(bank);
    Word other_pc{};
    SourceRuntimeMemory spare;
    const Owner owner{test == Test::other_bank ? spare : bank, serial, &test,
        test == Test::cursor ? other_pc : cursor, sp - (test == Test::small_stack ? 4 : 256), sp + 64,
        [](const void *kind, Word, std::size_t) noexcept { return *static_cast<const Test *>(kind) != Test::receipt; }};
    // Exercise each adapter twice with identical local and saved registers.
    // The control must push the exact argument and return PC, enter the
    // original descriptor and then reload the parent.
    const auto adapter = [&] {
        auto route = [](State &v, Word target, Word, bool = false) {
            require(target == 0x1e3150, "Unexpected child");
            original::run_1e3150(v);
        };
        auto entry = [](State &v) { original::run_1e3150(v); };
        if (path == Path::seek) {
            native_channel_seek_detail::Adapter<State, decltype(route)> port(s, &cursor, nullptr, route);
            native_channel_seek_detail::Kept kept{channel};
            port.load();
            port.record(graph, handle, kept);
            require(!port.depth && kept.channel == channel, "Channel seek frame");
            port.publish(cursor);
        } else if (path == Path::step) {
            native_object_tick_detail::Trace<State> *trace = nullptr;
            native_animation_step_detail::Adapter port(s, &cursor, trace, entry, entry, entry, entry, entry);
            native_animation_step_detail::Kept kept{};
            port.load();
            port.record_of(seed % 3, graph, handle, kept);
            require(!port.depth, "Animation step frame");
            port.publish(cursor);
        } else if (path == Path::fraction) {
            native_animation_fraction_detail::Adapter<State, decltype(route)> port(s, &cursor, nullptr, route);
            port.load();
            port.lookup_animation(graph, handle);
            port.publish(cursor);
        } else if (path == Path::record) {
            using Port = native_animation_record_detail::AnimationRecord<State, decltype(entry), decltype(entry)>;
            Port port(s, &cursor, nullptr, entry, entry);
            Port::Kept kept{graph, handle, 0, 0};
            port.load();
            port.entry(kept);
            require(port.depth == 12 && kept.entry == port.gp[0], "Record frame");
            port.publish(cursor);
        } else if (path == Path::mask) {
            using Port = native_animation_mask_detail::AnimationMask<State, decltype(entry)>;
            Port port(s, &cursor, nullptr, entry);
            Port::Kept kept{};
            port.load();
            port.entry(kept, graph, handle, seed % 2);
            port.publish(cursor);
        } else if (path == Path::selection) {
            s.gp[1] = channel;
            native_object_animation_detail::selection_private(s, route);
        } else if (path == Path::delivery) {
            using namespace native_object_animation_detail;
            Access<State> memory{s, Mode::delivery};
            Services<State, decltype(route)> services{s, route, memory};
            Data data{};
            data.manager = channel;
            data.graph_tag = 0;
            native_tu15_resolve_object_animation(memory, data, services, false);
        } else {
            native_tu15_weapon_body_animation_channels::channel_transition_allowed(s, entry);
        }
    };
    const auto original_call = [&] {
        if (path >= Path::seek) return adapter();
        if (path == Path::event) return original::run_1cec60(s);
        if (path == Path::placement) return original::run_1ce810(s);
        if (path == Path::playback) return original::run_1ce950(s);
        if (!entering) { s.push(resume - 6, handle); s.push(resume - 5, resume); }
        original::run_1e3150(s);
    };
    const auto typed_call = [&] {
        Scope scope(owner);
        if (path >= Path::seek) return adapter();
        if (path == Path::event) return window(s);
        if (path == Path::placement) return clamp(s);
        if (path == Path::playback) return advance(s);
        if (entering) return descriptor(s);
        bool accepted = false;
        const auto before = Snapshot::capture(s);
        const auto image = bank.checkpoint();
        const auto try_query = [&] {
            native_object_tick_detail::Trace<State> log;
            native_object_tick_detail::boundary::Port<State> port(s, &cursor, test == Test::verifier ? &log : nullptr, {});
            port.load();
            accepted = lookup(port, graph, handle, resume);
            if (accepted) port.publish(cursor);
        };
        if (test == Test::other_thread) std::thread(try_query).join(); else try_query();
        require(accepted == ordinary, "Wrong descriptor admission");
        if (!accepted) {
            require(!serial.load() && !cursor && !interruptions && !other_pc && events.empty() &&
                    before.same(Snapshot::capture(s)) && image == bank.checkpoint(), "Changed state on refusal");
            if (test == Test::cycle) return;
            s.push(resume - 6, handle); s.push(resume - 5, resume);
            descriptor(s);
        }
    };
    std::string error;
    try {
        if (direct) typed_call();
        else if (test != Test::cycle) original_call();
    } catch (const std::out_of_range &failure) {
        if (ordinary) throw;
        error = failure.what();
    } catch (const std::runtime_error &failure) {
        if (ordinary) throw;
        error = failure.what();
    }
    if (test == Test::guard) source_runtime_unregister_write_guard(bank, &stop);
    if (test == Test::observe) source_runtime_unregister_write_observer(bank, &stop);
    require(!Provider::current, "Descriptor provider escaped");
    return {Snapshot::capture(s), bank.checkpoint(), events, error, cursor, serial.load(), counted.reads, counted.writes};
}
} // namespace

int main() {
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    unsigned comparisons = 0, refusals = 0, reads = 0, writes = 0, full = 0;
    const auto compare = [&](Word seed, Path path, Test test = Test::regular) {
        const auto expected = run(seed, false, path, test);
        const auto typed = metrics()->typed, entered = metrics()->entered;
        const auto actual = run(seed, true, path, test);
        if (!expected.regs.same(actual.regs) || expected.writes != actual.writes ||
            expected.memory != actual.memory || expected.cursor != actual.cursor ||
            expected.observed != actual.observed || expected.error != actual.error) {
            std::cerr << "seed=" << seed << " path=" << int(path) << " test=" << int(test)
                      << " cursor=" << std::hex << actual.cursor << '/' << expected.cursor
                      << " writes=" << actual.writes << '/' << expected.writes
                      << " errors=" << actual.error << '/' << expected.error << '\n';
            std::exit(1);
        }
        if (test == Test::regular) {
            const unsigned calls = path == Path::entry ? 0 : path == Path::placement ? 2 : path == Path::playback ? 3 : 1;
            require(metrics()->typed == typed + calls && metrics()->entered == entered + (path == Path::entry),
                    "Missed typed call or reentered via the stack");
            if (path == Path::argument && expected.stores == 9) {
                reads += expected.reads; writes += expected.stores; ++full;
            }
            ++comparisons;
        } else ++refusals;
    };
    for (Word seed = 0; seed < 2048; ++seed) {
        compare(seed, Path::argument);
        compare(seed, Path::entry);
        if (seed < 256) {
            compare(seed, Path::event);
            compare(seed, Path::placement);
            compare(seed, Path::playback);
            for (int p = int(Path::seek); p <= int(Path::weapon); ++p)
                compare(seed, Path(p));
        }
    }
    for (int t = 1; t <= int(Test::verifier); ++t)
        for (Word seed = 0; seed < 9; ++seed) compare(seed, Path::argument, Test(t));
    require(full > 1000 && reads == full * 11 && writes == full * 9, "Wrong reference access count");
    std::cout << comparisons << " direct comparisons, " << refusals << " fallback checks, " << full
              << " full typed queries: " << reads << " scalar stack reads and " << writes
              << " scalar writes replaced by " << full << " checked publications\n";
}
