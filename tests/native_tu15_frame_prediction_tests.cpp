// Built by tools/validate_native_frame_prediction.py. Each side runs
// the same child scripts against the installed ABI, including real nested model
// traversal, mutation, visible faults and mid-call service changes.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "rendering/models/native_tu15_frame_prediction.hpp"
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
constexpr Word base = 0x64000000, list = base + 0x100, requests = base + 0x1fc,
               tags = base + 0x1000, model = base + 0x2100, groups = base + 0x2200,
               sections = base + 0x2600, links = base + 0x2ffd, stack = base + 0x5a00;
constexpr Word bitmap = base + 0x4000, pieces = base + 0x4700;
constexpr Word none = ~0u, datum = 0xf0020001u, selector = 0x1715a8u;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};
constexpr Word entries[]{0x171440, 0x1717b0};
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_requests };
struct Case {
    Word entry = 0x171440, salt = 0xaa72839b, csr = 0x1f80, cw = 0x27f, depth = 1;
    Word mode{}, count = 1, kind = 2, index = 0, group_count = 2, link_count = 2, section_count = 2;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool nested{}, overwrite{}, clobber{}, reselect{}, reordered{}, no_service{};
    Word bad_target{};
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
    bool tracing{}, second{}, native_run{};
    Word pc{}, failed{}, hardware{}, current{}, nested{};
    mutable unsigned views{};
    Snapshot final{};

