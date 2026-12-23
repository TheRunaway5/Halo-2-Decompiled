// Built by tools/validate_native_frame_world_heap.py. Each side runs
// the same child scripts against the installed ABI, including direct and
// virtual calls, mutation, visible faults and mid-call service changes.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_frame_world_heap.hpp"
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
#include "world_heap_fixture.inc"
using Registers = native_object_tick_detail::Registers<ObservedWorldState>;
struct Snapshot : Registers {
    Word x87;
    static Snapshot capture(const ObservedWorldState &s) {
        return {Registers::capture(s), source_x87_exception_flags()};
    }
    bool same(const Snapshot &other) const { return x87 == other.x87 && Registers::same(other); }
};
constexpr Word base = 0x64000000, allocator = base + 0x100, methods = base + 0x200;
constexpr Word pool = base + 0x500, body = base + 0x1000, fs = base + 0x1300;
constexpr Word previous = base + 0x1600, recovered = base + 0x1700, stack = base + 0x3100;
constexpr Word secondary = base + 0x2000, fallback = base + 0x2100, fixed = base + 0x2200;
constexpr Word list = pool, none = ~0u, one = 0x3f800000, half = 0x3f000000;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};
constexpr Word limits[]{8, 16, 32, 48, 64, 96, 128, 160, 192, 256, 320, 512, 1024, 2048, 4096, 8192};
Word arguments(Word entry) { return entry == 0x317bf0 ? 4 : 8; }

enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_records };

struct Case {
    Word entry = 0x317bf0, salt = 0xf04a9b12, csr = 0x1f80, cw = 0x27f, depth = 1;
    Word count = 96, mask = 0, mode = 2, skew{};
    Word left = one, right = half;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool overwrite{}, clobber{}, invalid{}, cross_thread{}, unknown_service{}, remapped = true;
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
    Word pc{}, failed{}, hardware{}, nested{};
    Word tails{};
    std::vector<PhysicsInstructionRemapTu15::Binding> changed;
    mutable unsigned views{};
    Snapshot final{};

