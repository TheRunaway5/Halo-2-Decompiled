// Built by tools/validate_native_frame_multiplayer_rules.py. Each side runs
// the same child scripts against the installed ABI, including required and
// virtual calls, mutation, visible faults and mid-call service changes.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "gameplay/multiplayer/native_tu15_frame_multiplayer_rules.hpp"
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
constexpr Word base = 0x64000000, list = base + 0x100, clock_data = base + 0x300;
constexpr Word players = base + 0x500, engine = base + 0x1200, interface = base + 0x2100;
constexpr Word methods = base + 0x2200, scores = base + 0x2400, rules = base + 0x2803;
constexpr Word awards = base + 0x2900, defs = base + 0x3000, item = base + 0x3300;
constexpr Word game = base + 0x3800, lookup = base + 0x4c00, headers = base + 0x4d00;
constexpr Word object = base + 0x4e00, tag = base + 0x5400, tag_data = base + 0x5500;
constexpr Word bodies = base + 0x5800, body_rows = base + 0x5900, parts = base + 0x5b00;
constexpr Word part = base + 0x5e00, xyz = base + 0x5f00, stack = base + 0x6a00;
constexpr Word none = ~0u, player_id = 0xf0010000, object_id = 0xa0010000;
constexpr Word one = 0x3f800000, half = 0x3f000000, sites[]{0x38846e, 0x21f590, 0x33b595};
constexpr Word entries[]{0x2c5fb0, 0x2c5f80, 0x25c250, 0x25bc40, 0x25bc50, 0x25bd70,
                         0x31d520, 0x13b990, 0x15ba10, 0x15efa0, 0x15f450, 0xce940, 0x1f1030};
Word arguments(Word entry) {
    switch (entry) {
    case 0x1f1030: return 16;
    case 0x2c5fb0: case 0x25bc40: return 12;
    case 0x2c5f80: case 0x25bd70: return 8;
    case 0x25bc50: case 0x25c250: case 0xce940: return 4;
    default: return 0;
    }
}
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_players };

struct Case {
    Word entry = 0x15efa0, salt = 0xf04a9b12, csr = 0x1f80, cw = 0x27f, depth = 1;
    Word active = 3, mode = 2, stage = 2, requested = 1, countdown = 1, rounds = 3;
    Word clock = 110, rate = 30, period = 0x3d088889, remaining = 32, slots = 4;
    Word handles = 5, timer = 1, announced{}, waiting = 1, muted{}, ended{}, available = 1;
    Word player_count = 3, code = 5, occupied = 2, award_index = 21, low{}, high{};
    Word threshold = 3, seconds = 5, award_count = 23, linked_threshold = 1;
    Word parents = 2, header_flags = 0x41, cluster = 4, vehicle_flags = 0x40;
    Word body = 0xf0000000, part_index = 1, inactive{}, component = one;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool missing{}, no_def{}, no_table{}, nested{}, overwrite{}, clobber{}, alias{}, invalid{};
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
    std::array<std::byte, 0x8000> data;
    std::unique_ptr<SourceDirectPageIndex> direct;
    mutable std::vector<Access> accesses;
    std::vector<SourcePhysicsContactRecordStore> writes;
    std::vector<Snapshot> observed;
    std::vector<Child> children;
    std::vector<Word> trace;
    SourcePhysicsWorldRuntimeServices services;
    bool tracing{}, second{}, native_run{};
    Word pc{}, failed{}, hardware{}, current{}, nested{};
    mutable unsigned views{};
    Snapshot final{};

