// Compiled by tools/validate_native_frame_world_observed_tu15.py. The installed
// and original functions run independently over the same Phantom call scripts.
#include "physics/runtime/native_tu15_frame_world_observed.hpp"
#include "physics/runtime/native_tu15_frame_world_contacts.hpp"
#include "physics/runtime/native_tu15_frame_world_update.hpp"
#include "physics/runtime/native_tu15_frame_world_queries.hpp"
#include "physics/runtime/native_tu15_world_object_bitmap_scan.hpp"
#include "physics/runtime/native_tu15_world_object_row_vector.hpp"
#include "physics/runtime/native_tu15_world_object_distance.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"

#include <cstdio>
#include <map>
#include <random>
#include <set>

namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;
using Half = std::uint16_t;
using Byte = std::uint8_t;
#include "world_observed_fixture.inc"

using Adapter = PhysicsInstructionRemapTu15;
using Registers = native_object_tick_detail::Registers<ObservedWorldState>;
struct Snapshot : Registers {
    Word status;
    static Snapshot capture(const ObservedWorldState &s) {
        return {Registers::capture(s), source_x87_exception_flags()};
    }
    bool operator==(const Snapshot &other) const {
        return status == other.status && Registers::same(other);
    }
};
constexpr Word base = 0x64000000, fs = base + 0x40, stack = base + 0x5f80;
constexpr Word object = base + 0x400, body = base + 0x800, methods = base + 0xa00;
constexpr Word source = base + 0x1000, output = base + 0x1800, rows = base + 0x2000;
constexpr Word data = base + 0x3000, list = base + 0x4000, table = base + 0x4800;
constexpr Word one = 0x3f800000, half = 0x3f000000, none = ~0u, key = 0x53ca0001;
constexpr Word service_sites[]{0x38846e, 0x21f590, 0x33b595};
constexpr Word other_sites[]{0x38846e, 0x21f590, 0x1e0a69};
const Owner &owner(Word entry) {
    for (const auto &o : owners) if (o.id == entry) return o;
    throw std::logic_error("unknown owner");
}
Word cleanup(Word entry) {
    switch (entry) {
    case 0x31b950: case 0x322590: return 0;
    case 0x1dc1a0: case 0x27da90: case 0x2e5f50: case 0x31f6c0: case 0x31f770: return 12;
    default: return 4;
    }
}

enum class Change {
    none, first, second, replace, unbound, expired, thread, sites, literal, observer, changed, missing,
    arbitrary, identity, count
};
enum class View { ordinary, disabled, short_read, pages };
enum class RouteKind { phantom, canonical, selected };
struct Case {
    Word entry{}, mask{}, seed = 0x499534e3, skew{}, depth = 1;
    Word csr = 0x1f80, cw = 0x27f, left = one, right = half;
    Word stop{}, fault{}, reject{}, after{};
    Change change{};
    View view{};
    RouteKind route{};
    bool clobber{}, mmx{}, disc{};
};
struct Access {
    Word pc, address, width;
    bool write;
    bool operator==(const Access &) const = default;
};
struct Child {
    Word pc, target, site, next;
    Snapshot state;
    bool operator==(const Child &) const = default;
};
struct Failure { Word kind; };
struct Bank : SourcePhysicsContactMemory {
    const Case &test;
    std::array<std::byte, 0x9000> bytes{};
    std::unique_ptr<SourceDirectPageIndex> pages;
    mutable std::vector<Access> accesses;
    mutable unsigned views{}, resumed_views{};
    std::vector<Child> children;
    std::vector<SourcePhysicsContactRecordStore> stores;
    std::vector<Snapshot> events;
    std::vector<Word> traces;
    std::vector<Adapter::Binding> changed;
    SourcePhysicsWorldRuntimeServices upstream, bound;
    bool first{}, second{}, changed_policy{};
    Word pc{}, failure{};
    Snapshot initial{}, final{};

