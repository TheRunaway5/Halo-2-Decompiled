// Built by tools/validate_native_frame_control_projection.py. Each side runs
// the same child scripts against the installed ABI, including normalization and
// virtual calls, mutation, visible faults and mid-call service changes.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_control_projection.hpp"
#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string_view>

namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;
using Snapshot = native_object_tick_detail::Registers<WorldState>;
using Vec = std::array<Word, 3>;
constexpr Word base = 0x64000000, list = base + 0x100, context = base + 0x200;
constexpr Word players = base + 0x500, game = base + 0x1000, session = base + 0x2400;
constexpr Word lookup = base + 0x2500, headers = base + 0x2600, object = base + 0x2700;
constexpr Word descriptor = base + 0x4900, axis = base + 0x4a00, forward = base + 0x4b00;
constexpr Word movement = base + 0x4c00, output = base + 0x4d00, choice = base + 0x4e00;
constexpr Word stack = base + 0x5a00, none = ~0u, player_id = 0xf0010000, unit_id = 0xb0010000;
constexpr Word one = 0x3f800000, half = 0x3f000000, sites[]{0x38846e, 0x21f590, 0x33b595};
constexpr Word entries[]{0xe8a30, 0xe8f10, 0x13b590, 0x14f8f0};
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_players };

struct Case {
    Word entry = 0xe8a30, salt = 0xaa72839b, csr = 0x1f80, cw = 0x27f, depth = 1;
    Vec axis{one, 0, 0}, forward{one, 0, 0}, movement{0, one, 0};
    Vec side{0, one, 0}, up{0, 0, one};
    Word length = one, action = 36, mask = 0xffffffff, offset = 0x380;
    Word cluster_source = 1, cluster = 2, selected_flags = 0x100;
    Word requested = 1, count{}, active = 4, waiting = 1, flags = 1, units = 3, parent = 2;
    Word blocked{}, freeze{}, status{}, group_count = 4;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool missing{}, spatial{}, no_axis{}, no_vector{}, use_image{}, disabled{}, nested{}, overwrite{}, clobber{}, alias{};
    std::uint64_t answers{};
    bool yes(Word next_pc) const { return answers & (std::uint64_t{1} << ((next_pc >> 1) & 63)); }
};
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
    std::array<std::byte, 0x7000> data;
    std::unique_ptr<SourceDirectPageIndex> direct;
    mutable std::vector<Access> accesses;
    std::vector<SourcePhysicsContactRecordStore> writes;
    std::vector<Snapshot> observed;
    std::vector<Child> children;
    std::vector<Word> trace;
    SourcePhysicsWorldRuntimeServices services;
    bool tracing{}, second{};
    Word pc{}, failed{}, hardware{}, current{}, nested{};
    mutable unsigned views{};
    Snapshot final{};

    static Word position(Word address, std::size_t size) {
        const auto end = std::uint64_t(address) + size;
        if (address >= base && end <= base + 0x6000) return address - base;
        if (address >= 0x44ab00 && end <= 0x44ad00) return 0x6000 + address - 0x44ab00;
        if (address >= 0x473d28 && end <= 0x473f28) return 0x6200 + address - 0x473d28;
        constexpr Word external[]{0x4f54f4, 0x4f3218, 0x51df50, 0x4f54f0, 0x4ecbd0, 0x474d04, 0x474d10,
                                  0x456918, 0x46a0cc, 0x46a0d0, 0x46a0ec, 0x46a194, 0x46a240};
        if (size <= 4)
            for (Word i = 0; i < std::size(external); ++i)
                if (address == external[i]) return 0x6400 + i * 4;
        return none;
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
        std::memcpy(bytes.data(), data.data() + offset, bytes.size());
    }
    void write(Word address, std::span<const std::byte> bytes) override {
        const auto offset = access(address, bytes.size(), true);
        std::memcpy(data.data() + offset, bytes.data(), bytes.size());
        if (test.overwrite && pc == 0xe8b03) put(movement, test.salt);
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if (test.views == Views::none || (test.views == Views::stack && a >= stack - 512) ||
            (test.views == Views::no_players && a >= list && a < stack)) return {};
        const auto offset = position(a, n);
        if (offset == none || n == 0) return {};
        if (test.views == Views::short_read) return std::span(data).subspan(offset, n - 1);
        ++views;
        return std::span(data).subspan(offset, n);
    }
    template<class T> void put(Word address, T value) {
        const auto i = position(address, sizeof value);
        if (i == ~0u) {
            std::fprintf(stderr, "invalid fixture write at %x size %zu, caller %x, entry %x\n",
                         address, sizeof value, pc, test.entry);
            throw std::logic_error("invalid fixture write");
        }
        std::memcpy(data.data() + i, &value, sizeof value);
    }
    Word peek(Word address) const {
        Word word;
        const auto i = position(address, 4);
        if (i == ~0u) throw std::logic_error("invalid fixture read");
        std::memcpy(&word, data.data() + i, 4);
        return word;
    }
    explicit Bank(const Case &input);
    void install_replacement() {
        services.instruction = [this](Word site) { trace.push_back(pc = site); };
    }
    void run(bool native);
};


