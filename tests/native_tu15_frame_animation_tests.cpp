// Built by tools/validate_native_frame_animation.py. Compare TU1.5's
// manager with its native owner using genuine channel, descriptor, phase
// and blend services. Vary the remaining search and callback responses.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_animation.hpp"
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
constexpr Word base = 0x64000000, table = base + 0x100, graph = base + 0x200;
constexpr Word inherited = base + 0x280, descriptors = base + 0x300, clock_data = base + 0x700;
constexpr Word manager = base + 0x800, alternate = base + 0x900, stack = base + 0xc00;
constexpr Word frame = stack - 72, none = ~0u, one = 0x3f800000, graph_tag = 0xbeef0002;
constexpr Word current = 0x1ffff, chosen = 0x2ffff, transition = 0x3ffff, blend = 0x4ffff;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};
using Keys = std::array<Word, 4>;
constexpr Keys request{0x08000001, 0x09000002, 0x07000003, 0x0a000014};
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, keys, short_read, stack, literal, channel };
struct Case {
    Word origin = 0x169a56, options = 0x420, start = 1, flags = 0;
    Word graph = graph_tag, old_graph = graph_tag, old_animation = current;
    Word selected = chosen, transition_animation = transition, blend_animation = blend;
    Word old_frames = 12, new_frames = 20, old_frame = 0x40a00000;
    Word zero = 0, unit = one, epsilon = 0x38d1b717, salt = 0x357a915b, csr = 0x1f80;
    Word old_flags{}, new_flags{}, transition_flags{};
    Keys prior{}, keys = request;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool miss{}, stopped{}, no_transition_flag{}, fail_remap{}, release_transition{};
    bool rewrite{}, rebind{}, late_transition{}, alias{}, watch_scope{}, overlay_phase{};
    Word owner() const { return alias ? frame - 0x44 : manager; }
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
    std::array<std::byte, 0xe00> data;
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
        if (address >= base && std::uint64_t(address) + size <= base + 0xe00) return address - base;
        if (address >= 0x46a0d0 && std::uint64_t(address) + size <= 0x46a0f0) return address - 0x46a0d0;
        if (address >= 0x47c1b4 && std::uint64_t(address) + size <= 0x47c1d8) return address - 0x47c1b4 + 0x20;
        if (size != 4) return none;
        switch (address) {
        case 0x46a20c: return 0x44;
        case 0x51df54: return 0x48;
        case 0x4f0414: return 0x4c;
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
        if (test.late_transition && pc == 0x1d571e) std::memset(bytes.data(), 255, bytes.size());
        else std::memcpy(bytes.data(), data.data() + offset, bytes.size());
    }
    void write(Word address, std::span<const std::byte> bytes) override {
        const auto offset = access(address, bytes.size(), true);
        std::memcpy(data.data() + offset, bytes.data(), bytes.size());
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if (test.views == Views::none || (test.views == Views::keys && n == 12) ||
            (test.views == Views::stack && a >= frame) || (test.views == Views::literal && a < base) ||
            (test.views == Views::channel && a >= manager && a < frame)) return {};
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
        put(0x46a0d0, test.unit);
        put(0x46a0e8, test.zero);
        put(0x46a0ec, test.epsilon);
        put(0x46a20c, 0x41f00000u);
        put(0x47c1b4, std::array<Word, 9>{0x101, 0xa000014, 0xa000521, 0x9000015, 0x9000522,
                                       0x9000016, 0x9000523, 0xa000017, 0xa000524});
        put(0x4f0414, table);
        put(0x51df54, clock_data);
        put(clock_data + 4, 0x3d088889u);
        put(table + 2 * 16 + 8, graph);
        put(graph + 0x30, descriptors);
        put(graph + 0x4c, 1u);
        put(graph + 0x50, inherited);
        put(inherited + 4, graph_tag);
        for (Word index = 0; index < 5; ++index) {
            const auto descriptor = descriptors + index * 0x6c;
            put(descriptor + 0x14, std::uint16_t(index == 1 ? test.old_frames : test.new_frames));
            const auto flags = index == 1 ? test.old_flags : index == 3 ? test.transition_flags : test.new_flags;
            put(descriptor + 0x18, std::uint8_t(flags));
        }
        for (auto object : {test.owner(), alternate}) {
            for (Word offset : {0, 0x20, 0x40}) {
                put(object + offset, offset == 0 ? test.old_graph : graph_tag);
                put(object + offset + 4, offset == 0 ? test.old_animation : offset == 0x40 ? none : blend);
                put(object + offset + 0x10, 0x00010500u);
                put(object + offset + 0x1c, test.old_frame);
            }
            put(object + 0x68, test.graph);
            put(object + 0x6c, 0xbaed0000u | (test.flags & 255));
            put(object + 0x70, test.prior);
        }
        put(stack, test.origin);
        for (Word i = 0; i < 3; ++i) put(stack + 4 * (i + 1), test.keys[i]);
        put(stack + 16, test.options);
        put(stack + 20, test.start);
    }
    void install_replacement() {
        services.instruction = [this](Word site) { trace.push_back(pc = site); };
    }
    void run(bool native);
};