    static Word position(Word address, std::size_t width) {
        const auto end = std::uint64_t(address) + width;
        if (address >= base && end <= base + 0x6000) return address - base;
        if (address >= 0x4f6000 && end <= 0x4f8000) return 0x6000 + address - 0x4f6000;
        if (end <= 16) return 0x8000 + address;
        if (address >= 0x50eb00 && end <= 0x50ee00) return 0x8100 + address - 0x50eb00;
        constexpr Word external[]{0x46a0d0, 0x46a0dc, 0x46a0ec, 0x46a130, 0x46a104, 0x455dc4, 0x231038,
            0x474d04, 0x474d10, 0x4ecc10, 0x4f54f4, 0x474c24, 0x48d1b0, 0x48d0a0, 0x48c938, 0x4f9b5c,
            0x52d68c, 0x52d690, 0x52be5c, 0x23103c};
        if (width <= 4)
            for (Word i = 0; i < std::size(external); ++i)
                if (address == external[i]) return 0x8500 + 4 * i;
        return none;
    }
    Word access(Word address, std::size_t n, bool write) const {
        accesses.push_back({pc, address, Word(n), write});
        if (accesses.size() == test.fault) throw Failure{1};
        if (accesses.size() > 4096) throw std::logic_error("unbounded fixture");
        const auto offset = position(address, n);
        if (offset == none) throw Failure{2};
        return offset;
    }
    void read(Word address, std::span<std::byte> out) const override {
        const auto offset = access(address, out.size(), false);
        std::memcpy(out.data(), bytes.data() + offset, out.size());
    }
    void write(Word address, std::span<const std::byte> in) override {
        const auto offset = access(address, in.size(), true);
        std::memcpy(bytes.data() + offset, in.data(), in.size());
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if (test.view == View::disabled || !n) return {};
        const auto offset = position(a, n);
        if (offset == none) return {};
        if (test.view == View::short_read) return std::span(bytes).subspan(offset, n - 1);
        ++views;
        resumed_views += changed_policy;
        accesses.push_back({pc, a, Word(n), false});
        return std::span(bytes).subspan(offset, n);
    }
    template<class T> void put(Word address, T value) {
        const auto offset = position(address, sizeof value);
        if (offset == none) throw std::logic_error("invalid fixture write");
        std::memcpy(bytes.data() + offset, &value, sizeof value);
    }
    Word peek(Word address) const {
        Word value;
        const auto offset = position(address, sizeof value);
        if (offset == none) throw std::logic_error("invalid fixture read");
        std::memcpy(&value, bytes.data() + offset, sizeof value);
        return value;
    }
    explicit Bank(const Case &input);
    void change(Word resume = 0);
    void run(bool candidate);
};

