// Built by tools/validate_native_frame_multiplayer_tick.py. Each side runs
// the same child scripts against the installed ABI, including required and
// virtual calls, mutation, visible faults and mid-call service changes.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "gameplay/multiplayer/native_tu15_frame_multiplayer_tick.hpp"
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
constexpr Word base = 0x64000000, list = base + 0x100, locals = base + 0x200, clock_data = base + 0x300;
constexpr Word players = base + 0x500, game = base + 0x1000, engine = base + 0x1200;
constexpr Word interface = base + 0x2100, methods = base + 0x2200, net = base + 0x2300;
constexpr Word replication = base + 0x2400, flags = base + 0x4a00, stack = base + 0x5d00;
constexpr Word queue = 0x50ee28, none = ~0u, player_id = 0xf0010000, unit_id = 0xa0010001;
constexpr Word one = 0x3f800000, half = 0x3f000000, sites[]{0x38846e, 0x21f590, 0x33b595};
constexpr Word entries[]{0x15eba0, 0x15e540, 0x15ea50, 0x1649b0, 0x15e440, 0x1654b0, 0x161720,
                         0x15dc90, 0x2489f0, 0x2482f0};
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_players };

struct Case {
    Word entry = 0x15eba0, salt = 0x1d61b4f2, csr = 0x1f80, cw = 0x27f, depth = 1;
    Word local_mask = 15, unit_mask = 5, active = 3, handles = 0x3153, players_mask = 0xf;
    Word mode = 2, network = 4, progress = 1, state = 1, fade = half, fade_mask{}, idle{}, life{};
    Word rate = 30, clock = 331, last = 1, engine_time = 3, player_flags = 1, target = none;
    Word old_target = 0x811b0012, fraction = 20, player_scale = half, callback_scale = one;
    Word seat{}, control{}, button = 1, scoreboard_age = 20, timer = 4, axis = 0xabcd;
    Word current = 1, duration = 1, next = 2, pending = 1, timeout = 1;
    Word queued = 5, started{}, delay{}, source = 0xfb000001, playback = 0xaa000001;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool missing{}, disabled{}, override_input{}, invert{}, overwrite{}, clobber{}, overlap{};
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
    bool tracing{}, second{};
    Word pc{}, failed{}, hardware{}, current{};
    mutable unsigned views{};
    Snapshot final{};

