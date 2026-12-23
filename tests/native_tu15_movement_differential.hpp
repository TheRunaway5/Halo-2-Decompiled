#pragma once

#include "native_tu15_frame_misc_harness.hpp"
#include <cfenv>
#include <tuple>

// Shared storage, fault injection and callback-change differential for both
// LiveSupport movement and its MapWorld contact sound owners.
namespace movement_differential {
using namespace frame_misc_harness;
using Word = std::uint32_t;
Word reject_child{};
Word trace_after{};
std::function<void()> activate_trace;
std::set<Word> returns;
SourcePhysicsContactRuntimeServices::RequiredOwner required_child;
enum class Storage { ordered, pages, view };
struct Bank : Memory {
    Storage kind;
    std::unique_ptr<SourceDirectPageIndex> index;
    using Access = std::tuple<bool, Word, std::size_t>;
    mutable std::vector<Access> log;
    mutable unsigned views{};
    std::size_t reject{};
    explicit Bank(const Memory &source, Storage mode = Storage::ordered) : Memory(source.clone()), kind(mode) {
        if (kind != Storage::pages) return;
        index = std::make_unique<SourceDirectPageIndex>();
        for (const auto &[number, page] : pages) {
            auto &block = index->blocks[number >> 10];
            if (!block) block = std::make_unique<SourceDirectPageIndex::Block>();
            (*block)[number & 1023].bytes = page->data();
        }
        direct_pages_ = index.get();
    }
    std::optional<std::span<const std::byte>> try_read_view(Word at, std::size_t n) const noexcept override {
        if (kind != Storage::view || n > 4096 - (at & 4095)) return {};
        const auto found = pages.find(at >> 12);
        if (found == pages.end()) return {};
        ++views;
        return std::span<const std::byte>(found->second->data() + (at & 4095), n);
    }
    void read(Word at, std::span<std::byte> out) const override {
        log.emplace_back(false, at, out.size());
        if (reject == log.size()) throw std::runtime_error("Injected read fault");
        Memory::read(at, out);
    }
    void write(Word at, std::span<const std::byte> in) override {
        log.emplace_back(true, at, in.size());
        if (reject == log.size()) throw std::runtime_error("Injected write fault");
        Memory::write(at, in);
    }
};

struct TotalsByKind {
    Totals total;
    unsigned read_faults{}, write_faults{}, observer_faults{}, child_faults{}, fast_pages{}, views{};
    unsigned ordered_accesses{}, instruction_fallbacks{};
    std::set<Word> resumed;
};
bool match(Word entry, unsigned n, const Result &a, const Bank &left, const Result &b, const Bank &right) {
    if ((b.admitted || !b.fault.empty()) && a.fault == b.fault &&
        (census_mode || a.cursor == b.cursor) && a.stores == b.stores && a.calls == b.calls &&
        a.instructions == b.instructions && a.mxcsr == b.mxcsr && same_abi(a.abi, b.abi) &&
        left.same(right) && (right.kind != Storage::ordered || left.log == right.log)) return true;
    std::fprintf(stderr, "%x case %u, fault at access %zu or child %x, translated '%s' vs native '%s'\n"
        "pc %x/%x flags %x/%x mxcsr %x/%x x87 %x/%x stores %zu/%zu calls %zu/%zu ordered %zu/%zu\n",
        entry, n, right.reject, reject_child, a.fault.c_str(), b.fault.c_str(), a.cursor, b.cursor,
        a.abi.eflags, b.abi.eflags, a.mxcsr, b.mxcsr, a.abi.x87_status, b.abi.x87_status,
        a.stores.size(), b.stores.size(), a.calls.size(), b.calls.size(), left.log.size(), right.log.size());
    for (unsigned i = 0; i < 8; ++i) {
        if (a.abi.gp[i] != b.abi.gp[i])
            std::fprintf(stderr, "gp%u %x/%x\n", i, a.abi.gp[i], b.abi.gp[i]);
        if (a.abi.xmm[i] != b.abi.xmm[i])
            std::fprintf(stderr, "xmm%u %x/%x\n", i, a.abi.xmm[i][0], b.abi.xmm[i][0]);
    }
    return false;
}

// Switch either trace flag or the live callable at the child boundary. Both
// paths must deliver every subsequent instruction, starting at the very next
// PC, and must execute the already completed child exactly once.
template<class Original, class Native>
Result switch_trace(Bank &bank, const Case &c, Original original, Native native,
                    bool candidate, Word after, unsigned change) {
    Result result;
    bool tracing = false;
    SourcePhysicsContactRecordObserver observe = [&](const auto &e) { result.stores.push_back(e); };
    SourcePhysicsWorldRuntimeServices services;
    services.required_owner = required_child;
    if (c.timestamp_counter) services.timestamp_counter = [&] {
        auto value = c.timestamp_counter();
        if (result.cursor + 2 == after) activate_trace();
        return value;
    };
    services.instruction = [&](Word pc) {
        result.cursor = pc;
        if (tracing) result.instructions.push_back(pc);
    };
    constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
    auto &cursor = services.instruction_cursor;
    cursor.position = &result.cursor;
    cursor.service_sites = sites;
    cursor.callback_type = &services.instruction.target_type();
    cursor.executor = std::this_thread::get_id();
    cursor.literal_service_sites = cursor.observation_only_stores = true;
    if (change == 0) cursor.first_trace = &tracing;
    if (change == 1) cursor.second_trace = &tracing;
    trace_after = after;
    activate_trace = [&] {
        if (change < 2) tracing = true;
        else services.instruction = [&](Word pc) {
            result.cursor = pc;
            result.instructions.push_back(pc);
        };
    };
    std::fenv_t saved;
    std::fegetenv(&saved);
    WorldState state{bank, observe, services, SourcePhysicsContactImage::TitleUpdate15};
    state.load(c.abi);
    _mm_setcsr(c.mxcsr);
    policy = c.policy;
    call_log = &result.calls;
    if (candidate) result.admitted = native(state);
    else original(state);
    result.mxcsr = _mm_getcsr();
    result.abi = state.save();
    std::fesetenv(&saved);
    call_log = nullptr;
    trace_after = 0;
    activate_trace = {};
    return result;
}

template<class Original, class Native>
bool check(Word entry, unsigned n, Case &c, TotalsByKind &t, Original original, Native native,
           unsigned exhaustive = 16, Word service_offset = 6) {
    if (!n && !census_mode) {
        check_refusals(c, native);
        SourcePhysicsContactRecordObserver observe;
        SourcePhysicsWorldRuntimeServices services;
        WorldState state{c.memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(c.abi);
        state.active_mmx.emplace();
        if (native(state)) throw std::runtime_error("MMX state was admitted");
        Word pc{};
        const std::array sites{entry + service_offset};
        services.instruction = [](Word) {};
        auto &cursor = services.instruction_cursor;
        cursor.position = &pc;
        cursor.service_sites = sites;
        cursor.callback_type = &services.instruction.target_type();
        cursor.executor = std::this_thread::get_id();
        cursor.literal_service_sites = cursor.observation_only_stores = true;
        WorldState with_site{c.memory, observe, services, SourcePhysicsContactImage::TitleUpdate15};
        with_site.load(c.abi);
        if (native(with_site)) throw std::runtime_error("Required service site skipped");
    }
    auto compare = [&](Storage kind, std::size_t reject, bool must_fault) {
        Bank left(c.memory), right(c.memory, kind);
        left.reject = right.reject = reject;
        const auto a = execute(left, c, false, native, original, required_child);
        const auto b = execute(right, c, true, native, original, required_child);
        if (must_fault && a.fault.empty()) throw std::runtime_error("Missed injected fault");
        if (!match(entry, n, a, left, b, right)) return false;
        if (!must_fault && n < exhaustive && !a.fault.empty())
            throw std::runtime_error("Unexpected fixture failure: " + a.fault);
        ++t.total.compared;
        t.total.children += a.calls.size();
        t.total.stores += a.stores.size();
        t.total.faults += !a.fault.empty();
        t.fast_pages += kind == Storage::pages && right.log.size() < left.log.size();
        t.views += right.views;
        if (kind == Storage::ordered) t.ordered_accesses += left.log.size();
        return true;
    };
    if (!compare(Storage::ordered, 0, false)) return false;
    if (!compare(Storage::pages, 0, false) || !compare(Storage::view, 0, false)) return false;
    if (n >= exhaustive) return true;

    // Exercise every read, write, post-commit observer and child boundary
    // along these paths. This includes return-address pushes, pops and the
    // store between the FISTP conversion and the logical x87 pop.
    returns.clear();
    Bank sample(c.memory);
    const auto route = execute(sample, c, false, native, original, required_child);
    const auto child_returns = returns;
    for (std::size_t i = 0; i < sample.log.size(); ++i) {
        if (!compare(Storage::ordered, i + 1, true)) return false;
        if (std::get<0>(sample.log[i])) ++t.write_faults;
        else ++t.read_faults;
    }
    std::set<Word> sites;
    for (const auto &e : route.stores) sites.insert(e.instruction);
    for (Word site : sites) {
        c.reject_after_store_pc = site;
        if (!compare(Storage::view, 0, true)) return false;
        ++t.observer_faults;
    }
    c.reject_after_store_pc = 0;
    for (Word pc : child_returns) {
        reject_child = pc;
        if (!compare(Storage::pages, 0, true)) return false;
        ++t.child_faults;
    }
    reject_child = 0;
    if (!census_mode) {
        for (Word after : child_returns) {
            if (!t.resumed.insert(after).second) continue;
            for (unsigned change = 0; change < 3; ++change) {
                Bank left(c.memory), right(c.memory);
                auto a = switch_trace(left, c, original, native, false, after, change);
                auto b = switch_trace(right, c, original, native, true, after, change);
                if (!match(entry, n, a, left, b, right) || a.instructions.empty() ||
                    a.instructions.front() != after) return false;
            }
        }
        c.full_observation = true;
        const auto fallback = [&](WorldState &s) {
            if (native(s)) throw std::runtime_error("Instruction trace bypassed");
            original(s);
            return true;
        };
        Bank left(c.memory), right(c.memory);
        auto a = execute(left, c, false, fallback, original, required_child);
        auto b = execute(right, c, true, fallback, original, required_child);
        if (!match(entry, n, a, left, b, right) || a.instructions.empty()) return false;
        ++t.instruction_fallbacks;
        c.full_observation = false;
    }
    return true;
}
} // namespace movement_differential
