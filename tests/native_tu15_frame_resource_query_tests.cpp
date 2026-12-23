#include "physics/runtime/native_tu15_frame_resource_query_kernel.hpp"
#include "physics/runtime/native_tu15_live_support_leaves.hpp"
#include "rendering/native_tu15_cache_entry.hpp"
#include <chrono>
#include <iostream>
#include <random>

namespace {
using namespace halo2;
using namespace native_frame_resource_query;
using Snapshot = native_tu15_leaves::LeafRegisters<State>;
void require(bool ok, const char *what) { if (!ok) throw std::logic_error(what); }

namespace source {
using namespace physics_world_runtime_detail;
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    require(target == 0x4057f0 && site == 0x22a7e6 && !tail, "Unexpected resource boundary");
    auto abi = s.save();
    try { s.services.required_owner(s.memory, {site, target, tail}, abi, s.observe); }
    catch (...) { s.load(abi); throw; }
    s.load(abi);
}
#include "resource_query_reference.inc"
}

enum class Test {
    normal, stamp_alias, resource_alias, device_alias, counter_alias, missing_device,
    missing_parent, missing_counter, missing_header, immutable, reserved,
    guard, observer, trace, service, replaced, other_owner, record, receipt, stack,
    unaligned, image, serial, mmx,
    empty, negative, skipped, multiple, changing, extra_outputs, all_outputs, repeat_output,
    last_immutable, last_receipt, last_changing, long_scan, unknown, stale, slotted
};

constexpr Word arena = 0x11000000, block = arena + 256, refs = arena + 512;
constexpr Word owner_at = arena + 80, device = arena + 1024, counter = arena + 1280;
constexpr Word parent = arena + 1536, nested = arena + 1664, holders = arena + 1792;
struct Result {
    Snapshot regs;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<SourcePhysicsContactRecordStore> observed;
    std::string error;
    Word cursor;
    std::uint64_t writes;
    unsigned callbacks;
};

using Services = SourcePhysicsWorldRuntimeServices;
struct BusyOwner {
    const Services *owner;
    Word &calls;
    void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                    SourcePhysicsWorldRuntimeAbi &abi, const SourcePhysicsContactRecordObserver &observed) const {
        require(call.target == 0x4057f0, "Unexpected owner");
        ++calls;
        State child(memory, observed, *owner, SourcePhysicsContactImage::TitleUpdate15);
        child.load(abi);
        try { source::run_4057f0(child); }
        catch (...) { abi = child.save(); throw; }
        abi = child.save();
    }
    static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
        const auto *handler = fn.target<BusyOwner>();
        return handler && handler->owner == ctx;
    }
};

