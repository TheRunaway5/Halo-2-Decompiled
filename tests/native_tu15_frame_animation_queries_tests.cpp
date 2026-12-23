// tools/validate_native_frame_animation_queries.py authenticates the
// query, manager and channel bodies and extracts the installed bindings.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_animation.hpp"
#include "physics/runtime/native_tu15_frame_animation_queries.hpp"
#include "halo2/source_weapon_animation_query_symbols_tu15.hpp"
#include <cstdio>
#include <cstring>
#include <random>
#include <string_view>

namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;
using Snapshot = native_object_tick_detail::Registers<WorldState>;
constexpr Word base = 0x64000000, table = base + 0x200, graph = base + 0x300;
constexpr Word inherited = base + 0x400, rows = base + 0x600, events = base + 0xb00;
constexpr Word manager = base + 0xc00, alternate = base + 0xd00, seeds = base + 0xe00;
constexpr Word clock_data = base + 0xe40, output = base + 0xf00, stack = base + 0x1100;
constexpr Word none = ~0u, one = 0x3f800000, graph_tag = 0xbeef0002;
constexpr Word current = 0x1ffff, chosen = 0x2ffff, transition = 0x3ffff, blend = 0x4ffff;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};
constexpr Word key = 0xa000014;
constexpr Word routines[]{0x1e58e0, 0x1d3660, 0x1d4f80, 0x1d5050, 0x1d5320};
using Event = std::array<std::int16_t, 2>;
using Events = std::array<Event, 8>;
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, graph, literal };
struct Case {
    Word entry = 0x1d5050, handle = current, flags = 2, activity = key;
    Word policy = 0x101, weight = one, frame = 0x41400000, base_transition = 0x5ffff;
    std::array<Word, 4> pass{transition, chosen, none, none};
    Events markers{{{7, 1}, {5, 2}, {5, 8}, {5, 14}, {6, 12}, {8, 12}, {5, 13}, {7, 11}}};
    Word event_count = 8, alias_index = 2, first_next = 0xffff, second_next = 3, third_next = 4;
    Word first_weight = 0x3e000000, second_weight = 0x3f400000;
    Word primary_seed = 0x12345678, secondary_seed = 0x51cc0011, random_unit = 0x37800080;
    Word epsilon = 0x38d1b717, scale = 0x3f80068e, limit = 0x3f7ff972, threshold = 0x3f0ccccd;
    Word options = 0x420, salt = 0x357a915b, csr = 0x1f80, control = 0x37f, depth = 1;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool miss{}, no_graph{}, alias{}, rebind{}, volatile_event{}, changed_draw{}, mutate_residence{};
    Word result() const {
        if (!alias) return output;
        return stack + (entry == 0x1d3660 ? 4 : entry == 0x1e58e0 ? 12 : 8);
    }
};
Snapshot capture(WorldState &s) {
    auto state = Snapshot::capture(s);
    state.fp.status = s.fp.word();
    return state;
}
struct Fault { Word cause; };
struct Access {
    Word pc, address, width;
    bool write;
    bool operator==(const Access &) const = default;
};
struct Child {
    Word target, pc, next;
    Snapshot before;
    bool operator==(const Child &other) const {
        return target == other.target && pc == other.pc && next == other.next && before.same(other.before);
    }
};

struct Bank : SourcePhysicsContactMemory {
    const Case &test;
    std::array<std::byte, 0x1200> data;
    mutable std::vector<Access> accesses;
    std::vector<SourcePhysicsContactRecordStore> writes;
    std::vector<Snapshot> observed;
    std::vector<Child> children;
    std::vector<Word> trace;
    SourcePhysicsWorldRuntimeServices services;
    bool tracing{}, second{};
    Word pc{}, failed{}, instructions{};
    mutable unsigned views{};
    Snapshot final{};