Bank::Bank(const Case &input) : test(input) {
    if (test.view == View::pages) {
        pages = std::make_unique<SourceDirectPageIndex>();
        auto &block = pages->blocks[base >> 22];
        block = std::make_unique<SourceDirectPageIndex::Block>();
        for (Word i = 0; i < 6; ++i) (*block)[i] = {bytes.data() + i * 4096, true};
        direct_pages_ = pages.get();
    }
    const Word sp = stack + test.skew, mask = test.mask;
    for (auto [address, value] : constants) put(address, value);
    put(fs, test.seed);
    put(sp, 0x4ce4b1u);
    put(sp + 4, output);
    put(sp + 8, source);
    put(sp + 12, body);
    put(object, methods);
    put(object + 8, body);
    put(body, methods);
    put(source + 32, data);
    put(output + 32, rows);
    put(0x48c938, body);
    for (Word i = 0; i < 5; ++i) put(methods + i * 4, 0x338880u + i * 16);
    switch (test.entry) {
    case 0x1dc1a0: {
        put(sp + 8, none);
        put(sp + 12, source);
        put(0x474d04, table);
        put(0x474d10, table + 16);
        put(table + 24, one);
        put(0x4ecc10, table + 32);
        put(table + 32 + 44, data);
        put(output + 64, body);
        put(body + 48, list);
        put(body + 52, mask & 32 ? 0u : 3u);
        put(list + 16, mask & 16 ? 0x1234u : 0x2003u);
        put(source + 4, mask & 8 ? 1u << 18 : 0u);
        put(source + 136, rows);
        put(source + 140, mask & 1 ? (mask >> 10) % 4 : 11u);
        for (Word i = 0; i < 11; ++i) {
            const Word row = rows + 72 * i;
            put(row + 12, i);
            put(data + i * 8 + 6, Half(i == 2 ? 0 : i));
            put(row + 69, Byte((mask & 2) || i == 10 ? 2 : 255));
            const bool selected = i < 4 && !(mask & 4);
            put(row + 68, Byte(selected ? 32 : 0));
            put(row + 40, selected || !(mask & 64) ? test.left : 0u);
            put(row + 44, selected || !(mask & 64) ? test.right : 0u);
            put(row + 48, mask & 128 ? 0u : half);
        }
        break;
    }
    case 0x2287a0: {
        put(sp + 4, key);
        put(0x52d68c, table);
        put(table + 68, output - 160);
        put(0x52be5c, table + 128);
        put(table + 128 + 68, source);
        put(0x4f9b5c, table + 256);
        put(table + 256 + 68, rows);
        put(0x52d690, table + 384);
        put(table + 384 + 68, data);
        put(output + 3, Byte(mask & 1 ? 255 : 4));
        put(output + 36, 0xabcd0000u);
        for (Word i = 0; i < 4; ++i) put(output + 48 + 4 * i, mask & (2u << i) ? none : i);
        put(output + 8, Half(mask & 32 ? 0 : mask & 64 ? 2 : 1));
        put(output + 13, Byte(mask & 128 ? 3 : 255));
        put(output + 16, Byte(mask & 256 ? 0 : 1));
        put(output + 20, test.left);
        put(source + 32, 0x50230000u);
        put(source + 136, rows + 256);
        put(source + 140, mask & 512 ? 0u : 3u);
        put(rows + 256 + 72 + 8, key);
        put(source + 124, list);
        put(source + 128, mask & 1024 ? 0u : 2u);
        put(list + 12 + 4, key);
        put(data + 2, Half(mask & 2048 ? 0 : mask & 4096 ? 3 : 1));
        put(data + 4, mask & 8192 ? none : key);
        put(data + 8, key);
        put(data + 12, 0x43fe0002u);
        break;
    }
    case 0x22c660:
        put(sp + 4, mask & 1);
        put(0x4f54f4, object);
        put(object + 36, 64u);
        put(object + 56, mask & 2 ? 0u : 37u);
        put(object + 68, mask & 4 ? 0u : rows);
        put(object + 72, table);
        put(table, 0x80000003u);
        put(table + 4, 0x19u);
        put(0x474c24, Half(mask & 8 ? 0xffffu : 1u));
        put(0x23103c, 0x23100bu);
        put(source, test.right);
        put(source + 4, test.left);
        put(source + 8, one);
        for (Word i = 0; i < 37; ++i) {
            put(rows + 64 * i + 40, Half(i == 1 ? 0xffff : i % 4));
            const Word v = 0x4f64a4 + 0x358 * (i % 4) + 184;
            put(v, test.left);
            put(v + 4, test.right);
            put(v + 8, one);
        }
        break;
    case 0x31b950:
        put(output + 28, mask & 1 ? source : none);
        put(output + 16, mask & 2 ? body : table);
        put(output + 36, body);
        put(0x48d1b0, table);
        put(0x48d0a0, list);
        break;
    case 0x2e5f50:
        put(source + 28, mask & 1 ? 2u : key);
        put(body + 28, mask & 2 ? key : 17u);
        put(object + 24, test.seed);
        put(object + 28, ~test.seed);
        break;
    case 0x312320:
        put(object + 136, rows);
        put(object + 140, 2u);
        put(object + 144, mask & 1 ? 3u : 0x80000002u);
        break;
    case 0x322060: case 0x3220d0:
        put(sp + 4, mask & 1 ? 0u : output);
        put(object + (test.entry == 0x322060 ? 12 : 16), mask & 2 ? 0u : body);
        put(body + 6, Half(mask & 4 ? 2 : 1));
        put(output + 6, Half(mask & 8 ? 0xffff : 1));
        break;
    }
}

