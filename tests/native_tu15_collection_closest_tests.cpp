// Compares both authenticated convex owners together. The original and
// installed sides share the same scripted shape, timer and feature services.
// Keep the single-owner fixtures out of argument-dependent lookup for the
// paired routes. The scripted children are wrapped below to inject changes.
#define run_30ae40 script_features
#define run_309860 script_points
#define run_2f4bd0 standalone_closest
#define run_2e14e0 standalone_sweep
#include "closest_fixture.inc"
#undef run_30ae40
#undef run_309860
#undef run_2f4bd0
#undef run_2e14e0
#include <optional>

namespace t_pair::combined {
using Word = std::uint32_t;
enum class Mode { normal, features_stop, points_stop, replace_stack, change_policy, missing_return,
                  anchor, page_guard, observed, trace, alias, traversal, every_store, count };
Mode mode;
Word caller, reject_at;
SourcePhysicsWorldRuntimeServices *current;
unsigned replacements{}, changes{}, removals{};
void run_30ae40(ObservedWorldState &s) {
    interrupt_child = mode == Mode::features_stop;
    t_pair::script_features(s);
    if (mode == Mode::replace_stack) {
        // The native call may retain neither a stack page nor the three
        // arguments consumed after this callback.
        auto &memory = static_cast<SourceRuntimeMemory &>(s.memory);
        const auto page = caller & ~4095u;
        std::array<std::byte, 4096> bytes;
        memory.read(page, bytes);
        memory.release(page);
        memory.mount(page, bytes, SourceRuntimeMemory::Access::ReadWrite, "rebound pair stack");
        w(memory, s.observe, 0x30e978, caller - 4, 4, output + 0x100);
        w(memory, s.observe, 0x30e97c, caller - 8, 4, input + 0x200);
        w(memory, s.observe, 0x30e980, caller - 20, 4, caller + 0x17);
        ++replacements;
    } else if (mode == Mode::change_policy) {
        current->instruction_cursor.literal_service_sites = false;
        ++changes;
    } else if (mode == Mode::missing_return) {
        // Preserve the arguments and saved EBP but remove the return address.
        // An entry-time check alone cannot authorize the eventual RET 14.
        auto &memory = static_cast<SourceRuntimeMemory &>(s.memory);
        const auto page = caller & ~4095u;
        const auto slot = caller - 24 - page;
        std::array<std::byte, 4096> bytes;
        memory.read(page, bytes);
        memory.release(page);
        memory.mount(page, std::span(bytes).first(slot), SourceRuntimeMemory::Access::ReadWrite, "pair save area");
        memory.mount(caller - 20, std::span(bytes).subspan(slot + 4), SourceRuntimeMemory::Access::ReadWrite, "pair inputs");
        ++removals;
    }
}
void run_309860(ObservedWorldState &s) {
    interrupt_child = mode == Mode::points_stop;
    t_pair::script_points(s);
}
namespace original {
#include "closest_original.inc"
}
namespace installed {
#include "closest_installed.inc"
}
} // namespace t_pair::combined