    static Word position(Word address, std::size_t size) {
        const auto end = std::uint64_t(address) + size;
        if (address >= base && end <= base + 0x1200) return address - base;
        if (address >= 0x46a0c8 && end <= 0x46a240) return address - 0x46a0c8;
        if (address >= 0x47c1b4 && end <= 0x47c1d8) return address - 0x47c1b4 + 0x180;
        if (size != 4) return none;
        switch (address) {
        case 0x4f3cd8: return 0x1a4;
        case 0x51df54: return 0x1a8;
        case 0x4f0414: return 0x1ac;
        default: return none;
        }
    }
    Word access(Word address, std::size_t size, bool write) const {
        accesses.push_back({pc, address, Word(size), write});
        const auto offset = position(address, size);
        if (accesses.size() == test.fail_access) throw Fault{1};
        if (offset == none) throw Fault{2};
        return offset;
    }
    void read(Word address, std::span<std::byte> bytes) const override {
        const auto offset = access(address, bytes.size(), false);
        if (test.volatile_event && pc == 0x1d52d3) {
            const auto value = std::int16_t(50);
            std::memcpy(bytes.data(), &value, 2);
        } else if (test.changed_draw && (pc == 0x1e599a || pc == 0x1e59b9)) {
            const auto value = 0x8000aabbu;
            std::memcpy(bytes.data(), &value, 4);
        } else std::memcpy(bytes.data(), data.data() + offset, bytes.size());
    }
    void write(Word address, std::span<const std::byte> bytes) override {
        const auto offset = access(address, bytes.size(), true);
        std::memcpy(data.data() + offset, bytes.data(), bytes.size());
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if (test.views == Views::none || (test.views == Views::stack && a >= stack - 0x200) ||
            (test.views == Views::graph && a >= base && a < stack - 0x200) ||
            (test.views == Views::literal && a < base)) return {};
        const auto offset = position(a, n);
        if (offset == none || n == 0) return {};
        if (test.views == Views::short_read) return std::span(data).subspan(offset, n - 1);
        ++views;
        return std::span(data).subspan(offset, n);
    }
    template<class T> void put(Word address, T value) {
        const auto i = position(address, sizeof value);
        if (i == ~0u) throw std::logic_error("invalid fixture write");
        std::memcpy(data.data() + i, &value, sizeof value);
    }
    Word peek(Word address) const {
        Word word;
        const auto i = position(address, 4);
        if (i == ~0u) throw std::logic_error("invalid fixture read");
        std::memcpy(&word, data.data() + i, 4);
        return word;
    }
    explicit Bank(const Case &input) : test(input) {
        data.fill(std::byte{0xa5});
        put(0x46a0c8, 0x4f800000u);
        put(0x46a0d0, one);
        put(0x46a0e8, 0u);
        put(0x46a0ec, test.epsilon);
        put(0x46a160, test.random_unit);
        put(0x46a184, test.scale);
        put(0x46a188, test.limit);
        put(0x46a20c, 0x41f00000u);
        put(0x46a234, test.threshold);
        put(0x47c1b4, std::array<Word, 9>{test.policy, key, 0xa000521, 0x9000015, 0x9000522,
                                       0x9000016, 0x9000523, 0xa000017, 0xa000524});
        put(0x4f0414, table);
        put(0x51df54, clock_data);
        put(clock_data + 4, 0x3d088889u);
        put(0x4f3cd8, seeds);
        put(seeds, test.primary_seed);
        put(seeds + 4, test.secondary_seed);
        put(table + 2 * 16 + 8, test.no_graph ? 0u : graph);
        put(graph + 0x30, rows);
        put(graph + 0x4c, 1u);
        put(graph + 0x50, inherited);
        put(inherited + 4, graph_tag);
        put(events, test.markers);
        for (Word n = 0; n < 8; ++n) {
            const Word row = rows + n * 0x6c;
            put(row + 0x14, std::uint16_t(20));
            put(row + 0x18, std::uint8_t(0));
            put(row + 0x1c, n == 2 ? test.first_weight : n == 3 ? test.second_weight : one);
            put(row + 0x30, std::uint16_t(n == 1 ? test.alias_index : 0xffff));
            put(row + 0x32, std::uint16_t(n == 1 ? test.first_next :
                                     n == 2 ? test.second_next : n == 3 ? test.third_next : 0xffff));
            put(row + 0x4c, test.event_count);
            put(row + 0x50, events);
        }
        for (Word owner : {manager, alternate}) {
            put(owner, graph_tag);
            put(owner + 4, test.handle);
            put(owner + 0x1c, test.frame);
            put(owner + 0x20, graph_tag);
            put(owner + 0x24, blend);
            put(owner + 0x40, none);
            put(owner + 0x44, none);
            put(owner + 0x68, graph_tag);
            put(owner + 0x6c, test.flags);
            put(owner + 0x70, std::array<Word, 4>{owner, 0x9000002, 0x7000003, test.activity});
            put(owner + 0x80, test.weight);
        }
        put(stack, 0x169a56u);
        switch (test.entry) {
        case 0x1e58e0: put(stack + 4, std::array<Word, 4>{graph, test.result(), test.handle, test.flags}); break;
        case 0x1d3660: put(stack + 4, test.handle); break;
        case 0x1d4f80: put(stack + 4, std::array<Word, 5>{manager, 0x111, 0x222, 0x333, output + 8}); break;
        case 0x1d5050: put(stack + 4, std::array<Word, 4>{test.result(), 0x111, 0x222, output + 8}); break;
        case 0x1d5320: put(stack + 4, std::array<Word, 5>{0x111, 0x222, 0x333, test.options, 0x1d}); break;
        }
    }
    void install_replacement() {
        services.instruction = [this](Word site) { trace.push_back(pc = site); };
    }
    void run(bool native);
};