void Bank::change(Word resume) {
    changed_policy = true;
    auto &policy = upstream.instruction_cursor;
    switch (test.change) {
    case Change::first: first = true; break;
    case Change::second: second = true; break;
    case Change::replace:
        upstream.instruction = [this](Word next) { traces.push_back(pc = next); };
        break;
    case Change::unbound: upstream.instruction = {}; break;
    case Change::expired: policy.position = nullptr; break;
    case Change::thread: policy.executor = {}; break;
    case Change::sites: policy.service_sites = other_sites; break;
    case Change::literal: policy.literal_service_sites = false; break;
    case Change::observer: policy.observation_only_stores = false; break;
    case Change::changed: case Change::missing: {
        const auto key = resume ? resume : test.entry;
        changed.assign(std::begin(remap), std::end(remap));
        const auto row = std::find_if(changed.begin(), changed.end(), [key](auto r) { return r.key == key; });
        if (row == changed.end()) throw std::logic_error("fixture missing instruction");
        if (test.change == Change::missing) changed.erase(row);
        else row->value += 17;
        bound.instruction = Adapter{&upstream, changed};
        break;
    }
    case Change::arbitrary:
        bound.instruction = [this](Word next) { traces.push_back(pc = next); };
        break;
    case Change::identity: policy.callback_type = nullptr; break;
    default: throw std::logic_error("invalid policy change");
    }
}

void service(ObservedWorldState &s, Word target, Word site, Word args) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto &test = bank.test;
    const auto sp = s.gp[4], next = bank.peek(sp);
    const Route *route{};
    for (const auto &r : routes) if (r.next == next) route = &r;
    if (!route || (site ? route->site != site || route->direct : target != route->direct))
        throw std::logic_error("unexpected World child");
    bank.children.push_back({bank.pc, target, route->site, next, Snapshot::capture(s)});
    if (next == test.stop || test.stop == none) throw Failure{3};
    if (test.clobber) {
        s.gp[0] = test.seed;
        s.gp[1] = ~test.seed;
        s.gp[2] = test.seed + 1;
        s.flags.load(test.seed);
        std::memset(s.xmm, int(test.seed & 255), sizeof s.xmm);
    }
    switch (route->site) {
    case 0x1dc508:
        bank.put(s.gp[3], test.left);
        bank.put(s.gp[3] + 4, test.right);
        bank.put(s.gp[3] + 8, test.mask & 128 ? 0u : half);
        s.gp[0] = test.mask & 256 ? 0 : 1;
        break;
    case 0x228917:
        bank.put(bank.peek(sp + 12), test.seed);
        bank.put(bank.peek(sp + 16), ~test.seed);
        break;
    case 0x31f7a7: s.gp[0] = data; break;
    case 0x31233c: bank.put(object + 136, list); break;
    case 0x322095: case 0x322105: s.gp[0] = (test.mask >> 4) & 1; break;
    }
    s.pop();
    s.gp[4] += args;
    if (next == test.after) bank.change(route->resume);
}
void dispatch(ObservedWorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("unexpected World tail");
    switch (site) {
    case 0x1dc298: case 0x22883f: case 0x228855: case 0x3220b6: case 0x322126:
        return service(s, target, site, 4);
    case 0x1dc508: case 0x228923: case 0x2289ba: case 0x2289ce:
        return service(s, target, site, 0);
    case 0x228917: return service(s, target, site, 16);
    case 0x228933: return service(s, target, site, 12);
    case 0x31b9b1: case 0x27da9f: case 0x31f7a7:
        return service(s, target, site, 8);
    default: throw std::logic_error("unexpected World dispatch");
    }
}