Bank &storage(WorldState &s) { return static_cast<Bank &>(s.memory); }
void returned(WorldState &s, unsigned bytes) { s.pop(); s.gp[4] += bytes; }

// The graph already owns decoded descriptors. Leave event publication and
// variant selection under explicit fixture control.
void service_1e5c80(WorldState &s) { returned(s, 4); }
void service_1cec60(WorldState &s) { returned(s, 0); }
void service_1e58e0(WorldState &s) {
    auto &m = storage(s);
    auto handle = m.peek(s.gp[4] + 12);
    if (m.test.fail_remap && handle == m.test.transition_animation) handle = none;
    s.gp[0] = m.peek(s.gp[4] + 8);
    m.put(s.gp[0], handle);
    returned(s, 16);
}
void service_1d46a0(WorldState &s) {
    auto &m = storage(s);
    const auto &c = m.test;
    const auto sp = s.gp[4];
    const bool primary = m.peek(sp) == 0x1d53c9;
    const auto handle = primary ? c.selected : c.blend_animation;
    const bool matched = primary ? !c.miss : handle != none;
    auto keys = c.keys;
    keys[3] = m.peek(sp + 16);
    m.put(m.peek(sp + 24), handle);
    if (primary && c.rewrite) {
        keys[3] = 0x9000016;
        keys[0] ^= 0xff;
        m.put(s.gp[2], keys);
    }
    keys[3] ^= 0x1000;
    m.put(s.gp[1], keys);
    s.gp[0] = (c.salt & ~255u) | matched;
    s.gp[1] ^= c.salt;
    s.gp[2] = ~c.salt;
    s.flags.load(c.salt);
    if (primary && c.rebind) s.gp[7] = alternate;
    returned(s, 24);
}
void service_1d5050(WorldState &s) {
    auto &m = storage(s);
    s.gp[0] = m.peek(s.gp[4] + 4);
    m.put(s.gp[0], m.test.transition_animation);
    m.put(m.peek(s.gp[4] + 16), std::uint8_t(!m.test.no_transition_flag));
    returned(s, 16);
}
void service_e8d50(WorldState &s) {
    s.set(0, storage(s).test.stopped, 1, 0);
    returned(s, 0);
}
void service_1d62c0(WorldState &s) {
    auto &m = storage(s);
    if (m.test.release_transition) m.put(s.gp[3] + 0x44, none);
    returned(s, 0);
}
void service_1d6430(WorldState &s) {
    s.gp[0] ^= storage(s).test.salt;
    returned(s, 12);
}

void call(WorldState &s, Word target, void (*function)(WorldState &)) {
    auto &bank = storage(s);
    const auto next = bank.peek(s.gp[4]);
    bank.children.push_back({target, next - 5, next, Snapshot::capture(s)});
    const auto &c = bank.test;
    if (c.watch_scope) {
        const Word expected = c.origin == 0x169a56 ? 0x0e000613 : c.keys[3];
        if (source_weapon_animation_scoped_query_symbol_tu15(bank, c.keys[3]) != expected)
            throw std::logic_error("wrong query scope during child execution");
    }
    if (next == c.stop_child) throw Fault{3};
    function(s);
    if (c.overlay_phase && next == 0x1d5635) {
        bank.put(frame + 0x4c, 0xffc12345u);
        bank.put(0x46a0ec, 0x7fc54321u);
    }
    if (next == c.trace_after) bank.tracing = true;
    if (next == c.replace_after) bank.install_replacement();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (target != 0xe8d50 || site != 0x1d543d || tail) throw std::logic_error("wrong transition dispatch");
    call(s, target, service_e8d50);
}

#include "animation_fixture.inc"