Bank &storage(WorldState &s) { return static_cast<Bank &>(s.memory); }
void returned(WorldState &s, unsigned bytes) { s.pop(); s.gp[4] += bytes; }

void service_1e5c80(WorldState &s) {
    auto &m = storage(s);
    if (m.test.mutate_residence && m.peek(s.gp[4]) == 0x1e5a27) s.gp[6] = 0x6ffff;
    returned(s, 4);
}
void service_1cec60(WorldState &s) { returned(s, 0); }
void service_1d62c0(WorldState &s) { returned(s, 0); }
void service_1d6430(WorldState &s) { returned(s, 12); }
void service_e8d50(WorldState &s) { s.set(0, 0, 1, 0); returned(s, 0); }
void service_1d46a0(WorldState &s) {
    auto &m = storage(s);
    const auto sp = s.gp[4];
    const auto handle = m.peek(sp) == 0x1d53c9 ? chosen : blend;
    m.put(m.peek(sp + 24), handle);
    m.put(s.gp[1], std::array<Word, 4>{m.peek(sp + 4), m.peek(sp + 8), m.peek(sp + 12), m.peek(sp + 16)});
    s.gp[0] = (m.test.salt & ~255u) | !m.test.miss;
    s.gp[1] ^= m.test.salt;
    s.gp[2] = ~m.test.salt;
    s.flags.load(m.test.salt);
    returned(s, 24);
}
void service_1e4b70(WorldState &s) {
    auto &m = storage(s);
    const auto sp = s.gp[4];
    const auto pass = m.peek(sp + 48);
    s.gp[0] = m.peek(sp + 8);
    m.put(s.gp[0], pass ? m.test.pass.at(pass - 1) : m.test.base_transition);
    if (!pass && m.test.rebind) s.gp[3] = alternate;
    s.gp[1] ^= m.test.salt;
    s.gp[2] = ~m.test.salt;
    s.flags.load(m.test.salt);
    returned(s, 48);
}
void call(WorldState &s, Word target, void (*function)(WorldState &)) {
    auto &bank = storage(s);
    const auto next = bank.peek(s.gp[4]);
    bank.children.push_back({target, next - 5, next, capture(s)});
    const auto &c = bank.test;
    if (next == c.stop_child) throw Fault{3};
    function(s);
    if (next == c.trace_after) bank.tracing = true;
    if (next == c.replace_after) bank.install_replacement();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (target != 0xe8d50 || site != 0x1d543d || tail) throw std::logic_error("wrong transition dispatch");
    call(s, target, service_e8d50);
}

