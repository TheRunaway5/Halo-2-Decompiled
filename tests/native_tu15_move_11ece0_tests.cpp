// Built by tools/validate_native_frame_move_11ece0.py, which authenticates
// the original bodies, inserts the real generated bindings, and supplies
// the original model lookup, basis and composition services.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_move_11ece0.hpp"
#include "physics/runtime/native_tu15_live_object_updates.hpp"
#include <bit>
#include <cstdio>
#include <cstring>
#include <random>
#include <string_view>

namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;
using Snapshot = native_object_tick_detail::Registers<WorldState>;
constexpr Word base = 0x64000000, scenario = base + 0x100, volumes = base + 0x400;
constexpr Word names = base + 0x600, header = base + 0x1100, rows = base + 0x1200;
constexpr Word tags = base + 0x1400, definition = base + 0x1500, model = base + 0x1600;
constexpr Word nodes = base + 0x1800, body = base + 0x2100, attachment = base + 0x2600;
constexpr Word rebound = base + 0x2a00, events = base + 0x2e00, clock_data = base + 0x2f00;
constexpr Word suppression = base + 0x3000, output = base + 0x3300, stack = base + 0x4100;
constexpr Word key = 0x71ef4321, handle = 0xceda0002, one = 0x3f800000, half = 0x3f000000;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};
using Point = std::array<Word, 3>;
using Matrix = std::array<Word, 13>;
constexpr Matrix identity{one, one, 0, 0, 0, one, 0, 0, 0, one, 0, 0, 0};
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, point, matrix, literal, extent };
struct Case {
    Word entry = 0x1f47e0, name = 0xffff, object = handle, named = 0xcafe0003, node = key;
    Word model_tag = 0xcade0006, index = 1, unit = one, salt = 0x357a915b, csr = 0x1f80;
    Point point{half, half, half}, extent{one, one, one};
    Matrix matrix = identity;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{}, fail_pc{};
    bool matrix_override{}, rebind{}, displaced{}, fallback_byte{};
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
    std::array<std::byte, 0x4400> data;
    mutable std::vector<Access> accesses;
    std::vector<SourcePhysicsContactRecordStore> writes;
    std::vector<Child> children;
    std::vector<Word> trace;
    SourcePhysicsWorldRuntimeServices services;
    bool tracing{}, second{};
    Word pc{}, failed{}, instructions{};
    mutable unsigned views{};
    Snapshot final{};

