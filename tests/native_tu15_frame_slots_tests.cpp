#include "physics/runtime/native_tu15_frame_slots_kernel.hpp"
#include "physics/runtime/native_tu15_filtered_iterator.hpp"
#include "physics/runtime/native_tu15_linked_iterator.hpp"
#include "rendering/effects/native_tu15_effect_elements_draw.hpp"
#include "rendering/effects/native_tu15_contrails_update.hpp"
#include "rendering/shadows/native_tu15_marked_records.hpp"
#include "rendering/native_tu15_geom_cache_drain_pending_loads.hpp"
// Exercise the 179DF0 kernel directly, without impersonating the private
// immutable service seal of the live world in a test.
#include "gameplay/weapons/native_weapon_effect_dispatch_tu15.cpp"
#include <iostream>
#include <random>

namespace slot_test {
using namespace halo2;
namespace slots = native_frame_slots;
using slots::State;
using slots::Word;
using Snapshot = native_object_tick_detail::Registers<State>;
using Access = SourceRuntimeMemory::Access;
constexpr Word arena = 0x12000000, pool = arena + 128, iter = arena + 256;
constexpr Word rows = arena + 1024, bits = 0x81000000, stack = 0x600f0000;

enum class Test {
    normal, header_alias, word_alias, wrapped, short_header, missing, reserved,
    split, guard, observed, record, trace, changed, unbound, service, no_cursor,
    other_owner, anchor, small_stack, unaligned, serial, image, mmx, private_stack
};
enum class Caller { leaf, draw, queue, filtered, linked, shadow, lens, trail, effects };

void require(bool ok, const char *what) { if (!ok) throw std::logic_error(what); }

namespace source {
using namespace physics_world_runtime_detail;
static void run_16ea60(WorldState &);
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (native_object_tick_detail::active_replay<State>) {
        native_object_tick_detail::replay(s, target);
        return;
    }
    if (target == 0x16ea60) { run_16ea60(s); return; }
    switch (target) {
    case 0x178070: {
        // A genuine child boundary can retire the old array's bitmap.
        // The next 17727F must see the new map, even for the same address.
        auto &bank = static_cast<SourceRuntimeMemory &>(s.memory);
        if (s.gp[6] == rows) {
            bank.release(bits);
            bank.mount(bits, std::vector<std::byte>(64), Access::ReadWrite, "replaced slots");
            const Word changed = 0x80000000;
            bank.write(bits + 4, std::as_bytes(std::span(&changed, 1)));
        }
        s.gp[0] = arena;
        break;
    }
    case 0x1306b0: s.gp[0] = 0; break;
    case 0x130980: case 0x16e8a0: case 0x17c710: case 0x17cd10: case 0x17f3d0: break;
    case 0x177830: require(tail && site == 0x179ec8, "Effect tail"); break;
    default: throw std::logic_error("Unexpected fixture child " + std::to_string(target));
    }
    s.pop();
    if (tail || target == 0x17cd10) s.gp[4] += 4;
    if (target == 0x17c710 || target == 0x17f3d0) s.gp[4] += 8;
}
static void run_1306b0(State &s) { dispatch(s, 0x1306b0, 0x13073b, false); }
static void run_177830(State &s) { dispatch(s, 0x177830, 0x179ec8, true); }
static void run_179ed0(State &) { throw std::logic_error("Unexpected effect component"); }
static void run_17cd10(State &s) { dispatch(s, 0x17cd10, 0x179ac4, false); }
static void run_17c710(State &s) { dispatch(s, 0x17c710, 0x179abe, false); }
static void run_17f3d0(State &s) { dispatch(s, 0x17f3d0, 0x17ecc7, false); }
static void run_17de60(State &) { throw std::logic_error("Unexpected held item"); }
static void run_1772c0(State &) { throw std::logic_error("Unexpected draw"); }
#include "slots_reference.inc"

void call_slot(State &s) {
    if (s.services.instruction) s.services.instruction(0x17727f);
    s.push(0x17727f, 0x177284);
    run_16ea60(s);
}
void bound_slot(State &s) {
    native_object_tick_detail::boundary::Port<State> port(s, s.services.instruction_cursor.position, nullptr, {});
    port.load();
    if (slots::next(port, 0x177284)) port.publish(*port.cursor);
    else call_slot(s);
}
void bound_effect(State &s) {
    auto a = s.save();
    effect_frame_update::Frame(s.memory, a, s.observe, s.services).run();
    s.load(a);
}
using Run = void (*)(State &);
constexpr std::array<Run, 9> literal{call_slot, run_1770c0, run_130720, run_1a8e50, run_1a8f10,
                                     run_179a40, run_179a40_lens, run_17ead0, run_179df0};
constexpr std::array<Run, 9> bound{bound_slot, bound_1770c0, bound_130720, bound_1a8e50, bound_1a8f10,
                                   bound_179a40, bound_179a40_lens, bound_17ead0, bound_effect};
} // namespace source