#include "animation_queries_fixture.inc"

void Bank::run(bool use_native) {
    tracing = test.observe == Observe::first_trace;
    second = test.observe == Observe::second_trace;
    const bool plain = test.observe == Observe::plain;
    services.instruction = [this, plain](Word site) {
        ++instructions;
        pc = site;
        if (tracing || second || plain) trace.push_back(site);
    };
    if (!plain) {
        services.instruction_cursor = {&pc, &tracing, &second, sites, std::this_thread::get_id(),
            &services.instruction.target_type(), true, test.observe != Observe::arbitrary_store};
    }
    WorldState *state{};
    SourcePhysicsContactRecordObserver observer = [this, &state](const SourcePhysicsContactRecordStore &event) {
        writes.push_back(event);
        observed.push_back(capture(*state));
        if (writes.size() == test.reject_store) throw Fault{4};
    };
    if (test.observe == Observe::silent) { observer = {}; services.instruction = {}; }
    const auto image = test.observe == Observe::other_image ? SourcePhysicsContactImage::MapPack11 :
        SourcePhysicsContactImage::TitleUpdate15;
    WorldState s{*this, observer, services, image};
    state = &s;
    if (test.observe == Observe::stale) install_replacement();
    s.gp = {test.activity, test.activity, 0x43033741, manager, stack, 0x74363232, test.result(), manager};
    if (test.entry == 0x1d4f80) s.gp[3] = test.result();
    if (test.entry == 0x1d5320) s.gp[1] = manager;
    s.fs_base = 0x71fef010;
    s.other_flags = 0x402;
    s.flags.load(test.salt);
    s.fp = {};
    if (test.observe == Observe::mmx) s.begin_mmx();
    else for (unsigned i = 0; i < test.depth; ++i) s.fp.push(i + 1.25L);
    s.fp.status = 0x200;
    std::memset(s.xmm, int(test.salt & 255), sizeof s.xmm);
    std::uint16_t saved, mode = test.control;
    asm volatile("fnstcw %0\n\tfldcw %1":"=m"(saved):"m"(mode):"memory");
    source_load_x87_exception_flags(0);
    _mm_setcsr(test.csr);
    try {
        switch (test.entry) {
        case 0x1e58e0: (use_native ? native::body_1e58e0 : original::body_1e58e0)(s); break;
        case 0x1d3660: (use_native ? native::body_1d3660 : original::body_1d3660)(s); break;
        case 0x1d4f80: (use_native ? native::body_1d4f80 : original::body_1d4f80)(s); break;
        case 0x1d5050: (use_native ? native::body_1d5050 : original::body_1d5050)(s); break;
        case 0x1d5320: (use_native ? native::body_1d5320 : original::body_1d5320)(s); break;
        default: throw std::logic_error("unknown query");
        }
    } catch (Fault e) {
        failed = e.cause;
    } catch (const std::runtime_error &e) {
        if (std::string_view(e.what()) != "Required original solver x87 stack-fault owner unavailable") throw;
        failed = 5;
    }
    final = capture(s);
    source_load_x87_exception_flags(0);
    asm volatile("fldcw %0"::"m"(saved):"memory");
    _mm_setcsr(0x1f80);
}