    static Word position(Word address, std::size_t size) {
        const auto end = std::uint64_t(address) + size;
        if (address >= base && end <= base + 0x7000) return address - base;
        if (address >= pool + 0xf0200 && end <= pool + 0xf0600)
            return 0x7400 + address - pool - 0xf0200;
        constexpr Word external[]{0x48c938, 0x487638, 0x48d3de, 0x4880de,
            0x486064, 0x480d98, 0x486068, 0x480d9c, 0x48606c, 0x480da0, 0x486070, 0x480da4};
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
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if (test.views == Views::none || (test.views == Views::stack && a >= stack - 512) ||
            (test.views == Views::no_records && a >= list && a < stack)) return {};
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


void service(ObservedWorldState &s, Word target, Word site, Word cleanup) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto &test = bank.test;
    const auto next = bank.peek(s.gp[4]);
    const bool disc = s.image == SourcePhysicsContactImage::MapPack11;
    const Route *route{};
    for (const auto &r : routes) if ((disc ? r.resume : r.next) == next) route = &r;
    if (!route || (site ? route->site != site || route->direct : target != route->direct))
        throw std::logic_error("wrong World child route");
    bank.children.push_back({target, route->site, next, Snapshot::capture(s)});
    if (next == test.stop_child) throw Fault{3};
    site = route->site;
    if (site == 0x317c3d || site == 0x148a2c) {
        const Word entry = site == 0x317c3d ? 0x148a10 : 0x22e950;
        if (target != selected(entry, s.image)) throw std::logic_error("unexpected nested allocator");
        ++bank.nested;
        (bank.native_run ? native::run : original::run)(s, entry);
    } else {
        const auto sp = s.gp[4];
        switch (site) {
        case 0x317c16: s.gp[0] = 0; break;
        case 0x317c55:
            bank.put(s.gp[1], methods);
            bank.put(s.gp[1] + 6, std::uint16_t(test.mask & 32 ? 2 : 1));
            s.gp[0] = s.gp[1];
            break;
        case 0x317c67: bank.put(s.gp[1] + 84, bank.peek(sp + 4)); break;
        case 0x317c78: case 0x317cd2: s.gp[0] = test.mask >> 6 & 1; break;
        case 0x317ca3: case 0x317cec: break;
        case 0x148a3d: s.gp[0] = test.mask & 16 ? 0 : recovered; break;
        case 0x148a44: s.gp[0] = fallback; break;
        case 0x148a4f: s.gp[0] = recovered; break;
        default: throw std::logic_error("unexpected heap service");
        }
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

void dispatch(ObservedWorldState &s, Word target, Word site, bool tail) {
    if (tail && site == 0x148a5f) {
        auto &bank = static_cast<Bank &>(s.memory);
        if (target != 0x336644 || s.gp[1] != fixed) throw std::logic_error("fixed heap target");
        ++bank.tails;
        s.gp[0] = recovered;
        s.pop();
        s.gp[4] += 8;
        return;
    }
    if (tail) throw std::logic_error("unexpected heap tail");
    switch (site) {
    case 0x317c3d: case 0x148a2c: case 0x148a3d: case 0x148a4f: return service(s, target, site, 8);
    case 0x317c55: case 0x317c67: case 0x317ca3: case 0x317cec: return service(s, target, site, 4);
    case 0x317c16: case 0x148a44: return service(s, target, site, 0);
    default: throw std::logic_error("unexpected heap dispatch");
    }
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
    const bool disc = test.observe == Observe::other_image;
    const auto sp = stack + test.skew;
    put(sp, 0x4ce4b1u);
    put(fs, test.salt);
    put(sp + 4, test.entry == 0x317bf0 ? test.mode : test.count);
    put(sp + 8, test.salt);
    put(disc ? 0x487638 : 0x48c938, allocator);
    put(disc ? 0x4880de : 0x48d3de, std::uint16_t(test.salt));
    put(disc ? 0x480d98 : 0x486064, test.mask & 4 ? 1u : 2u);
    put(disc ? 0x480d9c : 0x486068, fixed);
    put(disc ? 0x480da0 : 0x48606c, pool);
    put(disc ? 0x480da4 : 0x486070, secondary);
    put(allocator, methods);
    put(pool, methods + 32);
    put(fixed, methods + 64);
    put(secondary, methods + 96);
    put(fallback, methods + 128);
    put(methods, 0x339988u);
    put(methods + 16, disc ? 0x148a10u : 0x149da0u);
    put(methods + 48, disc ? 0x22e950u : 0x233250u);
    put(methods + 80, 0x336644u);
    put(methods + 112, 0x336600u);
    put(methods + 144, 0x336688u);
    put(body + 84, test.mask & 128 ? 0u : previous);
    put(previous, methods);
    put(previous + 6, std::uint16_t(test.mask & 32 ? 2u : 1u));

    const auto index = [](Word n) {
        for (Word i = 0; i < std::size(limits); ++i)
            if (n <= limits[i]) return i + 1;
        return 0u;
    };
    const auto n = test.entry == 0x317bf0 ? 96u : test.count;
    if (n <= 512) put(pool + 0xac + n, std::uint8_t(index(n)));
    if (n >= 513 && n <= 8192) put(pool + 0x2b0 + (n - 1) / 1024 * 4, index(((n - 1) / 1024 + 1) * 1024));
    for (Word i = 1; i <= 16; ++i) {
        put(pool + 104 + i * 4, limits[i - 1]);
        put(pool + 36 + i * 4, test.mask & 1 ? recovered : 0u);
        put(pool + 0x2e8 + i * 4, test.salt);
        put(pool + 0xf0344 + i * 4, test.salt + 6);
        put(pool + 0xf0388 + i * 4, test.salt + 4);
    }
    put(pool + 0xf0340, test.mask & 8 ? 118u : 0u);
    put(pool + 0x2d0, test.salt);
    if (test.mask & 2) {
        put(pool + 32, pool + 0x4340);
        put(pool + 28, pool + 0x4340 + (test.overwrite ? 160 : 1024));
    }
    put(recovered, test.mode);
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
    if (test.cross_thread) services.instruction_cursor.executor = {};
    constexpr Word changed_sites[]{0x38846e, 0x21f590, 0x149dbf};
    if (test.unknown_service) services.instruction_cursor.service_sites = changed_sites;
    SourcePhysicsContactRuntimeServices bound = services;
    std::span<const PhysicsInstructionRemapTu15::Binding> mappings = remap;
    if (test.invalid) {
        changed.assign(mappings.begin(), mappings.end());
        for (auto &mapping : changed) if (mapping.key == test.entry) ++mapping.value;
        mappings = changed;
    }
    if (test.remapped) bound.instruction = PhysicsInstructionRemapTu15{&services, mappings};
    ObservedWorldState *state{};
    SourcePhysicsContactRecordObserver observer = [this, &state](const SourcePhysicsContactRecordStore &event) {
        writes.push_back(event);
        observed.push_back(Snapshot::capture(*state));
        if (writes.size() == test.reject_store) throw Fault{4};
    };
    if (test.observe == Observe::silent) { observer = {}; services.instruction = {}; }
    const auto image = test.observe == Observe::other_image ? SourcePhysicsContactImage::MapPack11 :
        SourcePhysicsContactImage::TitleUpdate15;
    ObservedWorldState s{*this, observer, bound, image};
    state = &s;
    if (test.observe == Observe::stale) install_replacement();
    native_run = use_native;
    s.selected_observation_pcs = false;
    s.gp = {0x12340001, test.entry == 0x317bf0 ? body : test.entry == 0x148a10 ? allocator : pool,
            ~test.salt, 0x55667788, stack + test.skew, 0xdd58c9e7, test.salt, test.salt};
    s.fs_base = fs;
    s.other_flags = 2;
    s.flags.load(test.salt);
    s.fp = {};
    if (test.observe == Observe::mmx) s.begin_mmx();
    else for (Word i = 0; i < test.depth; ++i) s.fp.push(1.25L + i);
    std::memset(s.xmm, int(test.salt & 255), sizeof s.xmm);
    std::memcpy(&s.xmm[0], &test.left, 4);
    std::memcpy(&s.xmm[1], &test.right, 4);
    const std::uint16_t control = test.cw;
    std::uint16_t previous;
    asm volatile("fnstcw %0\n\tfnclex\n\tfldcw %1":"=m"(previous):"m"(control):"memory");
    _mm_setcsr(test.csr);
    try {
        (use_native ? native::run : original::run)(s, test.entry);
    } catch (Fault e) { failed = e.cause; }
    catch (const std::runtime_error &error) {
        if (std::string_view(error.what()) == "Required original mixed MMX/x87 operation owner unavailable") failed = 6;
        else if (std::string_view(error.what()) == "Unbound TU1.5 contact dispatch target") failed = 7;
        else if (std::string_view(error.what()) == "Required original solver dispatch target unavailable") failed = 8;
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
    unsigned nested{}, children{}, tails{}, policies{}, fresh{}, reused{}, failed_heap{}, default_heap{};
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
    if (!a.accesses.empty()) {
        std::fprintf(stderr, "last original access %x/%u at %x, mode %u, observation %u\n",
            a.accesses.back().address, a.accesses.back().width, a.accesses.back().pc,
            a.test.mode, unsigned(a.test.observe));
        for (auto value : a.final.gp) std::fprintf(stderr, "%x ", value);
        std::fprintf(stderr, "\n");
    }
    std::fprintf(stderr, "World heap mismatch %s, entry %x, case %u, flags %x, salt %x, stop %u, "
        "cursor %x/%x, faults %u/%u\n", reason, a.test.entry, counts.total, a.test.mask, a.test.salt,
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
    if (a.observed.size() != b.observed.size()) mismatch("observer count", a, b);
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
    if (a.tails != b.tails || a.nested != b.nested || a.trace != b.trace) mismatch("trace", a, b);
    if (test.views != Views::ordinary_page && !b.views && a.accesses != b.accesses) {
        std::fprintf(stderr, "observer %u, views %u, accesses %zu/%zu\n", unsigned(test.observe),
            unsigned(test.views), a.accesses.size(), b.accesses.size());
        for (std::size_t i = 0; i < std::min(a.accesses.size(), b.accesses.size()); ++i) {
            const auto x = a.accesses[i], y = b.accesses[i];
            if (x == y) continue;
            std::fprintf(stderr, "first unequal access %zu, PC %x/%x, address %x/%x width %u/%u\n",
                         i, x.pc, y.pc, x.address, y.address, x.width, y.width);
            break;
        }
        mismatch("access order", a, b);
    }
    const bool live = !reference && test.observe == Observe::live && !test.invalid &&
        !test.cross_thread && !test.unknown_service && (test.remapped || test.entry == 0x317bf0);
    if (live && !b.failed && !test.trace_after && !test.replace_after && test.views == Views::all && !b.views)
        mismatch("expected direct read", a, b);
    if (!live && b.views) mismatch("unsupported admission", a, b);
}

struct Size { unsigned accesses, stores; };
Size check(const Case &test, Word expected = 0) {
    Bank a{test}, b{test};
    a.run(false);
    b.run(true);
    ++counts.total;
    compare(a, b);
    if (a.failed != expected) mismatch("fixture outcome", a, b);
    if (!expected && a.final.gp[4] != stack + test.skew + 4 + arguments(test.entry))
        mismatch("caller stack", a, b);
    if (test.trace_after || test.replace_after) {
        Word observed = test.trace_after | test.replace_after;
        if (a.trace.empty() || a.trace.front() != observed)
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
            counts.default_heap += child.pc == 0x148a44;
            ++counts.children;
        }
        counts.nested += a.nested;
        counts.tails += a.tails;
        counts.policies += test.entry == 0x317bf0;
        if (test.entry == 0x22e950) {
            if (!a.final.gp[0]) ++counts.failed_heap;
            else if (a.final.gp[0] == recovered) ++counts.reused;
            else ++counts.fresh;
        }
    }
    return {unsigned(a.accesses.size()), unsigned(a.writes.size())};
}

void exercise(Case test, bool faults = true) {
    for (auto views : {Views::all, Views::none, Views::short_read, Views::ordinary_page, Views::stack, Views::no_records}) {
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
        exercise({.entry = entry});
        exercise({.entry = entry, .mask = 1, .skew = 3});
        exercise({.entry = entry, .mask = 8 | 16, .clobber = true});
        check({.entry = entry, .mask = 4, .mode = 1, .invalid = true});
        check({.entry = entry, .cross_thread = true});
        check({.entry = entry, .unknown_service = true});
        check({.entry = entry, .remapped = false});
    }
    exercise({.entry = 0x317bf0, .mode = 1});
    exercise({.entry = 0x317bf0, .mask = 64, .mode = 1});
    exercise({.entry = 0x317bf0, .mask = 4});
    exercise({.entry = 0x317bf0, .mask = 128});
    exercise({.entry = 0x148a10, .mask = 4});
    exercise({.entry = 0x148a10, .count = 8193, .mask = 16});
    exercise({.entry = 0x22e950, .count = 8});
    exercise({.entry = 0x22e950, .count = 257, .mask = 2});
    exercise({.entry = 0x22e950, .count = 513});
    exercise({.entry = 0x22e950, .count = 1024, .mask = 8});
    exercise({.entry = 0x22e950, .count = 8192});
    exercise({.entry = 0x22e950, .count = 8193});
    for (auto limit : limits)
        for (Word n = limit - 1; n <= limit + 1; ++n)
            for (auto mask : {0u, 1u, 2u, 8u})
                check({.entry = 0x22e950, .count = n, .mask = mask});
}

void callbacks() {
    for (const auto &route : routes) {
        const auto next = route.next;
        if (!reached.contains(next)) {
            std::fprintf(stderr, "missing continuation %x\n", next);
            std::exit(2);
        }
        auto test = reached.at(next);
        for (bool clobber : {false, true}) {
            test.clobber = clobber;
            test.trace_after = next;
            check(test);
            test.trace_after = 0;
            test.replace_after = next;
            check(test);
            test.replace_after = 0;
            test.stop_child = next;
            check(test, 3);
            test.stop_child = 0;
        }
    }
}
void randomized(unsigned cases) {
    std::mt19937 source{0x28fc09};
    const auto random = [&] { return Word(source()); };
    for (unsigned i = 0; i < cases; ++i) {
        Case test{};
        test.entry = entries[i % std::size(entries)];
        test.salt = random();
        test.depth = random() % 8;
        test.mask = random();
        test.count = random() & 1 ? random() % 513 : random() % 9000;
        test.mode = random() % 4;
        test.skew = random() % 8;
        test.overwrite = random() & 1;
        test.clobber = random() & 1;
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
    if (!counts.failed_heap || !counts.fresh || !counts.default_heap || !counts.reused ||
        !counts.nested || !counts.tails || !counts.policies || !counts.faults || !counts.rejected ||
        (!reference && !counts.views)) return 3;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"nested\":%u,\"children\":%u,\"returns\":%zu,"
                "\"tails\":%u,\"policies\":%u,\"fresh\":%u,\"reused\":%u,"
                "\"exhausted\":%u,\"default_heap\":%u}\n", counts.total, counts.faults, counts.stops,
                counts.rejected, counts.views, counts.activated, counts.observed, counts.nested,
                counts.children, reached.size(), counts.tails, counts.policies, counts.fresh,
                counts.reused, counts.failed_heap, counts.default_heap);
}