    static Word position(Word address, std::size_t size) {
        if (address >= base && std::uint64_t(address) + size <= base + 0x4400) return address - base;
        if (size != 4) return ~0u;
        switch (address) {
        case 0x46a0d0: return 0;
        case 0x4ecc20: return 4;
        case 0x4eaba0: return 8;
        case 0x4ecbd0: return 12;
        case 0x4f0414: return 16;
        case 0x51df54: return 20;
        case 0x52be6c: return 24;
        default: return ~0u;
        }
    }
    Word access(Word address, std::size_t size, bool write) const {
        accesses.push_back({pc, address, Word(size), write});
        const auto offset = position(address, size);
        if (accesses.size() == test.fail_access || (pc && pc == test.fail_pc)) throw Fault{1};
        if (offset == ~0u) throw Fault{2};
        return offset;
    }
    void read(Word address, std::span<std::byte> bytes) const override {
        const auto offset = access(address, bytes.size(), false);
        std::memcpy(bytes.data(), data.data() + offset, bytes.size());
    }
    void write(Word address, std::span<const std::byte> bytes) override {
        const auto offset = access(address, bytes.size(), true);
        std::memcpy(data.data() + offset, bytes.data(), bytes.size());
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if (test.views == Views::none || (test.views == Views::matrix && n == 52) ||
            (test.views == Views::point && a == body + 0x30) ||
            (test.views == Views::literal && a == 0x46a0d0) ||
            (test.views == Views::extent && a == volumes + 0x44 + 0x30)) return {};
        const auto offset = position(a, n);
        if (offset == ~0u) return {};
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
        put(0x4ecc20, scenario);
        put(0x4eaba0, names);
        put(0x4ecbd0, header);
        put(0x4f0414, tags);
        put(0x51df54, clock_data);
        put(0x52be6c, suppression);
        put(clock_data + 8, 1u);
        put(suppression, 0u);
        put(scenario + 0x230, 1u);
        put(scenario + 0x234, events);
        put(events, std::uint16_t(test.index));
        put(scenario + 0x10c, volumes);
        const Word row = volumes + 0x44;
        put(row + 4, std::uint16_t(test.name));
        put(row + 8, test.node);
        put(row + 12, Point{one, 0, 0});
        put(row + 24, Point{0, 0, one});
        put(row + 36, Point{});
        put(row + 48, test.extent);
        if (test.name < 0x280) put(names + test.name * 4, test.named);
        put(header + 0x44, rows);
        put(rows + 2 * 12 + 8, body);
        put(rows + 3 * 12 + 8, attachment);
        put(body + 0x30, test.point);
        put(tags + 4 * 16 + 8, definition);
        put(definition + 0x38, test.model_tag);
        put(tags + 6 * 16 + 8, model);
        put(model + 0x78, 2u);
        put(model + 0x7c, nodes);
        put(nodes, 1u);
        put(nodes + 0x5c, key);
        put(attachment, 0xc0010004u);
        put(attachment + 0x116, std::int16_t(-0x100));
        put(attachment - 0x100 + 52, identity);
        put(rebound + 0x116, std::int16_t(0x140));
        auto moved = identity;
        moved[10] = one;
        put(rebound + 0x140 + 52, moved);
        put(stack, 0xcafe1040u);
        put(stack + 4, test.index);
    }
    void install_replacement() {
        services.instruction = [this](Word site) { trace.push_back(pc = site); };
    }
    void run(bool native);
};

void call(WorldState &s, Word target, Word site, void (*function)(WorldState &)) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto next = bank.peek(s.gp[4]);
    bank.children.push_back({target, site, next, Snapshot::capture(s)});
    const auto &c = bank.test;
    if (next == c.stop_child) throw Fault{3};
    function(s);
    if (c.rebind && next == 0x11eb4c) {
        bank.put(rows + 3 * 12 + 8, rebound);
        s.gp[7] = 0x43210001; // only the signed low half selects a node
    }
    if (c.displaced && next == 0x11eb4c) {
        bank.put(attachment + 0x116, std::int16_t(-0x98));
        s.gp[7] = 0x4123ffff; // -0x98 - 52 == -0x100 + 52
    }
    if (next == 0x11ebb5 && c.matrix_override) bank.put(s.gp[4] + 12, c.matrix);
    if (next == 0x11ebb5 && c.fallback_byte) bank.put(s.gp[4] + 11, std::uint8_t(0x42));
    if (next == c.trace_after) bank.tracing = true;
    if (next == c.replace_after) bank.install_replacement();
}