struct Counts {
    unsigned total{}, faults{}, stops{}, rejected{}, views{}, activated{}, observed{};
    unsigned draws{}, manager{}, pass_queries{}, stack_faults{};
};
Counts counts;
bool reference{};
void diff(const Snapshot &a, const Snapshot &b) {
    for (unsigned i = 0; i != 8; ++i) if (a.gp[i] != b.gp[i])
        std::fprintf(stderr, "GP %u %x/%x\n", i, a.gp[i], b.gp[i]);
    for (unsigned i = 0; i != 32; ++i) if (a.xmm[i] != b.xmm[i])
        std::fprintf(stderr, "XMM %u.%u %x/%x\n", i / 4, i % 4, a.xmm[i], b.xmm[i]);
    std::fprintf(stderr, "flags %x/%x, MXCSR %x/%x\n", a.flags.bits(), b.flags.bits(), a.mxcsr, b.mxcsr);
}
[[noreturn]] void mismatch(const char *reason, const Bank &a, const Bank &b) {
    std::fprintf(stderr, "animation query mismatch %s, case %u, entry %x, salt %x, stop %u, "
        "cursor %x/%x, faults %u/%u\n", reason, counts.total, a.test.entry, a.test.salt,
        a.test.fail_access, a.pc, b.pc, a.failed, b.failed);
    diff(a.final, b.final);
    std::exit(1);
}
struct Size { unsigned accesses, stores; };
Size check(const Case &test, std::optional<Word> expected = {}) {
    Bank a{test}, b{test};
    a.run(false);
    b.run(true);
    ++counts.total;
    if (a.failed != b.failed || a.pc != b.pc) mismatch("fault or cursor", a, b);
    if (!a.final.same(b.final)) mismatch("registers", a, b);
    if (a.data != b.data || a.writes != b.writes) mismatch("stores", a, b);
    for (std::size_t i = 0; i < a.observed.size(); ++i) {
        if (!a.observed[i].same(b.observed[i])) {
            std::fprintf(stderr, "observer index %zu\n", i);
            diff(a.observed[i], b.observed[i]);
            mismatch("observer registers", a, b);
        }
    }
    if (a.children != b.children) {
        for (std::size_t i = 0; i < std::min(a.children.size(), b.children.size()); ++i) {
            if (a.children[i] == b.children[i]) continue;
            std::fprintf(stderr, "child next %x/%x\n", a.children[i].next, b.children[i].next);
            diff(a.children[i].before, b.children[i].before);
            break;
        }
        mismatch("child", a, b);
    }
    if (a.trace != b.trace) mismatch("trace", a, b);
    if (!b.views && a.accesses != b.accesses) mismatch("access order", a, b);
    if ((test.observe != Observe::live && test.observe != Observe::silent && b.views) ||
        (reference && b.views)) mismatch("unsupported admission", a, b);
    if (expected && (a.failed || a.peek(test.result()) != *expected)) {
        std::fprintf(stderr, "output %x, expected %x\n", a.peek(test.result()), *expected);
        mismatch("fixture outcome", a, b);
    }
    if (test.fail_access || test.reject_store || test.stop_child || test.depth == 8) {
        if (!a.failed) mismatch("requested fault absent", a, b);
    } else if (a.failed) mismatch("unexpected fault", a, b);
    if (test.trace_after || test.replace_after) {
        if (a.trace.empty() || a.trace.front() != (test.trace_after | test.replace_after))
            mismatch("continuation", a, b);
        ++counts.activated;
    }
    for (const auto &child : a.children) if (child.next == 0x1d51ef) ++counts.pass_queries;
    if (a.peek(seeds) != test.primary_seed || a.peek(seeds + 4) != test.secondary_seed) ++counts.draws;
    counts.manager += test.entry == 0x1d5320;
    counts.observed += a.observed.size();
    counts.views += b.views;
    counts.faults += a.failed != 0;
    counts.stops += a.failed == 3;
    counts.rejected += a.failed == 4;
    counts.stack_faults += a.failed == 5;
    return {unsigned(a.accesses.size()), unsigned(a.writes.size())};
}