// Binary stream from validate_native_resource_scan_tu15.py. Each invocation
// checks one exact 130D91..130D97 interval before any optional timing.
template<class T> void input(T &data) {
    require(bool(std::cin.read(reinterpret_cast<char *>(&data), sizeof data)), "Short scan input");
}
template<class T> void output(const T &data) {
    std::cout.write(reinterpret_cast<const char *>(&data), sizeof data);
}
int replay(bool measure) {
    unsigned ordinal = 0;
    while (std::cin.peek() != EOF) {
        SourcePhysicsWorldRuntimeAbi abi{};
        Word status, mxcsr;
        input(abi.gp); input(abi.eflags); input(abi.xmm); input(status); input(mxcsr);
        abi.x87_status = status;
        SourceRuntimeMemory bank;
        std::array<std::array<Word, 2>, 4> regions;
        input(regions);
        for (auto [at, size] : regions) {
            require(size == 4096 || size == 8192, "Unexpected scan region");
            std::vector<std::byte> data(size);
            require(bool(std::cin.read(reinterpret_cast<char *>(data.data()), size)), "Short bank");
            bank.mount(at, std::move(data), SourceRuntimeMemory::Access::ReadWrite, "scan");
        }
        Word cursor = 0x130d91, calls = 0;
        Services services;
        services.instruction = [&](Word pc) { cursor = pc; };
        bool trace{};
        const std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
        services.instruction_cursor = {&cursor, &trace, nullptr, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = BusyOwner{&services, calls};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          &services, BusyOwner::matches};
        SourcePhysicsContactRecordObserver observer;
        State state(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
        const native_frame_tick::Owner permit{bank, serial, &services, cursor, 0x62000000, 0x62002000,
            [](const void *, Word, std::size_t) noexcept { return true; }};
        const auto validate = [](const void *ctx, const native_frame_tick::Owner &, const Services &live) noexcept {
            return ctx == &live && BusyOwner::matches(live.required_owner, ctx);
        };
        auto fallback = [](State &v) { source::bound_scan(v); };
        using Caller = native_cache_entry_detail::Entry<State, decltype(fallback)>;
        const auto invoke = [&] {
            state.load(abi);
            Caller caller(state, &cursor, nullptr, fallback);
            caller.load();
            caller.ask(abi.gp[0]);
        };
        const auto before = scan_metrics()->calls;
        {
            Scope scope(permit, services, &services, validate);
            _mm_setcsr(mxcsr);
            invoke();
        }
        const auto after_mxcsr = _mm_getcsr();
        require(scan_metrics()->calls == before + 1 && !calls, "Scan used ordinary dispatch");
        const auto end = state.save();
        output(Word(serial.load())); output(cursor);
        output(end.gp); output(end.eflags); output(end.xmm);
        output(Word(end.x87_status)); output(Word(after_mxcsr));
        for (auto [address, size] : regions)
            std::cout.write(reinterpret_cast<const char *>(bank.view(address, size).data()), size);
        if (measure) {
            // Both paths keep 4057F0 direct and the same bank. Every fence
            // starts and ends at zero, so the next invocation sees the
            // identical inputs. Warm each mode before alternating order.
            const auto time = [&](bool active) {
                Scope scope(permit, services, active ? &services : nullptr, validate);
                for (unsigned j = 0; j < 32; ++j) invoke();
                const auto start = std::chrono::steady_clock::now();
                for (unsigned j = 0; j < 512; ++j) invoke();
                return std::chrono::duration_cast<std::chrono::nanoseconds>(
                    std::chrono::steady_clock::now() - start).count();
            };
            for (int pass = 0; pass < 8; ++pass) {
                const bool first = (pass + ordinal) % 2 == 0;
                const std::uint64_t a = time(first), b = time(!first);
                output(first ? a : b);
                output(first ? b : a);
            }
        }
        ++ordinal;
    }
    return 0;
}

Result run(Word seed, bool direct, Test test, bool caller = false) {
    std::mt19937 rng(seed);
    const bool normal = test == Test::normal;
    const auto kind = normal ? seed % 14 : 0;
    const Word sp = test == Test::device_alias ? 0x41157c : 0x600ee000 + (test == Test::unaligned);
    // A cleared fence has no saved counter. Put its four bytes on
    // the live EDI save when entering through the cache caller.
    const Word resource = test == Test::resource_alias ? sp - 16 :
                          test == Test::stamp_alias ? sp - (caller ? 28 : 32) :
                          test == Test::missing_header || test == Test::immutable || test == Test::reserved ?
                          0x14000000 : (normal && seed % 7 == 0 ? 0x81000000 : arena + 2048) + seed % 4;
    SourceRuntimeMemory bank;
    auto mount = [&](Word at, Word size, bool immutable = false) {
        bank.mount(at, std::vector<std::byte>(size), immutable ? SourceRuntimeMemory::Access::ReadOnly :
                   SourceRuntimeMemory::Access::ReadWrite, "resource fixtures");
    };
    auto put = [&](Word at, Word value, unsigned width = 4) {
        bank.write(at, std::as_bytes(std::span(&value, 1)).first(width));
    };
    mount(arena, 4096);
    mount(sp - 64, 128);
    if (resource >= 0x81000000) mount(0x81000000, 4096);
    if (test == Test::immutable) mount(resource, 24, true);
    if (test == Test::reserved) bank.reserve(resource, 4096, 4096, "absent resource");
    if (test != Test::missing_device) {
        if (test != Test::device_alias) mount(0x411568, 4);
        put(0x411568, device);
    }
    put(sp, rng()); put(sp + 4, block);
    put(owner_at + 16, normal ? 4 : 1); put(owner_at + 20, refs);
    for (unsigned i = 0; i < 4; ++i) {
        const Word row = refs + 16 * i;
        const bool indexed = normal && ((seed + i) & 1);
        const Word offset = 32 * i;
        put(row, normal && i == 0 ? 3 : 2, 1);
        put(row + 4, offset, 2);
        put(row + 6, indexed ? i : 0xffff, 2);
        put(row + 12, normal && i == 1 ? ~0u : 0x12340000u + i);
        if (indexed) put(block + 8 + offset + 4, holders);
        put((indexed ? holders : block + 8) + offset + 16, resource);
    }
    const Word submitted = rng(), completed = rng();
    put(counter, completed);
    put(device + 44, submitted);
    put(device + 48, test == Test::counter_alias ? sp - 24 :
                     test == Test::missing_counter ? 0x15000000 : counter);
    if (test != Test::immutable && test != Test::reserved && test != Test::missing_header) {
        const bool use_parent = (kind >= 2 && kind <= 8) || test == Test::missing_parent;
        Word header = use_parent ? 0x50000 : rng() & 0x3ffff;
        if (kind == 1 || kind == 3) header |= 0x80000;
        put(resource, header);
        put(resource + 20, test == Test::missing_parent ? 0x12300000 : kind == 2 ? 0 : parent);
        put(parent, kind == 4 ? 0x80000 : kind == 5 || kind == 6 ? 0x50000 : 0);
        put(parent + 20, nested);
        put(nested, kind == 5 ? 0x100000 : 0);
        // Repeated references must see an earlier fence clear. Select
        // busy, completed, equal, idle and wrapping timeline values.
        const Word fence = kind == 7 || kind == 9 || test == Test::device_alias ? 0 :
                           kind == 10 ? submitted : kind == 11 ? completed :
                           kind == 12 ? 0xffffffff : Word(rng() | 1);
        put(resource + 8, fence); put(parent + 8, fence);
    }

    if (caller) {
        if (test == Test::empty) put(owner_at + 16, 0);
        if (test == Test::negative) put(owner_at + 16, 0x80000001u);
        if (test == Test::skipped) put(refs + 12, ~0u);
        if (test == Test::slotted) put(owner_at + 20, sp - 20);
        if (test == Test::long_scan) put(owner_at + 16, 17);
        if (test == Test::all_outputs || test == Test::repeat_output ||
            test == Test::last_immutable || test == Test::last_receipt || test == Test::last_changing) {
            put(owner_at + 16, 16);
            for (Word i = 0; i < 16; ++i) {
                const auto ref = refs + 16 * i;
                put(ref, 2, 1); put(ref + 4, 4 * i, 2); put(ref + 6, 0xffff, 2);
                put(ref + 12, i);
                const auto selected = resource + 32 * (test == Test::repeat_output ? i % 9 : i);
                put(block + 24 + 4 * i, selected);
                put(selected, 0x100);
                put(selected + 8, test == Test::last_changing && i == 15 ? 1 : 0);
            }
            if (test == Test::last_immutable) {
                mount(0x14000000, 24, true);
                put(block + 24 + 4 * 15, 0x14000000);
            }
        }
        if (test == Test::multiple || test == Test::extra_outputs || test == Test::changing) {
            put(owner_at + 16, test == Test::extra_outputs ? 3 : 2);
            for (Word i = 0; i < 3; ++i) {
                const auto selected = resource + i * 32;
                put(block + 8 + i * 32 + 16, selected);
                put(selected, 0x100);
                put(selected + 8, test == Test::changing && i == 1 ? 1 : 0);
            }
        }
        // Isolate the admission condition. Valid ordinary fixtures use
        // the original mixture of busy, changing and zero-fence paths.
        if (!normal && test != Test::missing_header && test != Test::immutable &&
            test != Test::reserved && test != Test::missing_counter && test != Test::counter_alias) {
            put(resource + 8, 0);
        }
    }

    Word cursor{}, calls{}, stores{};
    std::vector<SourcePhysicsContactRecordStore> events;
    SourcePhysicsContactRecordObserver observer;
    if (test == Test::record) observer = [&](const auto &e) { events.push_back(e); };
    SourcePhysicsWorldRuntimeServices services;
    services.instruction = [&](Word pc) { cursor = pc; };
    const std::array sites{test == Test::service ? 0x405853u : 0x38846eu, 0x21f590u, 0x33b595u};
    bool trace = test == Test::trace;
    services.instruction_cursor = {&cursor, &trace, nullptr, sites, std::this_thread::get_id(),
                                   &services.instruction.target_type(), true, true};
    services.required_owner = BusyOwner{&services, calls};
    if (test != Test::unknown)
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          &services, BusyOwner::matches};
    State s(bank, observer, services, test == Test::image ? SourcePhysicsContactImage::MapPack11 :
            SourcePhysicsContactImage::TitleUpdate15);
    SourcePhysicsWorldRuntimeAbi abi{};
    for (auto &v : abi.gp) v = rng();
    abi.eflags = 2u | (rng() & 0x8d5u);
    abi.gp[4] = sp; abi.gp[6] = owner_at;
    s.load(abi);
    for (auto &x : s.xmm) x = _mm_castsi128_ps(_mm_set1_epi32(int(rng())));
    if (test == Test::replaced) services.instruction = [&](Word pc) { cursor = pc; };
    if (test == Test::mmx) s.active_mmx.emplace();
    auto stop = [&](Word, std::size_t) {
        if (++stores == 4 + seed % 4) throw std::runtime_error("Resource write interrupted");
    };
    if (test == Test::guard) source_runtime_register_write_guard(bank, &stop, stop);
    if (test == Test::observer) source_runtime_register_write_observer(bank, &stop, stop);
    SourceRuntimeWriteSerial serial(bank, SourceRuntimeWriteSerial::Visibility::CallBoundary);
    std::optional<SourceRuntimeWriteSerial> watched;
    if (test == Test::serial) watched.emplace(bank);
    const native_frame_tick::Owner owner{bank, serial, &test, cursor,
        sp - (test == Test::stack ? 16 : 64), sp + 64,
        [](const void *kind, Word address, std::size_t) noexcept {
            const auto mode = *static_cast<const Test *>(kind);
            return mode != Test::receipt &&
                (mode != Test::last_receipt || address < arena + 2048 + 32 * 15);
        }};
    SourcePhysicsWorldRuntimeServices different;
    std::string error;
    try {
        if (caller) {
            std::optional<Scope> scope;
            if (direct)
                scope.emplace(owner, test == Test::other_owner ? different : services,
                              test == Test::stale ? &different : &services,
                              [](const void *context, const native_frame_tick::Owner &, const Services &live) noexcept {
                                  return context == &live && BusyOwner::matches(live.required_owner, context);
                              });
            auto child = [](State &v) { source::run_22a790(v); };
            native_cache_entry_detail::Entry<State, decltype(child)> entry(s, &cursor, nullptr, child);
            s.gp[4] += 8;
            entry.load();
            entry.ask(block);
        } else if (direct) {
            Scope scope(owner, test == Test::other_owner ? different : services);
            source::bound_scan(s);
        } else source::run_22a790(s);
    } catch (const std::out_of_range &failure) {
        if (normal) throw;
        error = failure.what();
    } catch (const std::runtime_error &failure) {
        if (normal) throw;
        error = failure.what();
    }
    if (test == Test::guard) source_runtime_unregister_write_guard(bank, &stop);
    if (test == Test::observer) source_runtime_unregister_write_observer(bank, &stop);
    require(!Provider::current, "Resource query provider escaped");
    return {Snapshot::capture(s), bank.checkpoint(), events, error, cursor, serial.load(), calls};
}
} // namespace