namespace {
using namespace t_pair::combined;
using Scope = native_collection_exchange::Scope;
using Serial = SourceRuntimeWriteSerial;
struct Receipt {
    bool anchors(Word address, std::size_t length) const {
        return mode == Mode::anchor && caller - 4 - address < length;
    }
};

struct Run : Result {
    SourceRuntimeMemory bank;
    std::uint64_t serial{};
    std::vector<std::pair<Word, std::size_t>> guard;
    std::vector<Word> trace;
    unsigned rebound{}, changed{}, removed{};
    Run(const Case &c, bool native) {
        for (const auto &[index, data] : c.memory.pages)
            bank.mount(index << 12, *data, SourceRuntimeMemory::Access::ReadWrite, "authored convex page");
        Serial writes(bank, mode == Mode::every_store ? Serial::Visibility::EveryStore : Serial::Visibility::CallBoundary);
        const Receipt receipt;
        SourcePhysicsContactRecordObserver observer;
        bool tracing = mode == Mode::trace;
        if (mode == Mode::observed) observer = [&](const auto &e) {
            stores.push_back(e);
            if (reject_at && e.instruction == reject_at) throw std::runtime_error("observed pair write");
        };
        if (mode == Mode::page_guard)
            source_runtime_register_write_guard(bank, this, [&](Word at, std::size_t size) {
                guard.emplace_back(at, size);
                if (reject_at && cursor == reject_at) throw std::runtime_error("guarded pair write");
            });
        SourcePhysicsWorldRuntimeServices services;
        current = &services;
        services.instruction = [&](Word site) {
            cursor = site;
            if (tracing) trace.push_back(site);
        };
        services.instruction_cursor = {&cursor, &tracing, nullptr, native_census_detail::service_sites,
            std::this_thread::get_id(), &services.instruction.target_type(), true, true};
        std::uint64_t timer = 0x123456789abcu;
        if (!c.no_counter) services.timestamp_counter = [&] { return timer += 0x10203u; };
        ObservedWorldState state{bank, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        state.selected_observation_pcs = true;
        state.load(c.abi);
        std::optional<Scope> scope;
        if (native && !native_collection_exchange::reference())
            scope.emplace(bank, writes, services, receipt,
                mode == Mode::traversal ? Scope::Access::traversal : Scope::Access::collection);
        auto &statistics = *native_collection_closest::counts();
        const auto before = statistics.calls;
        const auto saved = _mm_getcsr();
        _mm_setcsr(c.mxcsr);
        t_pair::interrupt_child = false;
        replacements = changes = removals = 0;
        try { (native ? installed::run_2e14e0 : original::run_2e14e0)(state); }
        catch (const std::exception &error) { fault = error.what(); }
        mxcsr = _mm_getcsr();
        _mm_setcsr(saved);
        admitted = statistics.calls != before;
        abi = state.save();
        rebound = replacements;
        changed = changes;
        removed = removals;
        serial = writes.load();
        scope.reset();
        if (mode == Mode::page_guard) source_runtime_unregister_write_guard(bank, this);
        current = nullptr;
    }
};

bool same_bytes(Run &a, Run &b, const Case &test) {
    if (a.removed != b.removed) return false;
    for (const auto &[index, data] : test.memory.pages) {
        const auto base = index << 12;
        std::array<std::byte, 4096> left{}, right{};
        const auto read = [&](auto &bank, auto &bytes) {
            if (a.removed && index == caller >> 12) {
                const auto slot = caller - 24 - base;
                if (bank.try_read_view(caller - 24, 4)) return false;
                bank.read(base, std::span(bytes).first(slot));
                bank.read(caller - 20, std::span(bytes).subspan(slot + 4));
            } else bank.read(base, bytes);
            return true;
        };
        if (!read(a.bank, left) || !read(b.bank, right) || left != right) return false;
    }
    return true;
}
} // namespace

int main(int argc, char **argv) try {
    if (argc != 3 || !native_collection_closest::counts()) return 2;
    const bool direct = std::string_view(argv[2]) == "native";
    const auto cases = std::stoul(argv[1]);
    unsigned faults{}, interrupted{}, writes{}, callbacks{}, observed{}, guarded{}, positive{}, negative{};
    unsigned rebound{}, changed{}, child_failures{}, return_faults{}, direct_return_faults{}, stopped_writes{};
    std::mt19937 rng(0x2e52e8u);
    for (unsigned i = 0; i < cases; ++i) {
        auto test = author_swept(rng, i);
        mode = Mode((i / 16 + i) % unsigned(Mode::count));
        caller = ((test.abi.gp[4] - 4) & ~15u) - 0x70;
        if (mode == Mode::alias && test.memory.pages.contains((test.abi.gp[4] + 20) >> 12))
            test.memory.put(test.abi.gp[4] + 20, caller - 0xa0);
        Run a(test, false), b(test, true);
        const auto mismatch = [&](const char *what) {
            std::fprintf(stderr, "Closest %s mismatch case %u mode %u at %x/%x direct %u. Faults '%s'/'%s'"
                " flags %x/%x stores %llu/%llu\n", what, i, unsigned(mode), a.cursor, b.cursor, b.admitted,
                a.fault.c_str(), b.fault.c_str(), a.abi.eflags, b.abi.eflags,
                (unsigned long long)a.serial, (unsigned long long)b.serial);
            for (unsigned k = 0; k < 8; ++k) if (a.abi.gp[k] != b.abi.gp[k])
                std::fprintf(stderr, "GP %u %x/%x\n", k, a.abi.gp[k], b.abi.gp[k]);
            return 1;
        };
        if (a.fault != b.fault || a.cursor != b.cursor || a.mxcsr != b.mxcsr || !same_abi(a.abi, b.abi))
            return mismatch("state");
        if (a.stores != b.stores || a.serial != b.serial || a.trace != b.trace || a.guard != b.guard ||
            a.rebound != b.rebound || a.changed != b.changed) return mismatch("observer");
        if (!same_bytes(a, b, test)) return mismatch("memory");
        if (b.removed && (b.cursor == 0x2f888bu || b.cursor == 0x2f88c4u)) {
            if (b.fault.empty()) return mismatch("missing RET fault");
            ++return_faults;
            direct_return_faults += b.admitted;
        }
        const auto eligible = direct && mode < Mode::anchor && test.kind != 9;
        if (b.admitted && !eligible) return mismatch("unexpected admission");
        if (!b.admitted && eligible && b.fault.empty() && test.kind != 15)
            return mismatch("missing admission");
        positive += b.admitted;
        negative += !b.admitted;
        faults += !b.fault.empty();
        writes += b.serial;
        callbacks += b.trace.size();
        observed += b.stores.size();
        guarded += b.guard.size();
        interrupted += b.fault == "interrupted convex child";
        child_failures += b.admitted && b.fault == "interrupted convex child";
        rebound += b.rebound;
        changed += b.changed;
    }
    const auto test = author_swept(rng, 12);
    caller = ((test.abi.gp[4] - 4) & ~15u) - 0x70;
    for (auto path : {Mode::observed, Mode::page_guard}) {
        mode = path;
        for (Word site : {0x2e52ddu, 0x2e52deu, 0x2e52dfu, 0x2e52e0u, 0x2e52e5u,
                          0x2e52e8u, 0x2f8630u, 0x2f863cu, 0x2f8642u, 0x2f8643u}) {
            reject_at = site;
            Run a(test, false), b(test, true);
            if (b.admitted || a.cursor != site || b.cursor != site ||
                a.fault != (mode == Mode::observed ? "observed pair write" : "guarded pair write") ||
                a.fault != b.fault || !same_abi(a.abi, b.abi) || a.mxcsr != b.mxcsr ||
                a.guard != b.guard || a.stores != b.stores || a.serial != b.serial || !same_bytes(a, b, test)) {
                std::fprintf(stderr, "Unexpected write prefix at %x mode %u cursor %x/%x '%s'/'%s'\n",
                    site, unsigned(mode), a.cursor, b.cursor, a.fault.c_str(), b.fault.c_str());
                return 1;
            }
            ++stopped_writes;
        }
    }
    const auto &stats = *native_collection_closest::counts();
    if (positive != stats.calls || !negative || !interrupted || !callbacks || !observed ||
        !guarded || !rebound || !changed || !return_faults || (direct && (!direct_return_faults ||
            !positive || !stats.returns || !stats.loads ||
            !stats.late || !stats.layout || !stats.guarded || !child_failures))) return 3;
    std::printf("{\"pairs\":%lu,\"direct\":%u,\"fallback_or_early\":%u,\"faults\":%u,\"stores\":%u,"
        "\"callbacks\":%u,\"observed\":%u,\"guarded_writes\":%u,\"interruptions\":%u,"
        "\"interrupted_direct\":%u,\"stack_rebinds\":%u,\"policy_changes\":%u,\"body_slots\":%llu,"
        "\"returns\":%llu,\"late_returns\":%llu,\"grouped_stores\":%llu,\"write_prefixes\":%u,"
        "\"return_faults\":%u,\"direct_return_faults\":%u}\n",
        cases, positive, negative, faults, writes, callbacks, observed, guarded, interrupted,
        child_failures, rebound, changed, (unsigned long long)stats.loads, (unsigned long long)stats.returns,
        (unsigned long long)stats.late, (unsigned long long)stats.calls * 10,
        stopped_writes, return_faults, direct_return_faults);
} catch (const std::exception &error) {
    std::fprintf(stderr, "Closest fixture failed: %s\n", error.what());
    return 1;
}