struct Result {
    Snapshot regs;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<SourcePhysicsContactRecordStore> events;
    std::string error;
    Word cursor{};
    std::uint64_t writes{}, calls{}, candidates{}, pops{};
};

Result run(Caller caller, Word seed, Test test, bool direct) {
    std::mt19937 random(seed);
    SourceRuntimeMemory bank;
    Result result{};
    const auto put = [&](Word at, Word value, unsigned width = 4) {
        bank.write(at, std::as_bytes(std::span(&value, 1)).first(width));
    };
    const auto mount = [&](Word at, Word size) {
        bank.mount(at, std::vector<std::byte>(size), Access::ReadWrite, "array fixture");
    };
    const Word sp = stack + (test == Test::unaligned);
    if (test == Test::private_stack) {
        auto data = std::make_shared<std::array<std::byte, 320>>();
        SourceRuntimeMemoryBacking::WriteGuard guard = [](Word, std::size_t) {};
        bank.mount(stack - 256, std::make_shared<SourceRuntimeMemoryBacking>(data, *data, guard),
                   Access::ReadWrite, "stack");
    } else mount(stack - 256, 320);
    put(sp, random());
    put(sp + 4, caller == Caller::draw ? seed & 1 : 0x3d000000);
    const bool leaf = caller == Caller::leaf;
    const bool valid = test == Test::normal;
    Word first = valid ? random() % (leaf ? 560u : 96u) : 0;
    Word limit = valid ? (leaf ? random() % 513u : 96u) : 65;
    if (valid && leaf) {
        switch (seed % 12) {
        case 0: first = 0; break;
        case 1: first |= 0x80000000u; break;
        case 2: first = 0xffffffff; break;
        case 3: limit = first; break;
        case 4: limit |= 0x80000000u; break;
        case 5: first = 31; limit = 32; break;
        case 6: first = 32; limit = 127; break;
        case 7: first = 0; limit = 511; break;
        case 8: first = 1; limit = 512; break;
        }
    }
    const Word array = test == Test::header_alias ? sp - 0x3c : pool + (leaf ? seed % 4 : 0);
    const Word map = test == Test::word_alias ? sp - 16 :
                     test == Test::wrapped ? 0xfffffffcu : bits + (leaf && valid ? seed % 4 : 0);
    if (test == Test::short_header) mount(array + 0x38, 4);
    else mount(arena, leaf ? 512 : 40960);
    put(array + 0x38, limit);
    if (test != Test::short_header) put(array + 0x48, map);
    if (test == Test::reserved) bank.reserve(bits, 4096, 4096, "uncommitted");
    else if (test == Test::split) {
        mount(bits, 4);
        mount(bits + 4, 8);
        put(bits + 8, 1);
    } else if (test == Test::wrapped) {
        first = 32;
        mount(0, 8);
        put(0, 1);
    } else if (test != Test::missing && test != Test::word_alias) {
        mount(bits, 80);
        if (valid && leaf) {
            for (Word i = 0; i < 16; ++i)
                put(map + 4 * i, seed % 12 == 7 ? 0 : seed % 12 == 8 ? (i == 15 ? 0x80000000u : 0) :
                    seed % 12 == 5 ? 0x80000000u : seed % 12 == 6 ? (i == 3 ? 0x80000000u : 0) : random());
        } else if (leaf) put(map, 1);
    }
    if (!leaf) {
        for (Word global : {0x51df74u, 0x4f720cu, 0x4f7214u, 0x4f2d60u, 0x4ef1c0u, 0x4f0414u}) {
            mount(global, 4);
            put(global, global == 0x4ef1c0 ? 0 : global == 0x4f0414 ? arena : pool);
        }
        put(arena + 8, arena + 16);
        put(iter + 4, pool);
        put(iter + 12, seed % 3 == 0 ? ~0u : first - 1);
        const Word stride = caller == Caller::queue ? 8 : caller == Caller::draw ? 84 :
                            caller == Caller::trail ? 72 : 400;
        put(pool + 0x20, 96); put(pool + 0x24, stride); put(pool + 0x29, 1, 1);
        put(pool + 0x44, rows);
        for (Word i = 0; i < 96; ++i) {
            const Word row = rows + stride * i;
            put(row, random() | 1u, 2);
            if (caller == Caller::draw) put(row + 0x20, 0xffff, 2);
            if (caller == Caller::queue) put(row + 4, arena + 320);
            if (caller == Caller::filtered) put(row + 2, i % 2 == 0 ? 2 : 0, 1);
            if (caller == Caller::linked) put(row + 0x2c, i % 2 == 0 ? 0 : ~0u);
            if (caller == Caller::shadow || caller == Caller::lens) put(row + 2, i % 2 == 0, 1);
            if (caller == Caller::effects) put(row + 0xfc, ~0u);
            if (caller == Caller::trail) put(row + 8, ~0u);
        }
        if (seed % 4) {
            put(bits, seed % 4 == 1 ? 1 : 0x80000004);
            put(bits + 4, seed % 4 == 2 ? 0x4444 : 0);
            put(bits + 8, 0x80000002);
        }
    }
    SourcePhysicsContactRecordObserver observer;
    if (test == Test::record) observer = [&](const auto &e) { result.events.push_back(e); };
    slots::Services services;
    services.instruction = [&](Word pc) {
        result.cursor = pc;
        result.calls += pc == 0x16ea60;
        result.candidates += pc == 0x16ea85;
        result.pops += pc == 0x16ea8f || pc == 0x16ea90 || pc == 0x16ea91 || pc == 0x16ea92 ||
                       pc == 0x16ea93 || pc == 0x16ea96 || pc == 0x16ea97 || pc == 0x16ea98;
    };
    const std::array sites{test == Test::service ? 0x16ea85u : 0x38846eu, 0x21f590u, 0x33b595u};
    bool trace = test == Test::trace;
    services.instruction_cursor = {test == Test::no_cursor ? nullptr : &result.cursor, &trace, nullptr,
                                    sites, std::this_thread::get_id(), &services.instruction.target_type(), true, true};
    if (test != Test::unbound)
        services.required_owner = [&](auto &memory, const auto &call, auto &a, const auto &observe) {
            State child(memory, observe, services, SourcePhysicsContactImage::TitleUpdate15);
            child.load(a);
            source::dispatch(child, call.target, call.instruction, call.tail);
            a = child.save();
        };
    State s(bank, observer, services, test == Test::image ? SourcePhysicsContactImage::MapPack11 :
            SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &reg : abi.gp) reg = random();
    abi.gp[1] = array; abi.gp[2] = first; abi.gp[4] = sp; abi.gp[6] = iter;
    abi.eflags = 0x602u | (random() & 0x8d5u);
    if (test == Test::mmx) abi.active_mmx.emplace();
    s.load(abi);
    for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(random())));
    if (test == Test::changed) services.instruction = [&](Word pc) { result.cursor = pc; };
    unsigned stores{};
    auto stop = [&](Word, std::size_t) {
        if (++stores == 1 + seed % 4) throw std::runtime_error("Interrupted store");
    };
    if (test == Test::guard) source_runtime_register_write_guard(bank, &stop, stop);
    if (test == Test::observed) source_runtime_register_write_observer(bank, &stop, stop);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watched;
    if (test == Test::serial) watched.emplace(bank);
    const slots::Owner owner{bank, serial, &test, result.cursor,
        sp - (test == Test::small_stack ? 12 : 256), sp + 64,
        [](const void *kind, Word, std::size_t) noexcept { return *static_cast<const Test *>(kind) != Test::anchor; }};
    slots::Services other;
    try {
        if (direct) {
            slots::Scope scope(owner, test == Test::other_owner ? other : services);
            source::bound.at(unsigned(caller))(s);
        } else source::literal.at(unsigned(caller))(s);
    } catch (const std::exception &error) {
        if (valid) throw;
        result.error = error.what();
    }
    if (test == Test::guard) source_runtime_unregister_write_guard(bank, &stop);
    if (test == Test::observed) source_runtime_unregister_write_observer(bank, &stop);
    require(!slots::Provider::current, "Slot provider escaped");
    result.regs = Snapshot::capture(s);
    result.memory = bank.checkpoint();
    result.writes = serial.load();
    return result;
}
} // namespace slot_test