void service(WorldState &s, Word target, Word site, Word cleanup);
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("unexpected control tail call");
    if (site == 0xe8f41) return service(s, target, site, 8);
    switch (target) {
    case 0x16ea60: case 0xbcfb0: return service(s, target, site, 0);
    case 0xbcdf0: return service(s, target, site, 4);
    default: throw std::logic_error("unexpected control dispatch");
    }
}

#include "control_fixture.inc"

void service(WorldState &s, Word target, Word site, Word cleanup) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto next = bank.peek(s.gp[4]);
    const Word return_site = next - (next == 0xe8f43 ? 2 : 5);
    if (site && return_site != site) throw std::logic_error("wrong control return");
    bank.children.push_back({target, return_site, next, Snapshot::capture(s)});
    const auto &test = bank.test;
    if (next == test.stop_child) throw Fault{3};
    if (test.nested && (target == 0x30bd0 || target == 0x122b60)) {
        ++bank.nested;
        return target == 0x30bd0 ? normalize_30bd0(s) : normalize_122b60(s);
    }
    Word answer = (test.salt & 0xffff0000) | Word(test.yes(next));
    if (target == 0x16ea60) {
        answer = s.gp[2] < test.active ? s.gp[2] : none;
    } else if (target == 0x6ca40) {
        bool active = bank.current < test.group_count;
        if (active) {
            bank.put(s.gp[6], players + bank.current * 0x21c);
            bank.put(s.gp[6] + 8, player_id + bank.current);
            bank.put(s.gp[6] + 12, bank.current++);
        }
        answer = active;
    } else if (target == 0xbcdf0) {
        answer = test.disabled ? 0 : object + (s.gp[0] & 0xffff) * 0x400;
        if (test.overwrite && next == 0x13b5bf) bank.put(game + 0x11fc, unit_id + 1);
    } else if (target == 0xbcfb0) {
        answer = s.gp[1];
    } else if (site == 0xe8f41 && test.overwrite) {
        bank.put(s.gp[6] + 4 + test.action / 32 * 4, test.salt);
    } else if (target == 0x30bd0 && test.overwrite) {
        bank.put(s.gp[0], test.side);
        bank.put(stack + 4, Word(!test.spatial));
    }
    s.gp[0] = answer;
    if (test.clobber) {
        s.gp[1] = test.salt;
        s.gp[2] = ~test.salt;
        s.flags.load(test.salt);
        std::memset(s.xmm, int(test.salt >> 24), sizeof s.xmm);
    }
    if (target == 0x30bd0) s.xmm[0] = native_frame_player::scalar(test.length);
    s.pop();
    s.gp[4] += cleanup;
    if (next == test.trace_after) bank.tracing = true;
    if (next == test.replace_after) bank.install_replacement();
}