void Bank::run(bool candidate) {
    upstream.instruction = [this](Word site) {
        pc = site;
        if (first || second) traces.push_back(site);
    };
    upstream.instruction_cursor = {&pc, &first, &second, service_sites, std::this_thread::get_id(),
                                  &upstream.instruction.target_type(), true, true};
    bound = upstream;
    if (test.route == RouteKind::phantom) bound.instruction = Adapter{&upstream, remap};
    ObservedWorldState *state{};
    SourcePhysicsContactRecordObserver observer = [this, &state](const SourcePhysicsContactRecordStore &entry) {
        stores.push_back(entry);
        events.push_back(Snapshot::capture(*state));
        if (stores.size() == test.reject) throw Failure{4};
    };
    const auto image = test.disc ? SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15;
    ObservedWorldState s{*this, observer, bound, image};
    state = &s;
    s.selected_observation_pcs = test.route == RouteKind::selected;
    if (!test.after && test.change != Change::none) change();
    s.gp = {test.seed, object, ~test.seed, source, stack + test.skew, 0xc01f42ec, test.seed, test.seed};
    s.fs_base = fs;
    s.other_flags = 0x202;
    s.flags.load(test.seed);
    s.fp = {};
    if (test.mmx) s.begin_mmx();
    else for (Word i = 0; i < test.depth; ++i) s.fp.push(1.25L + i);
    std::memset(s.xmm, int(test.seed & 255), sizeof s.xmm);
    const std::uint16_t cw = test.cw;
    std::uint16_t previous;
    asm volatile("fnstcw %0\n\tfnclex\n\tfldcw %1":"=m"(previous):"m"(cw):"memory");
    _mm_setcsr(test.csr);
    initial = Snapshot::capture(s);
    try {
        (candidate ? native::run : original::run)(s, test.entry);
    } catch (Failure e) {
        failure = e.kind;
    } catch (const std::runtime_error &e) {
        const std::string_view message = e.what();
        if (message == "Required original solver x87 stack-fault owner unavailable") failure = 5;
        else if (message == "Required original mixed MMX/x87 operation owner unavailable") failure = 6;
        else if (message == "Unbound TU1.5 phantom/world source observation") failure = 7;
        else if (message == "Required original solver dispatch target unavailable") failure = 8;
        else throw;
    }
    final = Snapshot::capture(s);
    _mm_setcsr(0x1f80);
    asm volatile("fnclex\n\tfldcw %0"::"m"(previous):"memory");
    if (s.active_mmx.has_value() != test.mmx) throw std::logic_error("unexpected MMX state");
}