void prefixes(Case path) {
    path.views = Views::none;
    const auto size = check(path);
    for (unsigned i = 1; i <= size.accesses; ++i) {
        auto fail = path;
        fail.fail_access = i;
        check(fail);
    }
    for (unsigned i = 1; i <= size.stores; ++i) {
        auto fail = path;
        fail.reject_store = i;
        check(fail);
    }
}
void directed() {
    check({}, transition);
    check({.policy = 1}, none);
    check({.handle = none}, 0x5ffff);
    check({.pass = {}}, 0);
    check({.pass = {none, none, none, none}}, 0x5ffff);
    check({.base_transition = none, .pass = {none, none, none, none}}, none);
    check({.event_count = 0}, 0x5ffff);
    check({.event_count = none}, 0x5ffff);
    check({.rebind = true}, transition);
    check({.views = Views::none, .volatile_event = true}, chosen);
    check({.entry = 0x1d4f80}, blend);
    check({.entry = 0x1d4f80, .miss = true}, none);
    check({.entry = 0x1d4f80, .policy = 0x100}, none);
    check({.entry = 0x1d4f80, .activity = none}, none);
    check({.entry = 0x1d3660, .handle = 0xffff1234}, 0xffff1234);
    check({.entry = 0x1d3660, .no_graph = true}, current);
    check({.entry = 0x1d3660, .mutate_residence = true}, 0x6ffff);
    check({.entry = 0x1e58e0, .handle = none}, none);
    check({.entry = 0x1e58e0, .alias_index = 0xffff}, current);
    check({.entry = 0x1e58e0, .second_next = 0xffff}, chosen);
    check({.entry = 0x1e58e0, .first_weight = one}, chosen);
    check({.entry = 0x1e58e0, .first_weight = 0x7fc12345}, chosen);
    check({.entry = 0x1e58e0, .first_weight = 0, .second_weight = 0}, blend);
    check({.entry = 0x1e58e0, .depth = 8});
    // FILD re-reads the spill. The sign check still uses the positive
    // high half of the seed, so an altered negative draw selects alias 2.
    check({.entry = 0x1e58e0, .views = Views::none, .changed_draw = true}, chosen);
    for (Word entry : routines) {
        for (auto obs : {Observe::plain, Observe::first_trace, Observe::second_trace,
             Observe::arbitrary_store, Observe::stale, Observe::other_image, Observe::mmx, Observe::silent})
            check({.entry = entry, .observe = obs});
        for (auto views : {Views::none, Views::short_read, Views::graph, Views::literal, Views::stack})
            check({.entry = entry, .views = views});
        check({.entry = entry, .alias = true});
        prefixes({.entry = entry});
    }
    for (const auto &[entry, next] : std::array{
        std::pair{0x1d3660u, 0x1d36a2u}, std::pair{0x1d4f80u, 0x1d4fe9u},
        std::pair{0x1d5050u, 0x1d513du}, std::pair{0x1d5050u, 0x1d5176u},
        std::pair{0x1d5050u, 0x1d51efu}, std::pair{0x1d5050u, 0x1d5239u},
        std::pair{0x1e58e0u, 0x1e5908u}, std::pair{0x1e58e0u, 0x1e5930u},
        std::pair{0x1e58e0u, 0x1e5940u}, std::pair{0x1e58e0u, 0x1e5a27u},
        std::pair{0x1d5320u, 0x1e5908u}, std::pair{0x1d5320u, 0x1d51efu}}) {
        const Word handle = next == 0x1e5930 ? 0x10000 : current;
        check({.entry = entry, .handle = handle, .trace_after = next});
        check({.entry = entry, .handle = handle, .replace_after = next});
        check({.entry = entry, .handle = handle, .stop_child = next});
    }
    prefixes({.entry = 0x1e58e0, .handle = 0x10000, .flags = 0, .changed_draw = true});
    prefixes({.entry = 0x1e58e0, .handle = none});
    prefixes({.entry = 0x1d4f80, .miss = true});
    prefixes({.entry = 0x1d4f80, .activity = none});
    prefixes({.entry = 0x1d4f80, .policy = 0x100});
    prefixes({.entry = 0x1d5050, .base_transition = none, .volatile_event = true});
    prefixes({.entry = 0x1d5050, .base_transition = none, .event_count = 1});
    prefixes({.entry = 0x1d5050, .policy = 0});
    prefixes({.entry = 0x1d3660, .no_graph = true});
    check({.weight = 0x7fc12345, .epsilon = 0xffc54321, .scale = 0x7fc56789});
    for (Word value : {0u, 1u, 0x80000000u, 0xbf800000u, 0x413fffffu, 0x41400000u, 0x41400001u,
                       0x7f7fffffu, 0xff800000u, 0x7f800000u, 0x7fc12345u, 0xff801234u})
        check({.weight = value, .frame = value});
}