#include "movement_fixture.inc"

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
    SourcePhysicsContactRecordObserver observer = [this](const SourcePhysicsContactRecordStore &event) {
        writes.push_back(event);
        if (writes.size() == test.reject_store) throw Fault{4};
    };
    if (test.observe == Observe::silent) { observer = {}; services.instruction = {}; }
    const auto image = test.observe == Observe::other_image ? SourcePhysicsContactImage::MapPack11 :
        SourcePhysicsContactImage::TitleUpdate15;
    WorldState s{*this, observer, services, image};
    if (test.observe == Observe::stale) install_replacement();
    s.gp = {test.object, 0xabbabaef, 0x43033741, output, stack, 0x74363232, 0xbacba987, test.object};
    if (test.entry == 0x11eab0 || test.entry == 0x11eba0) {
        s.gp[0] = test.index;
        s.gp[7] = body + 0x30;
    }
    s.fs_base = 0x71fef010;
    s.other_flags = 0x402;
    s.flags.load(test.salt);
    s.fp = {};
    if (test.observe == Observe::mmx) s.begin_mmx();
    else s.fp.push(1.25L);
    std::memset(s.xmm, int(test.salt & 255), sizeof s.xmm);
    _mm_setcsr(test.csr);
    try {
        switch (test.entry) {
        case 0x1f47e0: (use_native ? native::run_1f47e0 : original::run_1f47e0)(s); break;
        case 0x11ece0: (use_native ? native::body_11ece0 : original::body_11ece0)(s); break;
        case 0x11eba0: (use_native ? native::body_11eba0 : original::body_11eba0)(s); break;
        case 0x11eab0: (use_native ? native::body_11eab0 : original::body_11eab0)(s); break;
        default: throw std::logic_error("unexpected test entry");
        }
    } catch (Fault e) { failed = e.cause; }
    final = Snapshot::capture(s);
    _mm_setcsr(0x1f80);
}