int main(int argc, char **argv) {
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    if (argc == 2 && std::string(argv[1]) == "replay") return replay(false);
    if (argc == 2 && std::string(argv[1]) == "measure") return replay(true);
    const bool verify = argc == 2 && std::string(argv[1]) == "verify";
    const bool reference = argc == 2 && std::string(argv[1]) == "reference";
    if (verify) setenv("HALO2_VERIFY_MATRIX_LEAVES", "1", 1);
    if (reference) setenv("HALO2_REFERENCE_FRAME_RESOURCE_QUERY", "1", 1);
    unsigned compared = 0, callbacks = 0, refused = 0;
    const auto compare = [&](Word seed, Test test) {
        const auto original = run(seed, false, test);
        const auto before = metrics()->direct;
        const auto actual = run(seed, true, test);
        const bool direct = test == Test::normal && !verify && !reference;
        if (!original.regs.same(actual.regs) || original.memory != actual.memory ||
            original.observed != actual.observed || original.writes != actual.writes ||
            original.cursor != actual.cursor || original.error != actual.error ||
            actual.callbacks != (direct ? 0u : original.callbacks) ||
            metrics()->direct != before + (direct ? original.callbacks : 0u)) {
            std::cerr << "seed=" << seed << " test=" << int(test) << " cursor=" << std::hex
                      << actual.cursor << '/' << original.cursor << " writes=" << actual.writes << '/'
                      << original.writes << " callbacks=" << actual.callbacks << '/' << original.callbacks
                      << " errors=" << actual.error << '/' << original.error << '\n';
            std::exit(1);
        }
        if (test == Test::normal) { ++compared; callbacks += original.callbacks; }
        else ++refused;
    };
    for (Word seed = 0; seed < (verify || reference ? 256u : 4096u); ++seed) compare(seed, Test::normal);
    if (!verify && !reference)
        for (int test = 1; test <= int(Test::mmx); ++test)
            for (Word seed = 0; seed < 8; ++seed) compare(seed, Test(test));
    const auto *scans = scan_metrics();
    const auto check_caller = [&](Word seed, Test test) {
        const auto original = run(seed, false, test, true);
        const auto before = scans->calls;
        const auto actual = run(seed, true, test, true);
        const bool idle = test == Test::normal && (seed % 14 == 7 || seed % 14 == 9);
        const bool admitted = !verify && !reference &&
            (idle || test == Test::empty || test == Test::negative || test == Test::skipped ||
             test == Test::multiple || test == Test::extra_outputs || test == Test::all_outputs ||
             test == Test::repeat_output);
        if (!original.regs.same(actual.regs) || original.memory != actual.memory ||
            original.observed != actual.observed || original.writes != actual.writes ||
            original.cursor != actual.cursor || original.error != actual.error ||
            actual.callbacks != (admitted ? 0u : original.callbacks) || scans->calls != before + admitted) {
            std::cerr << "caller seed=" << seed << " test=" << int(test) << " direct=" << scans->calls-before
                      << " expected=" << admitted << " cursor=" << std::hex << actual.cursor << '/' << original.cursor
                      << " writes=" << actual.writes << '/' << original.writes
                      << " callbacks=" << actual.callbacks << '/' << original.callbacks << " errors="
                      << actual.error << '/' << original.error << '\n';
            std::exit(1);
        }
    };
    for (Word seed = 0; seed < (verify || reference ? 256u : 4096u); ++seed) check_caller(seed, Test::normal);
    for (int test = 1; test <= int(Test::slotted); ++test)
        for (Word seed = 0; seed < 8; ++seed) check_caller(seed, Test(test));
    require(scans->stores == 5 * scans->calls - scans->empty + 3 * scans->queries,
            "Resource scan lost a scratch store");
    std::cout << compared << " resource scans, " << callbacks << " source child calls, " << metrics()->direct
              << " typed queries, " << refused << " fallback checks\n";
}