Bank::Bank(const Case &input) : test(input) {
    data.fill(std::byte{});
    if (test.views == Views::ordinary_page) {
        direct = std::make_unique<SourceDirectPageIndex>();
        auto &block = direct->blocks[base >> 22];
        block = std::make_unique<SourceDirectPageIndex::Block>();
        for (Word i = 0; i < 6; ++i) (*block)[i] = {data.data() + i * 4096, true};
        direct_pages_ = direct.get();
    }
    for (auto [at, bits] : constants) put(at, bits);
    put(0x4f54f4, list);
    put(list + 0x20, 4u);
    put(list + 0x24, 0x21cu);
    put(list + 0x44, players);
    put(0x4f3218, game);
    put(game + 0x1121, std::uint8_t(test.freeze));
    put(game + 0x11fa, std::uint16_t(test.cluster_source));
    put(game + 0x11fc, unit_id);
    put(0x4f54f0, context);
    put(context + 0x9e, std::uint8_t(test.requested));
    put(context + 0x9f, std::uint8_t(test.waiting));
    put(context + 0xa0, test.count);
    put(0x51df50, test.missing ? 0u : session);
    put(session + 5, std::uint8_t(test.status));
    put(0x4ecbd0, lookup);
    put(lookup + 0x44, headers);
    for (Word i = 0; i < 5; ++i) {
        const Word p = players + 0x21c * i;
        put(p, std::uint16_t(0xf001));
        put(p + 2, std::uint16_t(test.flags));
        put(p + 0x2c, test.units & (1u << i) ? unit_id + i : none);
        const Word current = object + i * 0x400;
        put(headers + i * 12 + 8, current);
        put(current + 4, test.selected_flags);
        put(current + 0x14, test.parent & (1u << i) && i < 4 ? unit_id + i + 1 : none);
        put(current + 0x2c, std::uint16_t(test.cluster + i));
        put(current + 0x30, test.axis);
        put(current + 0x34c, std::uint8_t(test.blocked));
    }
    put(object + 0x346, std::uint16_t(test.offset));
    put(object + std::uint32_t(std::int32_t(std::int16_t(test.offset))) + 4 + test.action / 32 * 4, test.mask);
    put(0x473d28 + test.action * 4, descriptor);
    put(descriptor + 12, test.disabled ? 0u : 0x123abcu);
    put(axis, test.axis);
    put(forward, test.forward);
    put(movement, test.movement);
    if (!test.use_image) {
        put(0x44abec, test.side);
        put(0x44ac40, test.up);
    }
    put(stack, 0x152ecau);
    put(stack + 4, Word(test.spatial));
    put(stack + 8, test.no_vector ? 0u : test.alias ? movement + 4 : output);
    put(stack + 12, test.no_axis ? 0u : test.alias ? stack - 48 : choice);
}

void Bank::run(bool use_native) {
    tracing = test.observe == Observe::first_trace;
    second = test.observe == Observe::second_trace;
    const bool plain = test.observe == Observe::plain;
    services.instruction = [this, plain](Word site) {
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
        observed.push_back(Snapshot::capture(*state));
        if (writes.size() == test.reject_store) throw Fault{4};
    };
    if (test.observe == Observe::silent) { observer = {}; services.instruction = {}; }
    const auto image = test.observe == Observe::other_image ? SourcePhysicsContactImage::MapPack11 :
        SourcePhysicsContactImage::TitleUpdate15;
    WorldState s{*this, observer, services, image};
    state = &s;
    if (test.observe == Observe::stale) install_replacement();
    s.gp = {axis, unit_id, test.salt, ~test.salt, stack, 0xdd58c9e7, movement, forward};
    if (test.entry == 0xe8f10) s.gp[7] = test.action;
    s.fs_base = 0x71fef010;
    s.other_flags = 2;
    s.flags.load(test.salt);
    s.fp = {};
    if (test.observe == Observe::mmx) s.begin_mmx();
    else for (Word i = 0; i < test.depth; ++i) s.fp.push(1.25L + i);
    std::memset(s.xmm, int(test.salt & 255), sizeof s.xmm);
    const std::uint16_t control = test.cw;
    std::uint16_t previous;
    asm volatile("fnstcw %0\n\tfnclex\n\tfldcw %1":"=m"(previous):"m"(control):"memory");
    _mm_setcsr(test.csr);
    try {
        (use_native ? native::run : original::run)(s, test.entry);
    } catch (Fault e) { failed = e.cause; }
    catch (const std::runtime_error &error) {
        if (std::string_view(error.what()) != "Required original solver x87 stack-fault owner unavailable") throw;
        failed = 5;
    }
    final = Snapshot::capture(s);
    if (s.active_mmx.has_value() != (test.observe == Observe::mmx))
        throw std::logic_error("Unexpected MMX state");
    hardware = source_x87_exception_flags();
    _mm_setcsr(0x1f80);
    asm volatile("fnclex\n\tfldcw %0"::"m"(previous):"memory");
}

struct Counts {
    unsigned total{}, faults{}, stops{}, rejected{}, views{}, activated{}, observed{};
    unsigned nested{}, action{}, cluster{}, units{}, children{}, axes[4]{};
};
std::map<Word, Case> reached;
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
    std::fprintf(stderr, "control projection mismatch %s, entry %x, case %u, flags %x, salt %x, stop %u, "
        "cursor %x/%x, faults %u/%u\n", reason, a.test.entry, counts.total, a.test.flags, a.test.salt,
        a.test.fail_access, a.pc, b.pc, a.failed, b.failed);
    diff(a.final, b.final);
    std::exit(1);
}
void compare(const Bank &a, const Bank &b) {
    const auto &test = a.test;
    if (a.failed != b.failed || a.pc != b.pc) mismatch("fault or cursor", a, b);
    if (a.hardware != b.hardware) {
        std::fprintf(stderr, "x87 %x/%x\n", a.hardware, b.hardware);
        mismatch("hardware flags", a, b);
    }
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
    if (a.nested != b.nested || a.trace != b.trace) mismatch("trace", a, b);
    if (!b.views && a.accesses != b.accesses) mismatch("access order", a, b);
    if ((test.observe != Observe::live && test.observe != Observe::silent && b.views) ||
        (reference && b.views)) mismatch("unsupported admission", a, b);
}