bool reference;
std::map<Word, Case> reached;
std::set<Word> instructions;
struct Counts {
    Word cases{}, faults{}, views{}, observers{}, changes{}, entry_refused{}, children{}, rejected{}, stops{};
} counts;
void diff(const Snapshot &a, const Snapshot &b) {
    for (unsigned i = 0; i < 8; ++i) if (a.gp[i] != b.gp[i])
        std::fprintf(stderr, "GP %u %x/%x\n", i, a.gp[i], b.gp[i]);
    for (unsigned i = 0; i < 32; ++i) if (a.xmm[i] != b.xmm[i])
        std::fprintf(stderr, "XMM %u.%u %x/%x\n", i / 4, i % 4, a.xmm[i], b.xmm[i]);
    std::fprintf(stderr, "flags %x/%x, MXCSR %x/%x, x87 %x/%x\n", a.flags.bits(),
                 b.flags.bits(), a.mxcsr, b.mxcsr, a.status, b.status);
}
[[noreturn]] void mismatch(const char *reason, const Bank &a, const Bank &b) {
    const auto &t = a.test;
    std::fprintf(stderr, "World observed mismatch %s at %x mask %x seed %x view %d route %d policy %d "
                 "after %x fault %u reject %u case %u cursor %x/%x outcome %u/%u\n", reason, t.entry, t.mask,
                 t.seed, int(t.view), int(t.route), int(t.change), t.after, t.fault, t.reject, counts.cases,
                 a.pc, b.pc, a.failure, b.failure);
    if (!a.accesses.empty()) std::fprintf(stderr, "last access at %x address %x\n",
                                         a.accesses.back().pc, a.accesses.back().address);
    diff(a.final, b.final);
    std::exit(1);
}
struct Size { unsigned accesses, stores; };
Size check(Case t, Word expected = 0) {
    Bank a(t), b(t);
    a.run(false);
    b.run(true);
    ++counts.cases;
    if (a.failure != b.failure || a.pc != b.pc) mismatch("fault or cursor", a, b);
    if (!(a.final == b.final)) mismatch("registers", a, b);
    if (a.bytes != b.bytes || a.stores != b.stores) mismatch("stores", a, b);
    if (a.events != b.events) {
        for (std::size_t i = 0; i < std::min(a.events.size(), b.events.size()); ++i)
            if (!(a.events[i] == b.events[i])) {
                std::fprintf(stderr, "observer %zu\n", i);
                diff(a.events[i], b.events[i]);
                break;
            }
        mismatch("observer state", a, b);
    }
    if (a.children != b.children) mismatch("children", a, b);
    if (a.traces != b.traces) mismatch("trace", a, b);
    if (t.view != View::pages && a.accesses != b.accesses) {
        for (std::size_t i = 0; i < std::min(a.accesses.size(), b.accesses.size()); ++i) {
            auto x = a.accesses[i], y = b.accesses[i];
            if (x == y) continue;
            std::fprintf(stderr, "access %zu PC %x/%x address %x/%x\n", i, x.pc, y.pc, x.address, y.address);
            break;
        }
        mismatch("access order", a, b);
    }
    if (a.failure != expected) mismatch("fixture outcome", a, b);
    if (!expected && a.final.gp[4] != stack + t.skew + 4 + cleanup(t.entry))
        mismatch("stack cleanup", a, b);
    const bool eligible = !(reference && owner(t.entry).added) && !t.mmx && !t.disc &&
        (t.after || t.change == Change::none);
    if (eligible && !expected && !t.after && t.view == View::ordinary && !b.views)
        mismatch("expected native view", a, b);
    if ((!eligible && b.views) || b.resumed_views) mismatch("invalid admission", a, b);
    if (t.after) {
        if (!b.changed_policy) mismatch("missing policy transition", a, b);
        if (t.change == Change::first || t.change == Change::second || t.change == Change::replace)
            if (a.traces.empty() || a.traces.front() != t.after) mismatch("continuation", a, b);
        ++counts.changes;
    } else if (t.change != Change::none) {
        ++counts.entry_refused;
        if (t.change == Change::first) instructions.insert(a.traces.begin(), a.traces.end());
    } else if (!expected && t.route == RouteKind::phantom && t.view == View::ordinary) {
        for (const auto &child : a.children) reached.try_emplace(child.next, t);
    }
    counts.views += b.views;
    counts.observers += a.events.size();
    counts.children += a.children.size();
    counts.faults += expected != 0;
    counts.stops += expected == 3;
    counts.rejected += expected == 4;
    return {unsigned(a.accesses.size()), unsigned(a.stores.size())};
}