    static Word position(Word address, std::size_t size) {
        const auto end = std::uint64_t(address) + size;
        if (address >= base && end <= base + 0x6000) return address - base;
        if (address >= 0x46a000 && end <= 0x46b000) return 0x6000 + address - 0x46a000;
        if (address >= queue && end <= queue + 0x100) return 0x7000 + address - queue;
        if (address >= 0x4f2a80 && end <= 0x4f2c40) return 0x7200 + address - 0x4f2a80;
        if (address >= 0x4f63b0 && end <= 0x4f63f0) return 0x7400 + address - 0x4f63b0;
        constexpr Word external[]{0x4f54f4, 0x4f3218, 0x51df54, 0x4f54f0, 0x56dfa0, 0x445b20,
                                  0x449fd4, 0x44a8a0, 0x4dc04c};
        if (size <= 4)
            for (Word i = 0; i < std::size(external); ++i)
                if (address == external[i]) return 0x7500 + i * 4;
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
        if (test.overwrite && pc == 0x248367) put(address + 16, test.salt);
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if (test.views == Views::none || (test.views == Views::stack && a >= stack - 512) ||
            (test.views == Views::no_players && a >= list && a < game)) return {};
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


void service(WorldState &s, Word target, Word site, Word cleanup) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto next = bank.peek(s.gp[4]);
    const Word return_site = next == 0x15eab6 ? next - 3 : next == 0x15dcb4 ? next - 6 : next - 5;
    if (site && return_site != site) throw std::logic_error("wrong multiplayer return");
    bank.children.push_back({target, return_site, next, Snapshot::capture(s)});
    const auto &test = bank.test;
    if (next == test.stop_child) throw Fault{3};
    Word answer = (test.salt & 0xffff0000) | Word(test.yes(next));
    if (target == 0x1a8f10) {
        bool active = bank.current < test.active;
        if (active) {
            bank.put(s.gp[6], players + bank.current * 0x21c);
            bank.put(s.gp[6] + 8, player_id + bank.current);
            bank.put(s.gp[6] + 12, bank.current++);
        }
        answer = active;
    } else if (next == 0x15eab6) {
        s.fp.push(ext(f(test.callback_scale)));
        if (test.overwrite) bank.put(engine + 0x2c + (bank.current - 1) * 4, none);
    } else if (next == 0x15e494) {
        bank.put(bank.peek(s.gp[4] + 4), test.salt);
        bank.put(s.gp[7], ~test.salt);
    } else if (next == 0x164a2e) {
        answer = test.target;
    } else if (next == 0x248334) {
        answer = test.playback;
    } else if (next == 0x248a3c) {
        for (Word i = 0; i < 27; ++i) bank.put(s.gp[6] + i * 4, test.salt ^ (i * 0x1234567u));
    } else if (next == 0x248a4e && test.overlap) {
        s.gp[6] = engine + (test.invert ? 0x78 : 0x70);
    } else if (test.overwrite) {
        if (target == 0x15b470) {
            bank.put(locals + 16, none);
            bank.put(players + 0x2c, unit_id);
            bank.put(clock_data + 2, std::uint16_t(test.salt));
        }
        if (next == 0x161785) bank.put(engine + 0x2c + 12, none);
        if (next == 0x15e723) bank.put(players + 0x2c, none);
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
    if (site == 0x15dcae) return service(s, target, site, 8);
    if (site == 0x15eab3) return service(s, target, site, 4);
    switch (target) {
    case 0x15b470: case 0x15dd10: case 0x160570: case 0x1a8f10: return service(s, target, site, 0);
    case 0x1656d0: return service(s, target, site, 4);
    case 0xb7e50: return service(s, target, site, 8);
    default: throw std::logic_error("unexpected multiplayer dispatch");
    }
}

#include "multiplayer_tick_fixture.inc"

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
    put(list + 0x44, players);
    put(0x4f3218, game);
    put(game + 12, std::uint8_t(test.mode));
    put(0x4f54f0, locals);
    put(0x51df54, clock_data);
    put(clock_data + 2, std::uint16_t(test.rate));
    put(clock_data + 8, test.clock);
    put(0x4f63b8, engine);
    put(0x56dfa0, test.missing ? 0u : interface);
    put(interface, methods);
    put(methods + 0x4c, 0x154bd0u);
    put(methods + 0x8c, 0x154bd0u);
    put(engine, 0x120u);
    put(engine + 0x6c, std::uint16_t(test.progress));
    put(engine + 0x70, test.engine_time);
    put(engine + 0xc04, test.state);
    put(engine + 0xc14, 0u);
    put(engine + 0xf4, std::uint8_t(test.fade_mask));
    put(engine + 0xfa, std::uint16_t(test.idle));
    put(engine + 0x6d8, test.last);
    put(0x4dc04c, net);
    put(net + 8, test.network);
    put(net + 4, replication);
    put(replication + 0x20a4, flags);
    put(0x4f2a89, std::uint8_t(test.override_input));
    put(0x4f63c4, std::uint8_t(test.scoreboard_age));
    for (Word i = 0; i < 16; ++i) {
        put(engine + 0x2c + i * 4, test.handles & (1u << i) ? 0xf0130000u + i : none);
        put(flags + 0x44 + i * 8, std::uint8_t((test.players_mask & (1u << i)) ? 4 : 0));
    }
    for (Word i = 0; i < 4; ++i) {
        const Word player = players + 0x21c * i;
        put(locals + 12 + i * 4, test.local_mask & (1u << i) ? player_id + i : none);
        put(engine + 0xe4 + 4 * i, test.fade);
        put(player + 2, std::uint16_t(test.player_flags));
        put(player + 0x24, test.control);
        put(player + 0x28, std::uint16_t(test.seat));
        put(player + 0x2c, test.unit_mask & (1u << i) ? unit_id : none);
        put(player + 0x170, test.life);
        put(player + 0x19c, test.player_scale);
        put(player + 0x1a0, test.old_target);
        put(player + 0x1aa, std::uint16_t(test.fraction));
        put(0x4f2a9c + i * 4, Word(!test.disabled));
        put(0x4f2aac + i * 72 + 0x1d, std::uint8_t(test.button));
        put(0x4f2aac + i * 72 + 0x46, std::uint16_t(test.axis));
        put(0x4f63c0 + i, std::uint8_t(test.timer));
        put(0x4f63c8 + i * 4, test.fade);
    }
    put(0x4f2bdc + 0x1d, std::uint8_t(test.button));
    put(0x4f2bdc + 0x46, std::uint16_t(test.axis));
    put(engine + 0x558, std::uint8_t(test.salt));
    put(engine + 0x568, std::uint16_t(test.pending));
    put(engine + 0x56a, std::uint16_t(test.timeout));
    put(engine + 0x56c, std::uint8_t(test.current));
    put(engine + 0x56d, std::uint8_t(test.duration));
    put(engine + 0x56e, std::uint8_t(test.next));
    for (Word i = 0; i < 13 * 3; ++i) put(queue + i * 4, test.salt + i);
    put(queue, test.source);
    put(queue + 8, std::uint8_t(test.started));
    put(queue + 10, std::uint16_t(test.delay));
    put(0x50eec4, test.queued);
    for (Word i = 1; i <= 11; ++i) put(stack - i * 4, test.salt + i);
    put(stack, 0x15ec7au);
    put(stack + 4, player_id);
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
        if (&memory != this || call.target != 0x15ddc0 || call.instruction != 0x15e4a2 || call.tail)
            throw std::logic_error("wrong required multiplayer child");
        service(*state, call.target, call.instruction, 4);
        a = state->save();
    };
    WorldState s{*this, observer, services, image};
    state = &s;
    if (test.observe == Observe::stale) install_replacement();
    s.gp = {player_id, ~test.salt, test.salt, 0x6432011, stack, 0xdd58c9e7, player_id, 0xd01caa72};
    if (test.entry == 0x15eba0) {
        s.gp[4] -= 44;
        s.gp[5] = 1;
    }
    if (test.entry == 0x15ef91) s.gp[4] -= 28;
    if (test.entry == 0x15e540) {
        s.gp[3] = none;
        s.gp[4] -= 24;
        s.gp[6] = players;
    }
    s.fs_base = 0x71fef010;
    s.other_flags = test.invert ? 0x402 : 2;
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
    unsigned packet{}, fade{}, scroll{}, dirty{}, shifted{}, children{};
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
    std::fprintf(stderr, "multiplayer tick mismatch %s, entry %x, case %u, flags %x, salt %x, stop %u, "
        "cursor %x/%x, faults %u/%u\n", reason, a.test.entry, counts.total, a.test.player_flags, a.test.salt,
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
    if (a.trace != b.trace) mismatch("trace", a, b);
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
    if (!expected && a.final.gp[4] != stack + (test.entry == 0x15e540 ? 8 : 4))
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
        for (const auto &event : a.writes) {
            counts.fade += event.instruction == 0x15ef49;
            counts.packet += event.instruction == 0x248a5b;
            counts.dirty += event.instruction == 0x15eb7a;
            counts.scroll += event.instruction == 0x15e82d;
            counts.shifted += event.instruction == 0x248372;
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
        const bool mmx_required = observe == Observe::mmx && test.entry == 0x15e440 &&
            !test.missing && test.progress == 1 && (test.mode == 4 || test.state == 1) && test.yes(0x15e494);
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
        t.missing = true;
        t.mode = 4;
        exercise(t);
    }
    exercise({.entry = 0x15ef91});
    exercise({.entry = 0x15eba0, .local_mask = 0});
    exercise({.entry = 0x15eba0, .local_mask = 8, .progress = 2, .idle = 121});
    exercise({.entry = 0x15eba0, .local_mask = 5, .unit_mask = 0, .fade_mask = 7, .life = 1});
    exercise({.entry = 0x15e540, .unit_mask = 0, .button = 0});
    exercise({.entry = 0x15e540, .button = 0, .scoreboard_age = 29, .disabled = true});
    exercise({.entry = 0x15e540, .seat = none});
    exercise({.entry = 0x15e540, .control = none});
    exercise({.entry = 0x15ea50, .active = 0});
    exercise({.entry = 0x15ea50, .active = 4, .player_scale = 0x40000000});
    exercise({.entry = 0x1649b0, .target = 9, .fraction = 1});
    exercise({.entry = 0x1649b0, .old_target = none});
    exercise({.entry = 0x1649b0, .seat = none});
    exercise({.entry = 0x1654b0, .next = 0});
    exercise({.entry = 0x161720, .handles = 0xffff, .clock = 91});
    for (bool direction : {false, true}) {
        exercise({.entry = 0x2489f0, .invert = direction});
        exercise({.entry = 0x2489f0, .invert = direction, .overlap = true});
    }
    exercise({.entry = 0x2482f0, .queued = 0});
    exercise({.entry = 0x2482f0, .queued = 1, .delay = none});
    exercise({.entry = 0x2482f0, .queued = 13, .delay = none, .overwrite = true});
    exercise({.entry = 0x2482f0, .source = none});
    for (Word entry : {0x15eba0u, 0x15e540u, 0x15ea50u, 0x1649b0u, 0x1654b0u})
        check({.entry = entry, .depth = 8}, 5);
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
    std::mt19937 source{0xaca7841d};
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
        test.local_mask = random() & 15;
        test.unit_mask = random() & 15;
        test.active = random() % 5;
        test.handles = random();
        test.players_mask = random();
        test.mode = (random() & 3) ? 2 : 4;
        test.network = 3 + (random() & 3);
        test.progress = random() & 1;
        test.state = random() & 1;
        test.fade = value();
        test.fade_mask = random();
        test.idle = random();
        test.life = random();
        test.rate = (random() & 1) ? random() : (random() & 1) ? 30 : 0;
        test.clock = random();
        test.last = random();
        test.engine_time = random();
        test.player_flags = random();
        test.target = random() & 1 ? none : random();
        test.old_target = random() & 1 ? test.target : random();
        test.fraction = random();
        test.player_scale = value();
        test.callback_scale = value();
        test.seat = random() & 7 ? random() & 3 : none;
        test.control = random() & 7 ? random() & 3 : none;
        test.button = random() & 1;
        test.scoreboard_age = random();
        test.timer = random();
        test.axis = random();
        test.current = random();
        test.duration = random() & 1 ? 1 : random();
        test.next = random() & 1 ? 0 : random();
        test.pending = random();
        test.timeout = random();
        test.queued = random() % 14;
        test.started = random() & 1;
        test.delay = random() & 1 ? 0 : random();
        test.source = random() & 1 ? none : random();
        test.playback = random() & 1 ? none : random();
        test.missing = !(random() & 3);
        test.disabled = !(random() & 3);
        test.override_input = random() & 1;
        test.invert = random() & 1;
        test.overwrite = random() & 1;
        test.clobber = random() & 1;
        test.overlap = random() & 1;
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
    if (!counts.packet || !counts.fade || !counts.scroll || !counts.dirty || !counts.shifted ||
        counts.activated != 2 * std::size(continuations) || counts.stops != std::size(continuations) ||
        !counts.rejected || !counts.children || (!reference && !counts.views)) return 3;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"packet_words\":%u,\"fade\":%u,\"scroll\":%u,"
                "\"dirty\":%u,\"shifted\":%u,\"children\":%u,\"returns\":%zu}\n",
                counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
                counts.observed, counts.packet, counts.fade, counts.scroll, counts.dirty,
                counts.shifted, counts.children, reached.size());
}