#include "native_tu15_frame_player_walk_cases.hpp"

int main(int argc, char **argv) {
    using namespace slot_test;
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    const bool verify = argc == 2 && std::string(argv[1]) == "verify";
    const bool reference = argc == 2 && std::string(argv[1]) == "reference";
    if (reference) setenv("HALO2_REFERENCE_FRAME_SLOTS", "1", 1);
    if (verify) {
        for (const char *name : {"EFFECT_ELEMENTS_DRAW", "GEOM_CACHE_DRAIN_PENDING_LOADS", "FILTERED_ITERATOR",
                                 "LINKED_ITERATOR", "MARKED_RECORDS", "CONTRAILS_UPDATE"})
            setenv((std::string("HALO2_VERIFY_") + name).c_str(), "1", 1);
    }
    const bool samples = argc == 2 && std::string(argv[1]) == "player-samples";
    players::check(!reference && !verify, samples);
    if (samples) return 0;
    unsigned compared{}, refused{}, children{}, pops{}, reads{};
    auto &counts = *slots::metrics();
    const auto compare = [&](Caller caller, Word seed, Test test) {
        const auto original = run(caller, seed, test, false);
        const auto before = counts.direct;
        const auto actual = run(caller, seed, test, true);
        const bool use = test == Test::normal && !verify && !reference;
        if (!original.regs.same(actual.regs) || original.memory != actual.memory ||
            original.events != actual.events || original.writes != actual.writes ||
            original.cursor != actual.cursor || original.error != actual.error ||
            actual.calls != (use ? 0u : original.calls) ||
            counts.direct != before + (use ? original.calls : 0u)) {
            std::cerr << "caller=" << int(caller) << " seed=" << seed << " test=" << int(test)
                      << " regs=" << original.regs.same(actual.regs) << " bank=" << (original.memory == actual.memory)
                      << " cursor=" << std::hex << actual.cursor << '/' << original.cursor
                      << " writes=" << actual.writes << '/' << original.writes << " calls=" << actual.calls
                      << '/' << original.calls << " direct=" << counts.direct - before
                      << " errors=" << actual.error << '/' << original.error << '\n';
            std::exit(1);
        }
        if (test == Test::normal) {
            require(original.calls != 0, "Missed 16EA60");
            ++compared;
            children += original.calls;
            pops += original.pops;
            reads += original.candidates;
        } else ++refused;
    };
    for (int caller = 0; caller <= int(Caller::effects); ++caller) {
        if (verify && (Caller(caller) == Caller::effects || Caller(caller) == Caller::leaf)) continue;
        const auto cases = verify || reference ? 32u : caller == 0 ? 2048u : 128u;
        for (Word seed = 0; seed < cases; ++seed) compare(Caller(caller), seed, Test::normal);
    }
    if (!verify && !reference) {
        require(counts.direct == children && counts.candidates == reads &&
                counts.stores == pops && counts.words < reads, "Incomplete slot scan accounting");
        for (int test = 1; test <= int(Test::private_stack); ++test)
            for (Word seed = 0; seed < 8; ++seed) compare(Caller::leaf, seed, Test(test));
    }
    std::cout << compared << " slot cases, " << children << " source calls, " << pops << " saved-word reads, "
              << reads << " candidate reads, " << counts.direct << " typed calls, " << counts.words
              << " bitmap loads, " << refused << " fallback checks\n";
}