void admissions() {
    using namespace native_frame_world_queries;
    Case initial{};
    Bank bank(initial);
    Word pc{};
    SourcePhysicsContactRecordObserver obs = [](const auto &) {};
    bank.upstream.instruction = [&](Word next) { pc = next; };
    bank.upstream.instruction_cursor = {&pc, nullptr, nullptr, service_sites, std::this_thread::get_id(),
                                       &bank.upstream.instruction.target_type(), true, true};
    for (const auto &o : owners) {
        bank.bound.instruction = Adapter{&bank.upstream, remap};
        const auto delta = o.first - o.id;
        const auto sites = ObservedWorldState::world_observation_sites(o.first, o.last, delta);
        if (sites.size() != o.count || sites.front() != o.id || sites.back() + delta != o.last ||
            !ObservedWorldState::world_observation_sites(o.first, o.last + 1, delta).empty() ||
            !ObservedWorldState::world_observation_sites(o.first, o.last, delta - 1).empty())
            throw std::logic_error("bad World site range");
        WorldState ordinary(bank, obs, bank.bound, SourcePhysicsContactImage::TitleUpdate15);
        Queries<WorldState> regular{ordinary, nullptr, o.first, o.last, delta};
        if (regular.admit()) throw std::logic_error("unexpected regular WorldState admission");
        ObservedWorldState s(bank, obs, bank.bound, SourcePhysicsContactImage::TitleUpdate15);
        Queries<ObservedWorldState> query{s, nullptr, o.first, o.last, delta};
        if (!query.admit() || !query.remapped) throw std::logic_error("live remap rejected");
        s.selected_observation_pcs = true;
        if (query.admit()) throw std::logic_error("selected adapter accepted");
        s.selected_observation_pcs = false;
        s.image = SourcePhysicsContactImage::MapPack11;
        if (query.admit()) throw std::logic_error("other image accepted");
        s.image = SourcePhysicsContactImage::TitleUpdate15;
        bank.bound.instruction = Adapter{nullptr, remap};
        if (query.admit()) throw std::logic_error("expired upstream accepted");
        bank.bound.instruction = Adapter{&bank.upstream, {}};
        if (query.admit()) throw std::logic_error("expired table accepted");
        auto mapping = std::vector<Adapter::Binding>(std::begin(remap), std::end(remap));
        bank.bound.instruction = Adapter{&bank.upstream, mapping};
        auto last = std::find_if(mapping.begin(), mapping.end(), [&](auto r) { return r.key == sites.back(); });
        if (!query.admit()) throw std::logic_error("fresh upstream rejected");
        ++last->value;
        if (query.admit()) throw std::logic_error("changed tail accepted");
        --last->value;
        if (!query.admit()) throw std::logic_error("repaired mapping rejected");
        bank.bound.instruction = {};
    }
    if (pc || !bank.accesses.empty()) throw std::logic_error("admission effects");
}

void exercise(Case t, bool faults = false) {
    for (const auto view : {View::ordinary, View::disabled, View::short_read, View::pages}) {
        t.view = view;
        check(t);
    }
    t.view = View::ordinary;
    for (const auto route : {RouteKind::canonical, RouteKind::selected}) {
        t.route = route;
        check(t);
    }
    t.route = RouteKind::phantom;
    t.change = Change::first;
    check(t);
    t.change = Change::none;
    if (!faults) return;
    t.view = View::disabled;
    const auto size = check(t);
    for (Word i = 1; i <= size.accesses; ++i) {
        t.fault = i;
        check(t, 1);
    }
    t.fault = 0;
    t.view = View::ordinary;
    for (Word i = 1; i <= size.stores; ++i) {
        t.reject = i;
        check(t, 4);
    }
}
void directed() {
    admissions();
    for (const auto entry : entries) {
        exercise({.entry = entry}, true);
        exercise({.entry = entry, .mask = 1, .skew = 3});
        exercise({.entry = entry, .mask = 2, .clobber = true});
        exercise({.entry = entry, .mask = 4});
        exercise({.entry = entry, .mask = 16, .clobber = true});
        for (auto i = 1; i < int(Change::count); ++i) {
            const auto change = Change(i);
            check({.entry = entry, .change = change}, change == Change::missing ? 7 : 0);
        }
        check({.entry = entry, .mmx = true}, entry == 0x1dc1a0 || entry == 0x31b950 ? 6 : 0);
    }
    for (auto mask : {1u, 8u, 16u, 32u, 192u, 192u | 16u, 192u | 8u, 192u | 8u | 16u, 256u, 8u | 32u,
                      192u | 32u, 2u << 10 | 1u, 3u << 10 | 1u})
        exercise({.entry = 0x1dc1a0, .mask = mask, .skew = 11, .clobber = true}, true);
    exercise({.entry = 0x1dc1a0, .mask = 128, .left = 0, .right = 0}, true);
    for (auto mask : {31u, 32u, 64u, 128u, 256u, 512u, 1024u, 2048u, 4096u, 8192u, 12288u})
        exercise({.entry = 0x2287a0, .mask = mask, .skew = 2, .clobber = true}, true);
    exercise({.entry = 0x22c660, .mask = 8}, true);
    exercise({.entry = 0x31b950, .mask = 1}, true);
    check({.entry = 0x31b950, .depth = 8}, 5);
    check({.entry = 0x1dc1a0, .depth = 7}, 5);
    for (const auto &route : routes) {
        if (!reached.contains(route.next)) {
            std::fprintf(stderr, "missing World return %x\n", route.next);
            std::exit(2);
        }
        auto t = reached.at(route.next);
        for (bool clobber : {false, true}) {
            t.clobber = clobber;
            t.stop = route.next;
            check(t, 3);
            t.stop = 0;
            t.after = route.next;
            for (auto i = 1; i < int(Change::count); ++i) {
                t.change = Change(i);
                check(t, t.change == Change::missing ? 7 : 0);
            }
            t.after = 0;
            t.change = Change::none;
        }
    }
}