void Bank::run(bool use_native) {
    SourceWeaponAnimationQuerySymbolsTu15 lease(*this, test.watch_scope, names);
    SourceWeaponAnimationQueryScopeTu15 outer(*this, 0x169a56, test.keys[3]);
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
        observed.push_back(Snapshot::capture(*state));
        if (writes.size() == test.reject_store) throw Fault{4};
    };
    if (test.observe == Observe::silent) { observer = {}; services.instruction = {}; }
    const auto image = test.observe == Observe::other_image ? SourcePhysicsContactImage::MapPack11 :
        SourcePhysicsContactImage::TitleUpdate15;
    WorldState s{*this, observer, services, image};
    state = &s;
    if (test.observe == Observe::stale) install_replacement();
    s.gp = {test.keys[3], test.owner(), 0x43033741, 0x64fafbfb, stack, 0x74363232, 0xbacba987, 0x98edfdaf};
    s.fs_base = 0x71fef010;
    s.other_flags = 0x402;
    s.flags.load(test.salt);
    s.fp = {};
    if (test.observe == Observe::mmx) s.begin_mmx();
    else s.fp.push(1.25L);
    std::memset(s.xmm, int(test.salt & 255), sizeof s.xmm);
    _mm_setcsr(test.csr);
    try {
        (use_native ? native::run_1d5320 : original::run_1d5320)(s);
    } catch (Fault e) { failed = e.cause; }
    final = Snapshot::capture(s);
    _mm_setcsr(0x1f80);
    if (test.watch_scope && source_weapon_animation_scoped_query_symbol_tu15(*this, test.keys[3]) != 0x0e000613)
        throw std::logic_error("outer animation query scope was not restored");
}