    static Word position(Word address, std::size_t size) {
        const auto end = std::uint64_t(address) + size;
        if (address >= base && end <= base + 0x7000) return address - base;
        if (address >= 0x51dfa0 && end <= 0x51dfc0) return 0x7000 + address - 0x51dfa0;
        constexpr Word external[]{0x4f54f4, 0x4f3218, 0x51df54, 0x4f63b8, 0x56dfa0, 0x4ecbd0,
                                  0x4f0414, 0x52be5c, 0x46a11c, 0x46a0d0, 0x51df94};
        if (size <= 4)
            for (Word i = 0; i < std::size(external); ++i)
                if (address == external[i]) return 0x7100 + i * 4;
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
        if (test.overwrite && pc == 0x1f10ec) put(scores + 0x170, test.salt);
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


void nested(WorldState &, Word target);
void service(WorldState &s, Word target, Word site, Word cleanup) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto next = bank.peek(s.gp[4]);
    const bool indirect = next == 0x15f105 || next == 0x2c5fd7 || next == 0x2c5fac;
    const Word return_site = next - (indirect ? 6 : 5);
    if (site && return_site != site) throw std::logic_error("wrong multiplayer return");
    bank.children.push_back({target, return_site, next, Snapshot::capture(s)});
    const auto &test = bank.test;
    if (next == test.stop_child) throw Fault{3};
    if (test.nested && (target == 0x15efa0 || target == 0x1f1030 || target == 0x25bc40 || target == 0x25c250)) {
        ++bank.nested;
        return nested(s, target);
    }
    Word answer = (test.salt & 0xffff0000) | Word(test.yes(next));
    if (target == 0x1a8e50) {
        bool active = bank.current < test.active;
        if (active) {
            bank.put(s.gp[6], players + bank.current * 0x21c);
            bank.put(s.gp[6] + 8, player_id + bank.current);
            bank.put(s.gp[6] + 12, bank.current++);
        }
        answer = active;
    } else if (target == 0x164ab0) {
        answer = test.available ? rules : 0u;
    } else if (next == 0x2c5fd7) {
        bank.put(bank.peek(s.gp[4] + 8), test.salt);
    } else if (target == 0x1628d0) {
        bank.put(engine + 0xc04, s.gp[2]);
    } else if (target == 0x15ddc0 && test.overwrite) {
        bank.put(engine + 0xc04, 2u);
    } else if (next == 0x15f105 && test.overwrite) {
        bank.put(engine + 0xc04, test.salt);
    } else if (target == 0xb87d0) {
        answer = test.part_index;
    } else if (target == 0xcb440) {
        answer = bank.peek(s.gp[4] + 4) == test.occupied ? object_id : none;
    } else if (target == 0x1f1030 && test.overwrite) {
        bank.put(scores + 0x170, test.salt);
    } else if (target == 0x18bac0 && test.overwrite) {
        bank.put(0x4f3218, game + 16);
    }
    s.gp[0] = answer;
    if (test.clobber) {
        s.gp[1] = test.salt;
        s.gp[2] = ~test.salt;
        s.flags.load(test.salt);
        std::memset(s.xmm, int(test.salt >> 24), sizeof s.xmm);
    }
    s.pop();
    s.gp[4] += cleanup;
    if (next == test.trace_after) bank.tracing = true;
    if (next == test.replace_after) bank.install_replacement();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("unexpected multiplayer tail call");
    if (site == 0x15f0ff) return service(s, target, site, 4);
    switch (target) {
    case 0x1a87a0: case 0x15a560: case 0x164ab0: case 0x1a8e50: case 0xb87d0: case 0x1d8eb0:
        return service(s, target, site, 0);
    case 0x25c250: case 0xcb440: case 0xb1a10: return service(s, target, site, 4);
    case 0xb7e50: return service(s, target, site, 8);
    case 0x25bc40: return service(s, target, site, 12);
    case 0x16bda0: return service(s, target, site, 16);
    default: throw std::logic_error("unexpected multiplayer dispatch");
    }
}

#include "multiplayer_rules_fixture.inc"

void nested(WorldState &s, Word target) {
    (static_cast<Bank &>(s.memory).native_run ? native::run : original::run)(s, target);
}

Bank::Bank(const Case &input) : test(input) {
    data.fill(std::byte{});
    if (test.views == Views::ordinary_page) {
        direct = std::make_unique<SourceDirectPageIndex>();
        auto &block = direct->blocks[base >> 22];
        block = std::make_unique<SourceDirectPageIndex::Block>();
        for (Word i = 0; i < 7; ++i) (*block)[i] = {data.data() + i * 4096, true};
        direct_pages_ = direct.get();
    }
    for (auto [at, bits] : constants) put(at, bits);
    put(0x4f54f4, list);
    put(list + 0x44, players);
    put(0x4f3218, game);
    put(game + 12, std::uint8_t(test.mode));
    put(game + 0x1b8, test.player_count);
    put(game + 0x1128, std::uint8_t(test.timer));
    put(game + 0x1129, std::uint8_t(test.announced));
    put(game + 0x112c, test.remaining);
    put(0x51df54, clock_data);
    put(clock_data + 2, std::uint16_t(test.rate));
    put(clock_data + 4, test.period);
    put(clock_data + 8, test.clock);
    put(0x4f63b8, engine);
    put(0x56dfa0, test.missing ? 0u : interface);
    put(interface, methods);
    put(methods + 0x90, 0x25bc50u);
    put(methods + 0xa4, 0x25c250u);
    put(methods + 0xa8, 0x25bc40u);
    put(engine + 0x24, test.salt);
    put(engine + 0x6c, std::uint16_t(test.stage));
    put(engine + 0x6e, std::uint16_t(test.rounds));
    put(engine + 0xc00, test.countdown);
    put(engine + 0xc04, test.requested);
    put(engine + 0xc08, std::uint8_t(test.ended));
    put(engine + 0xc14, 0u);
    put(0x51dfa0, std::uint8_t(test.waiting));
    put(0x51dfb1, std::uint8_t(test.muted));
    for (Word i = 0; i < 4; ++i) {
        put(engine + 0x2c + i * 4, test.handles & (1u << i) ? 0xf0130000u + i : none);
        put(players + 0x21c * i + 2, std::uint8_t(test.salt));
    }
    put(0x51df94, test.no_table ? 0u : awards);
    put(awards + 0x420, test.award_count);
    put(awards + 0x424, defs);
    put(defs + 0x1b8 + 6, std::uint16_t(test.linked_threshold));
    put(defs + 0x1b8 + 10, std::uint16_t(test.seconds));
    put(item + 6, std::uint16_t(test.threshold));
    put(item + 10, std::uint16_t(test.seconds));
    put(scores + 0x170, test.low);
    put(scores + 0x174, test.high);
    put(0x4ecbd0, lookup);
    put(lookup + 0x44, headers);
    for (Word i = 0; i < 4; ++i) {
        const Word current = object + i * 0x100;
        put(headers + i * 12 + 2, std::uint8_t(test.header_flags));
        put(headers + i * 12 + 4, std::uint16_t(test.cluster));
        put(headers + i * 12 + 8, current);
        put(current, 0xf3100000u);
        put(current + 0x14, i < test.parents ? object_id + i + 1 : none);
        put(current + 0xc0, std::uint8_t(test.vehicle_flags));
        put(current + 0xb4, test.body);
    }
    put(0x4f0414, tag);
    put(tag + 8, tag_data);
    put(tag_data + 0x1c8, test.slots);
    put(0x52be5c, bodies);
    put(bodies + 0x44, body_rows);
    put(body_rows + 0x70, parts);
    for (Word i = 0; i < 4; ++i) put(parts + i * 96 + 0x40, part);
    put(part + 0x40, std::uint8_t(test.inactive));
    put(part + 0x3c, xyz);
    put(xyz + 0x70, test.component);
    put(xyz + 0x74, test.salt);
    put(xyz + 0x78, ~test.component);
    for (Word i = 0; i < 10; ++i) put(rules + i * 4, test.salt + i);
    put(rules, test.code);
    put(stack, 0x15ec7au);
    put(stack + 4, rules);
    put(stack + 8, test.alias ? stack + 8 : rules);
    put(stack + 12, test.salt);
    if (test.entry == 0xce940) put(stack + 4, test.invalid ? none : object_id);
    if (test.entry == 0x1f1030) {
        put(stack + 4, test.award_index);
        put(stack + 8, scores);
        put(stack + 12, test.no_def ? 0u : item);
        put(stack + 16, test.alias ? scores + 0x170 : rules);
    }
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
    services.required_owner = [&](auto &memory, const auto &call, auto &a, const auto &) {
        if (&memory != this || call.target != 0x15ddc0 || call.instruction != 0x15f533 || call.tail)
            throw std::logic_error("wrong required multiplayer child");
        service(*state, call.target, call.instruction, 4);
        a = state->save();
    };
    WorldState s{*this, observer, services, image};
    state = &s;
    if (test.observe == Observe::stale) install_replacement();
    native_run = use_native;
    s.gp = {player_id, interface, test.salt, object_id, stack, 0xdd58c9e7, player_id, 0xd01caa72};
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
        if (std::string_view(error.what()) == "Required original active MMX callee owner unavailable") failed = 6;
        else if (std::string_view(error.what()) != "Required original solver x87 stack-fault owner unavailable") throw;
        else failed = 5;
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
    unsigned nested{}, awards{}, rule{}, objects{}, rounds{}, children{};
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
    std::fprintf(stderr, "multiplayer rules mismatch %s, entry %x, case %u, flags %x, salt %x, stop %u, "
        "cursor %x/%x, faults %u/%u\n", reason, a.test.entry, counts.total, a.test.header_flags, a.test.salt,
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
    if (!expected && a.final.gp[4] != stack + 4 + arguments(test.entry))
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
        counts.objects += test.entry == 0xce940 && (a.final.gp[0] & 255);
        for (const auto &event : a.writes) {
            counts.awards += event.instruction == 0x1f10fd;
            counts.rule += event.instruction == 0x25c283;
            counts.rounds += event.instruction == 0x15f117;
        }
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
        const bool mmx_required = observe == Observe::mmx && test.entry == 0x15f450 &&
            !test.missing && test.stage == 1 && test.requested == 1 && test.mode != 4 && test.timer && !test.ended;
        check(test, mmx_required ? 6 : 0);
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
        t.nested = true;
        if (entry == 0x2c5f80 || entry == 0x2c5fb0 || entry == 0x15f450 || entry == 0x1f1030)
            exercise(t);
    }
    exercise({.entry = 0x2c5fb0, .code = 32});
    exercise({.entry = 0x2c5f80, .nested = true, .alias = true});
    exercise({.entry = 0x13b990, .announced = 1});
    exercise({.entry = 0x13b990, .remaining = 100});
    exercise({.entry = 0x15ba10, .slots = 0});
    exercise({.entry = 0x15ba10, .slots = 8, .occupied = 99});
    exercise({.entry = 0x15efa0, .stage = 1, .requested = 2});
    exercise({.entry = 0x15efa0, .stage = 1, .requested = 3});
    exercise({.entry = 0x15efa0, .stage = 1, .requested = 1});
    exercise({.entry = 0x15efa0, .stage = 1, .requested = 4});
    exercise({.entry = 0x15efa0, .active = 0});
    exercise({.entry = 0x15efa0, .available = 0});
    exercise({.entry = 0x15efa0, .mode = 4});
    exercise({.entry = 0x15f450, .stage = 1, .requested = 1});
    exercise({.entry = 0x15f450, .stage = 1, .requested = 1, .overwrite = true});
    exercise({.entry = 0x15f450, .stage = 1, .requested = 2});
    exercise({.entry = 0x15f450, .stage = 3, .timer = 0});
    exercise({.entry = 0x15f450, .stage = 2, .timer = 0});
    exercise({.entry = 0x15f450, .stage = 2, .rounds = 31, .timer = 0});
    exercise({.entry = 0x15f450, .stage = 3, .countdown = 9, .timer = 0});
    exercise({.entry = 0x15f450, .stage = 3, .timer = 0, .nested = true});
    exercise({.entry = 0x15f450, .stage = 2, .timer = 0, .nested = true});
    exercise({.entry = 0x15f450, .stage = 2, .countdown = 2, .timer = 0, .nested = true});
    exercise({.entry = 0xce940, .header_flags = 0});
    exercise({.entry = 0xce940, .parents = 3, .part_index = none});
    exercise({.entry = 0xce940, .answers = std::uint64_t{1} << ((0xcea52 >> 1) & 63)});
    exercise({.entry = 0x1f1030, .threshold = 0});
    exercise({.entry = 0x1f1030, .threshold = 1});
    exercise({.entry = 0x1f1030, .no_def = true});
    exercise({.entry = 0x1f1030, .threshold = 1, .nested = true, .alias = true});
    exercise({.entry = 0x1f1030, .no_table = true, .nested = true});
    check({.entry = 0xce940, .invalid = true}, 2);
    check({.entry = 0x15efa0, .missing = true}, 2);
    check({.entry = 0x25bc50, .depth = 8}, 5);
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
    std::mt19937 source{0x1142ba32};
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
        test.stage = random() & 3;
        test.requested = random() & 3;
        test.mode = random() & 7 ? 2 : 4;
        test.rounds = random() & 1 ? random() : 31;
        test.countdown = random() & 1 ? random() : 1;
        test.clock = random();
        test.rate = random();
        test.period = random() & 1 ? value() : 0x3d088889;
        test.remaining = random() & 1 ? random() : 1;
        test.slots = random() & 1 ? random() % 13 : none;
        test.occupied = random() % 10;
        test.active = random() % 5;
        test.handles = random();
        test.timer = random() & 1;
        test.announced = random() & 1;
        test.waiting = random() & 1;
        test.muted = random() & 1;
        test.ended = !(random() & 3);
        test.available = random() & 1;
        test.player_count = random() & 1 ? random() : 0;
        test.code = random();
        test.award_index = random() & 1 ? 21 : random();
        test.low = random();
        test.high = random();
        test.threshold = random() & 3 ? random() & 3 : random();
        test.seconds = random();
        test.award_count = random() & 1 ? 23 : random();
        test.linked_threshold = random() & 3;
        test.parents = random() & 3;
        test.header_flags = random() & 1 ? random() : 0x41;
        test.cluster = random() & 7 ? random() : none;
        test.vehicle_flags = random();
        test.body = random() & 3 ? 0xf0000000 : none;
        test.part_index = random() & 3 ? random() & 3 : none;
        test.inactive = !(random() & 3);
        test.component = value();
        test.missing = test.entry == 0x15f450 && !(random() & 7);
        test.no_table = !(random() & 7);
        test.no_def = !(random() & 7);
        test.alias = random() & 1;
        test.nested = random() & 1;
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
    if (!counts.rule || !counts.rounds || !counts.awards || !counts.objects || !counts.nested ||
        counts.activated != 2 * std::size(continuations) || counts.stops != std::size(continuations) ||
        !counts.rejected || !counts.children || (!reference && !counts.views)) return 3;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"rule\":%u,\"rounds\":%u,\"objects\":%u,"
                "\"awards\":%u,\"nested\":%u,\"children\":%u,\"returns\":%zu}\n",
                counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
                counts.observed, counts.rule, counts.rounds, counts.objects, counts.awards,
                counts.nested, counts.children, reached.size());
}