struct Counts {
    unsigned total{}, faults{}, stops{}, rejected{}, views{}, activated{}, hits{}, misses{};
};
Counts counts;
bool reference{};
[[noreturn]] void mismatch(const char *reason, const Bank &a, const Bank &b) {
    std::fprintf(stderr, "movement mismatch %s, case %u, entry %x, name %x, stop %u, "
        "cursor %x/%x, result %x/%x, flags %x/%x, MXCSR %x/%x, faults %u/%u\n",
        reason, counts.total, a.test.entry, a.test.name, a.test.fail_access, a.pc, b.pc,
        a.final.gp[0], b.final.gp[0], a.final.flags.bits(), b.final.flags.bits(),
        a.final.mxcsr, b.final.mxcsr, a.failed, b.failed);
    for (unsigned i = 0; i != 32; ++i) if (a.final.xmm[i] != b.final.xmm[i])
        std::fprintf(stderr, "XMM %u.%u %x/%x\n", i / 4, i % 4, a.final.xmm[i], b.final.xmm[i]);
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
    if (a.children != b.children) mismatch("child", a, b);
    if (a.trace != b.trace) mismatch("trace", a, b);
    if (!b.views && a.accesses != b.accesses) mismatch("access order", a, b);
    if ((test.observe != Observe::live && test.observe != Observe::silent && b.views) ||
        (reference && b.views)) mismatch("unsupported admission", a, b);
    if (expected >= 0 && (a.failed || (a.final.gp[0] & 255) != Word(expected)))
        mismatch("fixture outcome", a, b);
    if (test.fail_access || test.fail_pc || test.reject_store || test.stop_child) {
        if (!a.failed) mismatch("requested fault absent", a, b);
    } else if (a.failed && test.index == 1) mismatch("unexpected fault", a, b);
    if (test.trace_after || test.replace_after) {
        if (a.trace.empty() || a.trace.front() != (test.trace_after | test.replace_after))
            mismatch("continuation", a, b);
        ++counts.activated;
    }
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

void directed() {
    check({}, 1);
    check({.name = 0}, 1);
    check({.name = 0x27f}, 1);
    check({.name = 0x280}, 0);
    check({.name = 0x8000}, 0);
    check({.name = 0xfffe}, 0);
    check({.object = ~0u}, 0);
    check({.name = 7, .named = ~0u}, 0);
    check({.name = 7, .node = 3}, 0);
    check({.name = 7, .model_tag = ~0u}, 0);
    check({.name = 7, .rebind = true}, 0);
    check({.name = 7, .displaced = true}, 1);
    check({.entry = 0x11eba0, .point = {}, .fallback_byte = true}, 0x42);
    check({.entry = 0x11ece0, .point = {}, .fallback_byte = true}, 1);
    check({.entry = 0x11eba0, .index = 0x40000001}, 1);
    check({.entry = 0x11eba0, .index = 0xffffffff});
    for (const auto entry : {0x1f47e0, 0x11ece0, 0x11eba0, 0x11eab0}) {
        for (const auto obs : {Observe::plain, Observe::first_trace, Observe::second_trace,
             Observe::arbitrary_store, Observe::stale, Observe::other_image, Observe::mmx, Observe::silent})
            check({.entry = Word(entry), .name = 3, .observe = obs}, 1);
    }
    for (const auto views : {Views::none, Views::literal, Views::matrix, Views::point, Views::extent})
        check({.name = 1, .views = views}, 1);
    for (const auto next : {0x11eb35, 0x11eb4c, 0x11eb72, 0x11eb88, 0x11ebb5, 0x11ed0a}) {
        const Word name = next == 0x11eb88 ? 0xffff : 0;
        check({.name = name, .trace_after = Word(next)}, 1);
        check({.name = name, .replace_after = Word(next)}, 1);
        check({.name = name, .stop_child = Word(next)});
    }
    for (unsigned axis = 0; axis != 3; ++axis) {
        for (const auto bits : {0u, 0x80000000u, one, 0x7f800000u, 0x7f800001u, 0x7fc11111u}) {
            Case edge;
            edge.point[axis] = bits;
            check(edge, 0);
            edge.point[axis] = half;
            edge.extent[axis] = bits == one ? half : bits;
            check(edge, bits == 0x7f800000u ? 1 : 0);
        }
        Case edge;
        edge.point[axis] = one - 1;
        check(edge, 1);
        edge.point[axis] = one + 1;
        check(edge, 0);
    }
    for (const auto value : {0, 0x8000, 0xfffe, 0xffff}) {
        const Case path{.name = Word(value), .views = Views::none};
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
    for (const auto pc : {0x11ecb4, 0x11ecbe, 0x11ecc8})
        check({.views = Views::extent, .fail_pc = Word(pc)});
}

void random_queries(unsigned count) {
    std::mt19937 random(0x11ece0);
    constexpr Word special[]{0, 0x80000000, one, 0xbf800000, half, 0x3fffffff, 1, 0x80000001,
        0x007fffff, 0x00800000, 0x7f7fffff, 0xff800000, 0x7f800000, 0x7f800001, 0x7fc12345, 0xffcabcde};
    auto number = [&]() -> Word { return random() & 1 ? special[random() & 15] : random(); };
    for (unsigned n = 0; n < count; ++n) {
        Case test;
        test.entry = n % 3 == 0 ? 0x1f47e0 : n % 3 == 1 ? 0x11ece0 : 0x11eba0;
        test.salt = random();
        test.name = n % 2 ? 0xffff : random() % 0x280;
        test.csr = 0x1f80u | (random() & 0xe07fu);
        test.matrix_override = true;
        if (n % 7 == 0) test.unit = number();
        if (n % 5 == 0) test.matrix[0] = number();
        else for (auto &value : test.matrix) value = number();
        for (auto &value : test.point) value = number();
        for (auto &value : test.extent) value = number();
        test.fallback_byte = n % 11 == 0;
        check(test);
    }
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    reference = std::string_view(argv[2]) == "reference";
    directed();
    random_queries(std::stoul(argv[1]));
    if (!reference && !counts.views) throw std::runtime_error("no ordinary native projection executed");
    if (std::string_view(argv[2]) == "verify") {
        const auto &stats = native_move_11ece0::summary();
        if (!stats.calls || !stats.resumes || !stats.children) throw std::runtime_error("verification incomplete");
    }
    std::printf("{\"cases\":%u,\"faults\":%u,\"child_stops\":%u,\"store_rejections\":%u,"
                "\"views\":%u,\"trace_activations\":%u,\"hits\":%u,\"misses\":%u}\n",
        counts.total, counts.faults, counts.stops, counts.rejected, counts.views,
        counts.activated, counts.hits, counts.misses);
}