struct Counts {
    unsigned total{}, faults{}, stops{}, rejected{}, views{}, activated{}, hits{}, misses{}, observed{};
    unsigned late{}, restored{};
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
    std::fprintf(stderr, "animation mismatch %s, case %u, options %x, salt %x, stop %u, "
        "cursor %x/%x, faults %u/%u\n", reason, counts.total, a.test.options, a.test.salt,
        a.test.fail_access, a.pc, b.pc, a.failed, b.failed);
    diff(a.final, b.final);
    std::exit(1);
}
struct Size { unsigned accesses, stores; };
Size check(const Case &test, int expected = -1) {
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
    if (expected >= 0 && (a.failed || (a.final.gp[0] & 255) != Word(expected)))
        mismatch("fixture outcome", a, b);
    if (test.fail_access || test.reject_store || test.stop_child) {
        if (!a.failed) mismatch("requested fault absent", a, b);
    } else if (a.failed) mismatch("unexpected fault", a, b);
    if (test.trace_after || test.replace_after) {
        if (a.trace.empty() || a.trace.front() != (test.trace_after | test.replace_after))
            mismatch("continuation", a, b);
        ++counts.activated;
    }
    for (const auto &access : a.accesses) if (access.pc == 0x1d5737 && access.write) ++counts.late;
    for (const auto &child : a.children) if (child.next == 0x1d5658) ++counts.restored;
    counts.observed += a.observed.size();
    counts.views += b.views;
    counts.faults += a.failed != 0;
    counts.stops += a.failed == 3;
    counts.rejected += a.failed == 4;
    if (!a.failed) {
        if (a.final.gp[0] & 255) ++counts.hits;
        else ++counts.misses;
    }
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
    check({}, 1);
    check({.miss = true}, 0);
    check({.options = 4, .miss = true}, 1);
    check({.options = 8}, 0);
    check({.options = 12}, 1);
    check({.graph = none}, 0);
    check({.options = 4, .graph = none}, 1);
    check({.selected = 0xffff1234}, 0);
    check({.old_graph = none}, 1);
    check({.old_animation = 0xffff0000}, 1);
    check({.old_animation = 0x10000, .selected = 0x20000, .transition_animation = 0x30000}, 1);
    check({.options = 0x420, .transition_animation = none}, 0);
    check({.options = 0x420, .transition_animation = none, .stopped = true}, 1);
    check({.options = 0x420, .transition_animation = none, .no_transition_flag = true}, 1);
    check({.options = 0x340, .overlay_phase = true}, 1);
    check({.options = 0x40, .fail_remap = true}, 1);
    check({.options = 0x260, .rewrite = true, .rebind = true}, 1);
    check({.options = 4, .miss = true, .alias = true}, 1);
    check({.prior = request}, 1);
    check({.views = Views::none, .late_transition = true}, 1);
    for (const auto obs : {Observe::plain, Observe::first_trace, Observe::second_trace,
         Observe::arbitrary_store, Observe::stale, Observe::other_image, Observe::mmx, Observe::silent})
        check({.observe = obs}, 1);
    for (const auto views : {Views::none, Views::short_read, Views::keys, Views::literal, Views::channel, Views::stack})
        check({.views = views}, 1);
    for (const auto next : continuations) {
        Case c;
        if (next == 0x1d53a4) c.options |= 0x10;
        if (next == 0x1d5635 || next == 0x1d5658) c.options |= 0x200;
        c.trace_after = next;
        check(c, 1);
        c.trace_after = 0;
        c.replace_after = next;
        check(c, 1);
        c.replace_after = 0;
        c.stop_child = next;
        check(c);
    }
    for (const auto caller : {0x169a56, 0x111bce}) {
        Case c;
        c.keys[3] = 0x0e000607;
        c.watch_scope = true;
        c.origin = caller;
        check(c, 1);
        c.trace_after = 0x1d53c9;
        check(c, 1);
        c.trace_after = 0;
        c.stop_child = 0x1d55f7;
        check(c);
    }
    for (Word value : {0u, 1u, 0x80000000u, 0xbf800000u, 0x413fffa0u, 0x413fff97u, 0x41400000u,
                       0x7f7fffffu, 0xff800000u, 0x7f800000u, 0x7fc12345u, 0xff801234u}) {
        for (Word opts : {0x220, 0x240, 0x260}) check({.options = opts, .old_frame = value}, 1);
    }
    prefixes({});
    prefixes({.options = 0x260, .start = 0x1d, .rewrite = true, .rebind = true});
    prefixes({.options = 0x14, .miss = true, .alias = true});
    prefixes({.options = 0x14, .graph = none});
    prefixes({.options = 0x420, .transition_animation = none});
    prefixes({.late_transition = true});
    prefixes({.release_transition = true});
}
void random_queries(unsigned count) {
    std::mt19937 random(0x1d5320);
    constexpr Word special[]{0, 0x80000000, one, 0xbf800000, 0x3f000000, 0x3fffffff, 1, 0x80000001,
        0x007fffff, 0x00800000, 0x7f7fffff, 0xff800000, 0x7f800000, 0x7f800001, 0x7fc12345, 0xffcabcde};
    auto number = [&]() -> Word { return random() & 1 ? special[random() & 15] : random(); };
    for (unsigned n = 0; n < count; ++n) {
        Case test;
        test.salt = random();
        test.options = random();
        if (n % 3) test.options &= ~0x18u;
        test.start = random();
        test.flags = random();
        test.old_flags = random();
        test.new_flags = random();
        test.transition_flags = random();
        test.csr = 0x1f80u | (random() & 0xe07fu);
        test.old_frame = number();
        test.old_frames = random() & (n % 2 ? 0x7fff : 0xffff);
        test.new_frames = random();
        if (n % 11 == 0) test.zero = number();
        if (n % 17 == 0) test.epsilon = number();
        if (n % 13 == 0) test.unit = number();
        if (n % 5 == 0) test.transition_animation = none;
        if (n % 7 == 0) test.blend_animation = none;
        if (n % 19 == 0) test.old_graph = none;
        if (n % 29 == 0) test.graph = none;
        if (n % 31 == 0) test.selected = 0xffff1234;
        test.miss = n % 23 == 0;
        test.stopped = random() & 1;
        test.no_transition_flag = random() & 1;
        test.rewrite = random() & 1;
        test.rebind = n % 37 == 0;
        test.fail_remap = n % 9 == 0;
        test.release_transition = n % 27 == 0;
        test.views = Views(random() % 7);
        for (unsigned i = 0; i < 3; ++i) {
            test.keys[i] = random();
            test.prior[i] = random() & 1 ? test.keys[i] : random();
        }
        if (n % 4 == 0) test.keys[3] = random();
        check(test);
    }
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    reference = std::string_view(argv[2]) == "reference";
    directed();
    random_queries(std::stoul(argv[1]));
    if (!reference && !counts.views) throw std::runtime_error("no ordinary animation views");
    if (!counts.late || !counts.restored || counts.activated != 42 || counts.stops < 20)
        throw std::runtime_error("missing channel or callback coverage");
    if (std::string_view(argv[2]) == "verify") {
        const auto &stats = native_frame_animation::summary();
        if (!stats.calls || !stats.resumed || !stats.children) throw std::runtime_error("verification incomplete");
    }
    std::printf("{\"cases\":%u,\"faults\":%u,\"child_stops\":%u,\"store_rejections\":%u,"
                "\"views\":%u,\"trace_activations\":%u,\"hits\":%u,\"misses\":%u,"
                "\"observer_snapshots\":%u,\"phase_restores\":%u,\"late_releases\":%u}\n",
        counts.total, counts.faults, counts.stops, counts.rejected, counts.views,
        counts.activated, counts.hits, counts.misses, counts.observed, counts.restored, counts.late);
}