struct Size { unsigned accesses, stores; };
Size check(const Case &test, Word expected = 0) {
    Bank a{test}, b{test};
    a.run(false);
    b.run(true);
    ++counts.total;
    compare(a, b);
    if (a.failed != expected) mismatch("fixture outcome", a, b);
    if (!expected && a.final.gp[4] != stack + 4 + (test.entry == 0xe8a30 ? 12 : 0))
        mismatch("caller stack", a, b);
    if (test.trace_after || test.replace_after) {
        if (a.trace.empty() || a.trace.front() != (test.trace_after | test.replace_after))
            mismatch("continuation", a, b);
        ++counts.activated;
    }
    counts.faults += bool(a.failed);
    counts.stops += a.failed == 3;
    counts.rejected += a.failed == 4;
    counts.observed += a.observed.size();
    counts.views += b.views;
    if (!a.failed) {
        for (const auto &child : a.children) {
            if (test.observe == Observe::live && !test.trace_after && !test.replace_after)
                reached.try_emplace(child.next, test);
            ++counts.children;
        }
        counts.nested += a.nested;
        for (const auto &event : a.writes) {
            if (event.instruction == 0xe8d27 && !test.alias) ++counts.axes[a.peek(choice) & 3];
            counts.action += event.instruction == 0xe8f60;
            counts.units += event.instruction == 0x14fa97;
        }
        counts.cluster += test.entry == 0x13b590 && (a.final.gp[0] & 0xffff) != 0xffff;
    }
    return {unsigned(a.accesses.size()), unsigned(a.writes.size())};
}

void exercise(Case test, bool faults = true) {
    for (auto views : {Views::all, Views::none, Views::short_read, Views::ordinary_page, Views::stack, Views::no_players}) {
        test.views = views;
        check(test);
    }
    test.views = Views::all;
    for (auto observe : {Observe::plain, Observe::first_trace, Observe::second_trace, Observe::arbitrary_store,
                         Observe::silent, Observe::stale, Observe::other_image, Observe::mmx}) {
        test.observe = observe;
        check(test);
    }
    if (!faults) return;
    test.views = Views::none;
    test.observe = Observe::live;
    auto size = check(test);
    for (Word i = 1; i <= size.accesses; ++i) {
        test.fail_access = i;
        check(test, 1);
    }
    test.fail_access = 0;
    test.views = Views::all;
    for (Word i = 1; i <= size.stores; ++i) {
        test.reject_store = i;
        check(test, 4);
    }
}


void directed() {
    for (Word entry : entries) {
        Case t{.entry = entry};
        exercise(t);
        t.answers = ~std::uint64_t{};
        t.clobber = true;
        t.overwrite = true;
        exercise(t);
        t.disabled = true;
        exercise(t);
    }
    exercise({.entry = 0xe8a30, .movement = {one, 0, 0}});
    exercise({.entry = 0xe8a30, .movement = {0xbf800000, 0, 0}});
    exercise({.entry = 0xe8a30, .movement = {0, 0xbf800000, 0}});
    exercise({.entry = 0xe8a30, .length = 0});
    exercise({.entry = 0xe8a30, .length = 0, .spatial = true});
    exercise({.entry = 0xe8a30, .length = 0, .alias = true});
    exercise({.entry = 0xe8a30, .length = 0, .no_axis = true, .no_vector = true});
    exercise({.entry = 0xe8a30, .spatial = true, .alias = true});
    exercise({.entry = 0xe8a30, .nested = true});
    exercise({.entry = 0xe8a30, .spatial = true, .use_image = true, .nested = true});
    exercise({.entry = 0xe8a30, .axis = {}, .nested = true});
    exercise({.entry = 0xe8a30, .axis = {}, .forward = {}, .movement = {}, .nested = true});
    exercise({.entry = 0xe8f10, .action = 0, .offset = 0xfffc});
    exercise({.entry = 0xe8f10, .action = 127, .offset = 0xffc0});
    exercise({.entry = 0x13b590, .cluster_source = 0});
    exercise({.entry = 0x13b590, .cluster_source = 2});
    exercise({.entry = 0x13b590, .selected_flags = 0});
    exercise({.entry = 0x13b590, .cluster = none});
    exercise({.entry = 0x14f8f0, .waiting = 0});
    exercise({.entry = 0x14f8f0, .waiting = 0, .answers = std::uint64_t{1} << ((0x14f99f >> 1) & 63)});
    exercise({.entry = 0x14f8f0, .waiting = 0, .answers = ~std::uint64_t{}});
    exercise({.entry = 0x14f8f0, .status = 1});
    exercise({.entry = 0x14f8f0, .waiting = 0, .freeze = 1});
    exercise({.entry = 0x14f8f0, .count = 3, .waiting = 0, .missing = true});
    exercise({.entry = 0x14f8f0, .active = 0});
    exercise({.entry = 0x14f8f0, .units = 0});
    exercise({.entry = 0x14f8f0, .blocked = 1});
    exercise({.entry = 0x14f8f0, .units = 15, .parent = 15, .group_count = 0});
    check({.entry = 0xe8a30, .depth = 8}, 5);
    check({.entry = 0xe8a30, .depth = 7}, 5);
    check({.entry = 0xe8a30, .depth = 4, .nested = true}, 5);
}