void randomized(unsigned samples) {
    std::mt19937 gen(0x902351b);
    constexpr Word values[]{0u, one, half, 0x80000000u, 0xbf800000u, 0x7f800000u, 0xff800000u,
                            1u, 0x7fc01010u, 0xffc02020u, 0x7fa00003u, 0x7f7fffffu};
    const auto random = [&] { return Word(gen()); };
    const auto value = [&] { return random() & 1 ? random() : values[random() % std::size(values)]; };
    for (unsigned i = 0; i < samples; ++i) {
        Case t{};
        t.entry = entries[i % std::size(entries)];
        t.mask = random();
        t.seed = random();
        t.skew = random() & 15;
        t.depth = random() % 7;
        t.csr = 0x1f80 | (random() & 0xe040);
        t.cw = 0x27f | (random() & 0xd00);
        t.left = value();
        t.right = value();
        t.view = View(random() % 4);
        t.clobber = random() & 1;
        if (t.entry == 0x1dc1a0 && (i % 7)) t.mask &= ~7u;
        if (t.entry == 0x22c660 && (i % 7)) t.mask &= ~14u;
        check(t);
    }
}
} // namespace

#ifdef HALO2_WORLD_OBSERVED_REPLAY
#include "native_tu15_frame_world_observed_replay.hpp"
#else
int main(int argc, char **argv) {
    if (argc != 3) return 2;
    reference = std::string_view(argv[2]) == "reference";
    directed();
    randomized(std::stoul(argv[1]));
    bool missing = false;
    for (const auto &o : owners) {
        auto sites = ObservedWorldState::world_observation_sites(o.first, o.last, o.first - o.id);
        for (auto canonical : sites) {
            const auto pc = canonical + o.first - o.id;
            if (instructions.contains(pc)) continue;
            missing = true;
            std::fprintf(stderr, "unreached original World PC %x\n", pc);
        }
    }
    if (missing) return 4;
    if (reached.size() != std::size(routes) || !counts.changes || !counts.views ||
        !counts.observers || !counts.rejected || !counts.faults) return 3;
    std::printf("{\"cases\":%u,\"sites\":%zu,\"returns\":%zu,\"changes\":%u,\"entry_refused\":%u,"
                "\"faults\":%u,\"stops\":%u,\"observer_rejections\":%u,\"views\":%u,"
                "\"observers\":%u,\"children\":%u}\n",
                counts.cases, instructions.size(), reached.size(), counts.changes, counts.entry_refused,
                counts.faults, counts.stops, counts.rejected, counts.views, counts.observers, counts.children);
}
#endif