    static Word position(Word address, std::size_t size) {
        const auto end = std::uint64_t(address) + size;
        if (address >= base && end <= base + 0x6000) return address - base;
        if (address == 0x4f0414 && size == 4) return 0x6040;
        if (address >= selector && end <= selector + 36) return 0x6000 + address - selector;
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
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if (test.views == Views::none || (test.views == Views::stack && a >= stack - 512) ||
            (test.views == Views::no_requests && a >= list && a < stack)) return {};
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


void service(WorldState &s, Word target, Word cleanup);

#include "prediction_fixture.inc"

void service(WorldState &s, Word target, Word cleanup) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto &test = bank.test;
    const Word next = bank.peek(s.gp[4]);
    bank.children.push_back({target, bank.pc, next, Snapshot::capture(s)});
    if (next == test.stop_child) throw Fault{3};
    if (target == 0x1717b0 && test.nested) {
        ++bank.nested;
        (bank.native_run ? native::run : original::run)(s, target);
    } else {
        if (test.overwrite) {
            bank.put(list, 0u);
            bank.put(model + 0x1c, 0u);
            bank.put(model + 0x24, 0u);
            bank.put(groups + 8, 0u);
        }
        if (test.reselect) {
            bank.put(list + 4, requests + 8);
            bank.put(model + 0x28, sections + 0x5c);
            bank.put(groups + 12, links + 16);
        }
        s.gp[0] = (test.salt & 0xffffff00u) | ((test.salt >> (bank.current++ & 31u)) & 1u);
        if (test.clobber) {
            s.gp[1] = test.salt;
            s.gp[2] = ~test.salt;
            s.flags.load(test.salt);
            std::memset(s.xmm, int(test.salt >> 24), sizeof s.xmm);
        }
        s.pop();
        s.gp[4] += cleanup;
    }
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
    for (Word i = 0; i < std::size(table); ++i)
        put(selector + i * 4, test.bad_target ? test.bad_target : table[(i + test.reordered) % std::size(table)]);
    put(0x4f0414, tags);
    put(tags + 16 + 8, model);
    put(model + 0x1c, test.group_count);
    put(model + 0x20, groups);
    put(model + 0x24, test.section_count);
    put(model + 0x28, sections);
    put(model + 0x48, bitmap);
    put(model + 0xa0, pieces);
    put(list, test.count);
    put(list + 4, requests);
    for (Word i = 0; i < 12; ++i) {
        put(requests + i * 8, std::uint16_t(test.kind + i));
        put(requests + i * 8 + 2, std::uint16_t(test.index + i));
        put(requests + i * 8 + 4, datum);
        put(groups + i * 16 + 8, i == 0 ? test.link_count : (i & 1));
        put(groups + i * 16 + 12, links + i * 16);
        put(links + i * 16 + 4, std::uint16_t(test.index - i));
    }
    put(stack, 0x123000u);
    put(stack + 4, test.entry == 0x171440 ? list : test.mode);
    if (!test.no_service) services.required_owner = [this](SourcePhysicsContactMemory &memory,
        const SourcePhysicsContactRuntimeCall &call, SourcePhysicsContactRuntimeAbi &abi,
        const SourcePhysicsContactRecordObserver &observer) {
        if (call.instruction != 0x1714ac || call.target != 0x3bca0 || call.tail)
            throw std::logic_error("incorrect prediction service");
        WorldState child{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        child.load(abi);
        service(child, call.target, 0);
        abi = child.save();
    };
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
    native_run = use_native;
    s.gp = {datum, test.salt, ~test.salt, 0x52076ed0, stack, 0xdd58c9e7, base, test.mode};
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
        const std::string_view what = error.what();
        if (what == "Unbound TU1.5 contact dispatch target") failed = 5;
        else if (what == "Required original solver dispatch target unavailable") failed = 6;
        else if (what == "Required original contact runtime callee unavailable") failed = 7;
        else if (what == "Required original active MMX callee owner unavailable") failed = 8;
        else throw;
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
    unsigned nested{}, required{}, submissions{}, children{}, cleared{};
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
    std::fprintf(stderr, "prediction mismatch %s, entry %x, case %u, mode %x, salt %x, stop %u, "
        "cursor %x/%x, faults %u/%u\n", reason, a.test.entry, counts.total, a.test.mode, a.test.salt,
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
    if (!expected && a.final.gp[4] != stack + 8)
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
            counts.required += child.target == 0x3bca0;
            counts.submissions += child.target == 0x1307c0;
            ++counts.children;
        }
        counts.nested += a.nested;
        counts.cleared += !(a.final.gp[0] & 0xffu);
    }
    return {unsigned(a.accesses.size()), unsigned(a.writes.size())};
}

void exercise(Case test, bool faults = true) {
    for (auto views : {Views::all, Views::none, Views::short_read, Views::ordinary_page, Views::stack, Views::no_requests}) {
        test.views = views;
        check(test);
    }
    test.views = Views::all;
    for (auto observe : {Observe::plain, Observe::first_trace, Observe::second_trace, Observe::arbitrary_store,
                         Observe::silent, Observe::stale, Observe::other_image, Observe::mmx}) {
        if (observe == Observe::mmx && test.mode == 2) continue;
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
    for (Word kind = 0; kind <= 9; ++kind) {
        Case test{.kind = kind, .index = 0xffff};
        exercise(test);
        test.salt = none;
        test.reordered = true;
        test.clobber = true;
        exercise(test);
    }
    for (Word mode : {0u, 1u, 2u, 3u, 0x12340001u}) {
        Case test{.mode = mode, .count = 9, .kind = 0, .index = 0x8000, .nested = true};
        exercise(test);
        test.entry = 0x1717b0;
        exercise(test);
        test.group_count = none;
        test.section_count = none;
        exercise(test);
    }
    exercise({.count = 0});
    exercise({.count = none});
    exercise({.entry = 0x1717b0, .mode = 1, .link_count = none});
    exercise({.kind = 0xffff, .index = 0x7fff});
    exercise({.count = 4, .kind = 1, .nested = true, .overwrite = true});
    exercise({.mode = 1, .count = 5, .kind = 2, .nested = true, .reselect = true});
    check({.mode = 2, .kind = 0, .no_service = true}, 7);
    check({.mode = 2, .kind = 0, .observe = Observe::mmx}, 8);
    check({.bad_target = 0x13579135}, 5);
    check({.bad_target = 0x12f7d6}, 6);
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
    std::mt19937 source{0x1717b017};
    const auto random = [&] { return Word(source()); };
    for (unsigned i = 0; i < cases; ++i) {
        Case test{};
        test.entry = entries[i % std::size(entries)];
        test.salt = random();
        test.csr = 0x1f80 | (random() & 0xe07f);
        test.cw = 0x27f | (random() & 0xc00);
        test.depth = random() % 7;
        test.mode = (random() & 0xffff0000) | (random() % 5);
        test.count = random() % 10;
        test.kind = (random() & 7u) ? random() % 10 : random();
        test.index = random();
        test.group_count = random() % 5;
        test.link_count = random() % 5;
        test.section_count = random() % 5;
        test.clobber = random() & 1;
        test.reordered = random() & 1;
        test.nested = random() & 1;
        test.overwrite = !(random() & 3);
        test.reselect = !(random() & 3);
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
    if (!counts.required || !counts.submissions || !counts.cleared || !counts.nested ||
        counts.activated != 2 * std::size(continuations) || counts.stops != std::size(continuations) ||
        !counts.rejected || !counts.children || (!reference && std::string_view(argv[2]) == "native" && !counts.views))
        return 3;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"required\":%u,\"submissions\":%u,"
                "\"cleared\":%u,\"nested\":%u,\"children\":%u,\"returns\":%zu}\n",
                counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
                counts.observed, counts.required, counts.submissions, counts.cleared,
                counts.nested, counts.children, reached.size());
}