void callbacks() {
    for (auto next : continuations) {
        if (!reached.contains(next)) {
            std::fprintf(stderr, "missing continuation %x\n", next);
            std::exit(2);
        }
        auto test = reached.at(next);
        test.trace_after = next;
        check(test);
        test.trace_after = 0;
        test.replace_after = next;
        check(test);
        test.replace_after = 0;
        test.stop_child = next;
        check(test, 3);
    }
}

void randomized(unsigned cases) {
    std::mt19937 source{0x77514384};
    const auto random = [&] { return Word(source()); };
    constexpr Word floating[]{0, 0x80000000, 1, 0x7fffff, 0x7f800000, 0x7fffffff, 0x7fc12345, 0x7f800123,
                              0xffc12345, 0xff802244, 0x40000000, 0xbf800000, one, half};
    const auto value = [&] { return (random() & 1) ? random() : floating[random() % std::size(floating)]; };
    for (unsigned i = 0; i < cases; ++i) {
        Case test{};
        test.entry = entries[i % std::size(entries)];
        test.salt = random();
        test.csr = 0x1f80 | (random() & 0xe07f);
        test.cw = 0x27f | (random() & 0xc00);
        test.depth = random() & 7;
        if (i & 4) test.entry = 0xe8a30;
        test.spatial = random() & 1;
        test.no_axis = !(random() & 7);
        test.no_vector = !(random() & 7);
        test.alias = !(random() & 7);
        test.length = random() & 3 ? value() : 0;
        test.use_image = random() & 1;
        test.nested = random() & 1;
        test.depth = test.nested ? random() & 3 : random() % 7;
        for (Vec *v : {&test.axis, &test.forward, &test.movement, &test.side, &test.up})
            for (Word &n : *v) n = value();
        test.action = random() & 127;
        test.offset = random() & 1 ? 0xffd0 : 0x380;
        test.mask = random();
        test.cluster_source = random() & 3;
        test.cluster = random();
        test.selected_flags = random();
        test.requested = random() & 3;
        test.waiting = random() & 1;
        test.units = random() & 15;
        test.active = random() % 5;
        test.parent = random() & 15;
        test.group_count = random() % 5;
        test.status = !(random() & 3);
        test.flags = random();
        test.count = random() & 1 ? random() : 0;
        test.freeze = random() & 1;
        test.blocked = random() & 1;
        test.disabled = !(random() & 3);
        test.missing = !(random() & 3);
        test.overwrite = random() & 1;
        test.clobber = random() & 1;
        test.answers = (std::uint64_t(random()) << 32) | random();
        test.views = Views(random() % 6);
        check(test);
    }
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    reference = std::string_view(argv[2]) == "reference";
    directed();
    callbacks();
    randomized(std::stoul(argv[1]));
    if (!counts.action || !counts.cluster || !counts.units || !counts.nested ||
        counts.activated != 2 * std::size(continuations) || counts.stops != std::size(continuations) ||
        !counts.rejected || !counts.children || (!reference && std::string_view(argv[2]) == "native" && !counts.views))
        return 3;
    for (auto count : counts.axes) if (!count) return 4;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"actions\":%u,\"cluster\":%u,\"units\":%u,"
                "\"axes\":[%u,%u,%u,%u],\"nested\":%u,\"children\":%u,\"returns\":%zu}\n",
                counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
                counts.observed, counts.action, counts.cluster, counts.units, counts.axes[0], counts.axes[1],
                counts.axes[2], counts.axes[3], counts.nested, counts.children, reached.size());
}