void random_queries(unsigned count) {
    std::mt19937 random(0x1d5050);
    constexpr Word special[]{0, 0x80000000, one, 0xbf800000, 0x3f000000, 0x3fffffff, 1, 0x80000001,
        0x007fffff, 0x00800000, 0x7f7fffff, 0xff800000, 0x7f800000, 0x7f800001, 0x7fc12345, 0xffcabcde};
    auto number = [&]() -> Word { return random() & 1 ? special[random() & 15] : random(); };
    constexpr Word precision[]{0, 0x200, 0x300};
    for (unsigned n = 0; n < count; ++n) {
        Case c;
        c.entry = routines[n % 5];
        c.flags = random();
        c.salt = random();
        c.csr = 0x1f80u | (random() & 0xe07fu);
        c.control = 0x7f | precision[random() % 3] | (random() & 0xc00);
        c.depth = random() & 7;
        c.handle = n % 3 == 0 ? 0x10000 : n % 7 == 0 ? none : current;
        c.weight = number();
        c.frame = n % 4 ? number() : 0x41400000;
        if (n % 11 == 0) c.scale = number();
        if (n % 13 == 0) c.epsilon = number();
        if (n % 17 == 0) c.threshold = number();
        if (n % 19 == 0) c.limit = number();
        if (n % 23 == 0) c.random_unit = number();
        if (n % 2 == 0) c.first_weight = number();
        if (n % 3 == 0) c.second_weight = number();
        if (n % 8 == 0) c.alias_index = 0xffff;
        if (n % 4 == 0) c.first_next = 2;
        if (n % 9 == 0) c.second_next = 0xffff;
        if (n % 6 == 0) c.third_next = 0xffff;
        c.primary_seed = random();
        c.secondary_seed = random();
        if (n % 3 == 0) c.policy = random() & 0x101;
        if (n % 6 == 0) c.activity = random();
        if (n % 13 == 0) c.activity = 0xa000017;
        if (n % 8 == 0) c.base_transition = none;
        c.options = random() & ~0x18u;
        for (auto &candidate : c.pass) if (random() & 1) candidate = (random() % 5 + 1) * 0x10000u + 0xffff;
        c.event_count = random() % 9;
        for (auto &event : c.markers) event = {std::int16_t(5 + (random() & 3)), std::int16_t(random() % 22)};
        c.alias = n % 11 == 0;
        c.rebind = n % 7 == 0;
        c.miss = n % 17 == 0;
        c.views = Views(random() % 6);
        check(c);
    }
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    reference = std::string_view(argv[2]) == "reference";
    directed();
    random_queries(std::stoul(argv[1]));
    if (!reference && !counts.views) throw std::runtime_error("no ordinary query views");
    if (!counts.draws || !counts.pass_queries || !counts.stack_faults || counts.activated != 24 || counts.stops != 12)
        throw std::runtime_error("missing event, callback, x87 or variant coverage");
    if (std::string_view(argv[2]) == "verify") {
        const auto &stats = native_frame_animation_queries::summary();
        if (!stats.calls || !stats.resumed || !stats.children || !native_frame_animation::summary().calls)
            throw std::runtime_error("verification incomplete");
    }
    std::printf("{\"cases\":%u,\"faults\":%u,\"child_stops\":%u,\"store_rejections\":%u,"
                "\"views\":%u,\"trace_activations\":%u,\"observer_snapshots\":%u,"
                "\"variant_draws\":%u,\"event_queries\":%u,\"manager\":%u,\"stack_faults\":%u}\n",
        counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
        counts.observed, counts.draws, counts.pass_queries, counts.manager, counts.stack_faults);
}
