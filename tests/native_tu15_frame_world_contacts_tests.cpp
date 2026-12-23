// Built by tools/validate_native_frame_world_contacts.py. Each side runs
// the same child scripts against the installed ABI, including direct and
// virtual calls, mutation, visible faults and mid-call service changes.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_frame_world_contacts.hpp"
#include "physics/runtime/native_tu15_frame_world_update.hpp"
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
#include "world_contacts_fixture.inc"
using Registers = native_object_tick_detail::Registers<ObservedWorldState>;
struct Snapshot : Registers {
    Word x87;
    static Snapshot capture(const ObservedWorldState &s) {
        return {Registers::capture(s), source_x87_exception_flags()};
    }
    bool same(const Snapshot &other) const { return x87 == other.x87 && Registers::same(other); }
};
constexpr Word base = 0x64000000, first = base + 0x100, second_body = base + 0x200;
constexpr Word candidate = base + 0x300, contact = base + 0x400, descriptor = base + 0x500;
constexpr Word owner = base + 0x600, methods = base + 0x700, result = base + 0x800;
constexpr Word fs = base + 0x900, constraint = base + 0xa00, world = base + 0xc00;
constexpr Word old_body = base + 0xe00, listener = base + 0xf00, other = base + 0x1000;
constexpr Word rows = base + 0x1100, reserved = base + 0x1500;
constexpr Word list = base + 0x1ffd, handles = base + 0x2400, stack = base + 0x6100;
constexpr Word region = base + 0x2800, bucket = region + 28, peer = base + 0x2a00;
constexpr Word added = base + 0x2c00, removed = base + 0x2cc0, existing = base + 0x2e00;
constexpr Word arena = base + 0x3000, fresh = base + 0x3400, scratch = base + 0x3800;
constexpr Word records = base + 0x3a00, handlers = base + 0x3b00, factory = base + 0x3c00;
constexpr Word agent = base + 0x3d00, predicate = base + 0x3e00, table = base + 0x4000;
constexpr Word bodies = base + 0x4500, agent_methods = base + 0x4800;
constexpr Word none = ~0u, one = 0x3f800000, half = 0x3f000000;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};

Word arguments(Word entry) {
    switch (entry) {
    case 0x2295f0: return 4;
    case 0x313ef0: case 0x31d210: case 0x31d360: return 4;
    case 0x3136b0: return 8;
    case 0x31d980: return 16;
    case 0x31f6c0: case 0x31f770: return 12;
    case 0x312320: case 0x322060: case 0x3220d0: case 0x312220: case 0x313240: return 4;
    default: return 0;
    }
}
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_records };

struct Case {
    Word entry = 0x379070, salt = 0xf04a9b12, csr = 0x1f80, cw = 0x27f, depth = 1;
    Word count = 7, mask = 7, mode{}, skew{}, offset{};
    Word refs = 1, capacity = 7, found = 2;
    Word incoming = 2, outgoing = 2, previous = 2;
    Word left = one, right = half, threshold = 0x3d800000, cutoff = half;
    Word x = one, y{}, z{}, x2 = one, y2{}, z2{}, gains[3]{one, one, one};
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool selected = true, overwrite{}, clobber{}, alias{}, invalid{}, queued{};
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
        if (end <= 0x40) return 0x7800 + address;
        constexpr Word external[]{0x46a180, 0x55d700, 0x4500b4, 0x46a0d0, 0x48d1b0, 0x48cf90, 0x46a130, 0x56b170,
                                  0x4650e0, 0x5563c0, 0x44c5ec, 0x465030, 0x487eb0, 0x487c90, 0x465090, 0x563e30,
                                  0x48c938, 0x487638, 0x41b6c4, 0x41f134};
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
        if (test.overwrite && (pc == 0x184dd3 || pc == 0x1839b3))
            put(test.observe == Observe::other_image ? 0x5563c0 : 0x55d700, test.salt);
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
    void populate_pairs(Word sp);
    bool ordered() const;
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
    if (target == 0x313240) {
        bank.children.push_back({target, 0x312263, next, Snapshot::capture(s)});
        if (test.stop_child == 0x312263) throw Fault{3};
        ++bank.nested;
        return (bank.native_run ? native::run : original::run)(s, target);
    }
    const Route *route{};
    for (const auto &r : routes) if ((disc ? r.resume : r.next) == next) route = &r;
    if (!route || (site ? route->site != site || route->direct : target != route->direct))
        throw std::logic_error("wrong World child route");
    bank.children.push_back({target, route->site, next, Snapshot::capture(s)});
    if (next == test.stop_child) throw Fault{3};
    site = route->site;
    if (site == 0x378f92 || site == 0x378fea) {
        if (target != selected(0x31d360, s.image)) throw std::logic_error("unexpected pair receiver");
        target = 0x31d360;
    }
    if (site == 0x31d502) {
        if (target != selected(0x31f770, s.image)) throw std::logic_error("unexpected pair constructor");
        target = 0x31f770;
    }
    if (target == 0x379070 || target == 0x31f6c0 || target == 0x322590 || target == 0x322060 ||
        target == 0x3220d0 || target == 0x312320 || target == 0x312220 || target == 0x379140 ||
        target == 0x378eb0 || target == 0x31d360 || target == 0x31d210 || target == 0x3136b0 ||
        target == 0x31f770 || target == 0x313ef0 || target == 0x313f80) {
        ++bank.nested;
        (bank.native_run ? native::run : original::run)(s, target);
    } else {
        Word answer = test.salt;
        switch (site) {
        case 0x313f3f: answer = arena; break;
        case 0x313fcc: case 0x314006: case 0x31daee: break;
        case 0x31db03: answer = fresh; break;
        case 0x31d4a5:
            if (test.overwrite) bank.put(bank.peek(s.gp[4] + 4) + 48, std::uint8_t(1));
            break;
        case 0x3136d4: case 0x31d227: {
            const auto array = bank.peek(s.gp[4] + 4);
            bank.put(array, reserved + (site == 0x31d227 ? 0x300 : 0x400));
            bank.put(array + 8, 0x80000020u);
            break;
        }
        case 0x378f77: case 0x378fcf: case 0x31d5a2:
            answer = bank.peek(s.gp[4] + 4);
            bank.put(answer, std::uint8_t(test.mask & 1));
            break;
        case 0x378f48: case 0x379014: break;
        case 0x31d51b: answer = 2; break;
        case 0x31d524: answer = 3; break;
        case 0x31d543: answer = test.mode & 1 ? 0 : agent; break;
        case 0x31d569: answer = test.mode & 8 ? 6 : 3; break;
        case 0x31d581: answer = test.mode & 16 ? 6 : 2; break;
        case 0x31d5d0: break;
        case 0x31f7a7:
            answer = constraint;
            if (test.overwrite) bank.put(owner + 8, other);
            break;
        case 0x31233c: case 0x313265: {
            const auto array = bank.peek(s.gp[4] + 4);
            if (bank.peek(s.gp[4] + 8) != 4) throw std::logic_error("unexpected listener stride");
            bank.put(array, reserved + (array == world + 0x114 ? 0x200 : array == other + 136 ? 0x100 : 0));
            bank.put(array + 8, 0x80000020u);
            if (test.overwrite) bank.put(array + 4, 1u);
            break;
        }
        case 0x322095: case 0x322105: answer = (answer & ~255u) | ((test.mode >> 2) & 1); break;
        case 0x3220b6: case 0x322126: break;
        case 0x31b93c:
            if (test.overwrite) bank.put(disc ? 0x487c90 : 0x48cf90, test.salt);
            break;
        case 0x229644:
            if (target != (disc ? 0x229740u : 0x22e040u))
                throw std::logic_error("bad group predicate");
            answer = (answer & ~255u) | (test.mask & 1);
            if (test.overwrite) bank.put(candidate + 28, test.right);
            break;
        case 0x2296e3: answer = (answer & ~255u) | ((test.mask >> 1) & 1); break;
        default: throw std::logic_error("unexpected contact service");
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
    }
    if (next == test.trace_after) bank.tracing = true;
    if (next == test.replace_after) bank.install_replacement();
}

void dispatch(ObservedWorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("unexpected contact tail");
    switch (site) {
    case 0x31d51b: case 0x31d524: case 0x31d543: case 0x31d569:
    case 0x31d581: case 0x31d5d0: return service(s, target, site, 0);
    case 0x313f3f: case 0x378f48: case 0x378f92: case 0x378fea: case 0x379014:
        return service(s, target, site, 4);
    case 0x313fcc: case 0x31db03: return service(s, target, site, 8);
    case 0x314006: case 0x31daee: case 0x31d502: case 0x31d5a2: case 0x378f77: case 0x378fcf:
        return service(s, target, site, 12);
    case 0x31b93c: case 0x31f7a7: return service(s, target, site, 8);
    case 0x3220b6: case 0x322126: return service(s, target, site, 4);
    case 0x229644: return service(s, target, site, 44);
    default: throw std::logic_error("unexpected contact dispatch");
    }
}

bool Bank::ordered() const {
    auto pair = [&](Word i) {
        const auto slot = list + i * 8;
        return std::pair{peek(peek(slot) + 4), peek(peek(slot + 4) + 4)};
    };
    for (Word i = 1; i < test.count; ++i)
        if (pair(i) < pair(i - 1)) return false;
    return true;
}

void Bank::populate_pairs(Word sp) {
    const auto image = test.observe == Observe::other_image ? SourcePhysicsContactImage::MapPack11 :
        SourcePhysicsContactImage::TitleUpdate15;
    put(selected(0x487638, image), descriptor);
    put(selected(0x41b6b4, image) + 16, selected(0x31f6b0, image));
    put(descriptor, methods);
    put(descriptor + 8, arena);
    put(descriptor + 12, test.mode & 4 ? 0u : 1024u);
    put(descriptor + 20, test.mode & 1 ? arena : fresh);
    for (Word i = 0; i < 44; i += 4) put(methods + i, 0x700000u + i);
    put(methods + 4, selected(0x31d360, image));
    put(owner, agent_methods);
    put(owner + 8, contact);
    put(agent_methods + 4, selected(0x31f770, image));
    put(region + 104, existing);
    put(region + 108, test.previous);
    put(region + 112, test.capacity);
    put(bucket, methods);
    put(bucket + 4, world);
    put(bucket + 124, factory);
    put(bucket + 128, existing);
    put(bucket + 132, existing + test.previous * 16);
    put(bucket + 136, arena);
    put(factory, table);
    put(table + 12, owner);
    put(table + 396 + (2 * 32 + 3) * 4, 0x724510u);
    put(world + 204, factory);
    put(world + 208, predicate - 8);
    put(world + 312, handlers);
    put(world + 592, predicate);
    put(predicate, agent_methods + 64);
    put(agent_methods + 64, 0x700190u);
    put(agent_methods + 68, 0x700194u);
    put(agent + 8, test.mode & 32 ? 0u : owner);
    put(handlers + 36, bucket);
    for (const auto entity : {first, second_body}) {
        put(entity + 60, candidate);
        put(entity + 64, std::uint8_t(test.mode & 128));
        put(entity + 68, entity == first || !test.queued ? region : peer);
        put(entity + 72, std::uint8_t(0));
        put(entity + 136, entity == first ? rows : rows + 0x100);
        put(entity + 140, 0u);
        put(entity + 144, 16u);
    }
    put(candidate, methods);
    put(region + 36, none);
    put(region + 48, std::uint8_t(1));
    put(peer + 36, 1u);
    put(peer + 41, std::uint8_t(0));
    put(peer + 48, std::uint8_t(!(test.mode & 2)));
    put(peer + 116, rows + 0x200);
    put(peer + 120, test.count);
    put(peer + 124, test.capacity);
    put(world + 32, rows + 0x300);
    put(world + 36, test.count);
    put(world + 40, test.capacity);
    for (Word i = 0; i < 12; ++i) {
        const auto body = bodies + i * 48;
        put(body, candidate);
        put(body + 20, i);
        put(body + 24, 1u);
        put(body + 32, i & 1 ? first : second_body);
    }
    auto pair = [&](Word slot, Word index) {
        put(slot, bodies + index * 48 + 16);
        put(slot + 4, bodies + index * 48 + 64);
    };
    for (Word i = 0; i < test.previous; ++i) {
        pair(existing + i * 16, i * 3);
        put(existing + i * 16 + 8, test.salt);
        put(existing + i * 16 + 12, ~test.salt);
    }
    pair(added, 7);
    pair(added + 8, 3);
    pair(removed, 1);
    pair(removed + 8, 5);
    put(records, arena);
    put(records + 8, test.capacity);
    put(records + 12, arena);
    put(records + 16, test.count);
    switch (test.entry) {
    case 0x313ef0: put(sp + 4, test.count); break;
    case 0x3136b0: put(sp + 4, first); put(sp + 8, second_body); break;
    case 0x31d210: case 0x31d360:
        put(sp + 4, added);
        pair(added, test.mode & 64 ? 3 : 1);
        if (test.mode & 256) put(added + 4, bodies + 5 * 48 + 16);
        if (test.invalid) put(added, 0u);
        break;
    case 0x31d980:
        put(sp + 4, added);
        put(sp + 8, test.incoming);
        put(sp + 12, removed);
        put(sp + 16, test.outgoing);
        break;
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
    put(disc ? 0x4650e0 : 0x46a180, 0x3a83126fu);
    put(disc ? 0x5563c0 : 0x55d700, test.threshold);
    put(disc ? 0x44c5ec : 0x4500b4, 0x41800000u);
    put(disc ? 0x465030 : 0x46a0d0, one);
    put(disc ? 0x465090 : 0x46a130, 0x3e800000u);
    put(disc ? 0x563e30 : 0x56b170, test.cutoff);
    switch (test.entry) {
    case 0x31d360: case 0x31d980: case 0x3136b0: case 0x31d210: case 0x313ef0: case 0x313f80:
        populate_pairs(sp);
        break;
    case 0x31f770: case 0x31f6c0: case 0x322590: case 0x322060:
    case 0x3220d0: case 0x312320: case 0x312220: case 0x313240: {
        const auto a = test.mode & 1 ? 0u : listener;
        const auto b = test.mode & 2 ? 0u : test.alias ? listener : other;
        put(disc ? 0x487638 : 0x48c938, descriptor);
        put(descriptor, methods);
        put(methods + 16, 0x1e7080u);
        put(methods, 0x1e7084u);
        put(owner + 8, contact);
        put(first + 32, a);
        put(second_body + 32, b);
        put(world + 0x114, rows + 0x300);
        put(world + 0x118, test.count);
        put(world + 0x11c, test.capacity);
        for (Word i = 0; i < 0x120; i += 4) put(constraint + i, test.salt + i);
        for (const auto body : {listener, old_body, other}) {
            put(body, methods);
            put(body + 6, std::uint16_t(test.refs));
            put(body + 8, test.queued ? world : 0u);
            const auto list_start = rows + (body - old_body);
            put(body + 136, list_start);
            put(body + 140, test.count);
            put(body + 144, test.capacity);
            for (Word i = 0; i < test.count; ++i)
                put(list_start + i * 4, i == test.found ? constraint : 0x3100000u + i);
        }
        if (test.entry == 0x31f770) {
            put(sp + 4, first);
            put(sp + 8, second_body);
            put(sp + 12, test.salt);
        } else if (test.entry == 0x31f6c0) {
            put(sp + 4, contact);
            put(sp + 8, a);
            put(sp + 12, b);
        } else if (test.entry == 0x322060 || test.entry == 0x3220d0) {
            put(constraint + (test.entry == 0x322060 ? 12 : 16),
                test.mode & 2 ? 0u : test.alias ? listener : old_body);
            put(sp + 4, a);
        } else {
            put(sp + 4, test.entry == 0x313240 ? listener : constraint);
        }
        break;
    }
    case 0x379070:
        put(sp + 4, test.invalid ? 0xfffffffcu : list);
        put(sp + 8, 0u);
        put(sp + 12, test.count - 1);
        put(sp + 16, test.salt);
        for (Word i = 0; i < 2 * test.count; ++i) {
            const auto handle = handles + 16 * i;
            put(list + i * 4, handle);
            const auto id = test.mode == 1 ? i : test.mode == 2 ? ~i :
                test.mode == 3 ? test.salt : ((test.salt ^ i) * 0xcdd13cdfu) & test.mask;
            put(handle + 4, id);
        }
        break;
    case 0x183960:
        put(first + 60, first + 96);
        put(second_body + 60, second_body + 96);
        put(first + 96 + 44, test.left);
        put(second_body + 96 + 44, test.right);
        put(sp + 4, second_body);
        break;
    case 0x31b8d0:
        put(disc ? 0x487eb0 : 0x48d1b0, descriptor);
        put(disc ? 0x487c90 : 0x48cf90, methods);
        put(sp + 4, contact);
        put(sp + 8, first);
        put(sp + 12, test.salt);
        put(sp + 16, test.left);
        put(sp + 20, test.right);
        put(contact + 16, descriptor + (test.mode & 1));
        put(contact + 28, test.mode & 2 ? second_body : first);
        put(contact + 36, owner);
        put(owner, methods);
        put(methods + 8, 0x723814u);
        break;
    case 0x2295f0:
        put(sp + 4, (test.salt & ~255u) | ((test.mask >> 2) & 1));
        for (Word i = 0; i < 160; i += 4) {
            put(contact + i, test.salt * (i + 11u));
            put(candidate + i, ~test.salt * (i + 7u));
        }
        put(candidate + 28, test.x);
        put(candidate + 32, test.y);
        put(candidate + 36, test.z);
        for (Word i = 0; i < 3; ++i) put(candidate + 40 + 4 * i, test.gains[i]);
        put(contact + 92, test.left);
        put(contact + 96, test.right);
        put(contact + 100, test.threshold);
        put(contact + 104, test.x2);
        put(contact + 108, test.y2);
        put(contact + 112, test.z2);
        break;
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
    ObservedWorldState *state{};
    SourcePhysicsContactRecordObserver observer = [this, &state](const SourcePhysicsContactRecordStore &event) {
        writes.push_back(event);
        observed.push_back(Snapshot::capture(*state));
        if (writes.size() == test.reject_store) throw Fault{4};
    };
    if (test.observe == Observe::silent) { observer = {}; services.instruction = {}; }
    const auto image = test.observe == Observe::other_image ? SourcePhysicsContactImage::MapPack11 :
        SourcePhysicsContactImage::TitleUpdate15;
    ObservedWorldState s{*this, observer, services, image};
    state = &s;
    if (test.observe == Observe::stale) install_replacement();
    native_run = use_native;
    s.selected_observation_pcs = test.selected;
    s.gp = {first, test.alias ? result : result + 4, test.invalid ? 0xfffffffeu : result,
            contact, stack + test.skew, 0xdd58c9e7, candidate, test.salt};
    switch (test.entry) {
    case 0x31d360: s.gp[1] = bucket; break;
    case 0x31d980: s.gp[1] = region; break;
    case 0x3136b0: s.gp[1] = world; break;
    case 0x31d210: s.gp[1] = peer; break;
    case 0x313ef0: case 0x313f80: s.gp[1] = records; break;
    case 0x31f770: s.gp[1] = owner; break;
    case 0x31f6c0: case 0x322590: case 0x322060: case 0x3220d0: s.gp[1] = constraint; break;
    case 0x312320: case 0x312220: s.gp[1] = listener; break;
    case 0x313240: s.gp[1] = world; break;
    }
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
    unsigned pairs{}, sorted{}, scaled{}, accepted{}, matches{}, bound{}, nested{}, children{};
    unsigned constraints{}, tails{}, listeners{}, queued{};
    unsigned agents{}, deferred{}, merges{}, published{}, allocations{};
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
    std::fprintf(stderr, "World contact mismatch %s, entry %x, case %u, flags %x, salt %x, stop %u, "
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
    if (!b.views && a.accesses != b.accesses) {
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
    if (!reference && !b.failed && test.observe == Observe::live && test.views == Views::all && !b.views)
        mismatch("expected direct read", a, b);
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
    if (!expected && a.final.gp[4] != stack + test.skew + 4 + arguments(test.entry))
        mismatch("caller stack", a, b);
    if (test.trace_after || test.replace_after) {
        Word observed = test.trace_after | test.replace_after;
        if (!test.selected) {
            for (const auto &r : routes) if (r.next == observed) observed = r.resume;
        }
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
        if (test.entry == 0x379070) {
            if (!a.ordered() || !b.ordered()) mismatch("pair order", a, b);
            ++counts.sorted;
        }
        if (test.entry == 0x183910) counts.accepted += a.final.gp[0] & 1;
        if (test.entry == 0x2295f0) counts.matches += a.final.gp[0] & 1;
        for (const auto &child : a.children) {
            if (child.pc == 0x312263) ++counts.tails;
            else if (test.observe == Observe::live && !test.trace_after && !test.replace_after)
                reached.try_emplace(child.next, test);
            ++counts.children;
        }
        counts.nested += a.nested;
        for (const auto &event : a.writes) {
            counts.pairs += event.instruction == 0x37cbab;
            counts.scaled += event.instruction == 0x184df8 || event.instruction == 0x184e12;
            counts.bound += event.instruction == 0x31f4d5;
            counts.constraints += event.instruction == 0x32328e;
            counts.listeners += event.instruction == 0x315e3d;
            counts.queued += event.instruction == 0x316df2;
            counts.agents += event.instruction == 0x3210de;
            counts.deferred += event.instruction == 0x320dd9;
            counts.merges += event.instruction == 0x317247;
            counts.published += event.instruction == 0x3216cc;
            counts.allocations += event.instruction == 0x321696;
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
    for (Word entry : entries) exercise({.entry = entry});
    for (Word mode : {1, 2, 8, 24, 32, 64, 128})
        exercise({.entry = 0x31d360, .mode = mode, .clobber = true, .queued = true});
    exercise({.entry = 0x31d360, .previous = 0});
    exercise({.entry = 0x31d360, .mode = 320, .previous = 3});
    exercise({.entry = 0x31d360, .mode = 2, .overwrite = true, .queued = true});
    check({.entry = 0x31d360, .previous = 0, .invalid = true}, 2);
    exercise({.entry = 0x31d980, .incoming = 0, .outgoing = 0});
    exercise({.entry = 0x31d980, .incoming = 0, .outgoing = 2});
    exercise({.entry = 0x31d980, .mode = 5, .capacity = 0, .outgoing = 0});
    exercise({.entry = 0x31d980, .mask = 0, .capacity = 0x80000000, .overwrite = true});
    exercise({.entry = 0x313ef0, .mode = 4});
    exercise({.entry = 0x313f80, .mode = 1});
    exercise({.entry = 0x313f80, .count = 0, .capacity = 0x80000000});
    for (Word entry : {0x31f770, 0x31f6c0, 0x322060, 0x3220d0}) {
        exercise({.entry = entry, .mode = 4, .capacity = 0x80000007, .overwrite = true, .clobber = true});
        exercise({.entry = entry, .mode = 1, .refs = 65535, .queued = true});
        exercise({.entry = entry, .mode = 2, .alias = true});
        exercise({.entry = entry, .mode = 3});
        exercise({.entry = entry, .refs = 0, .alias = true, .queued = true});
    }
    exercise({.entry = 0x312220, .count = 0});
    exercise({.entry = 0x312220, .found = 17, .queued = true});
    exercise({.entry = 0x313240, .capacity = 0x80000007, .overwrite = true});
    check({.entry = 0x312220, .stop_child = 0x312263, .queued = true}, 3);
    for (Word mode : {0, 1, 2, 3}) {
        exercise({.entry = 0x379070, .count = 10, .mask = none, .mode = mode, .skew = 3});
        exercise({.entry = 0x31b8d0, .mode = mode, .overwrite = true, .clobber = true});
    }
    exercise({.entry = 0x379070, .count = 1});
    exercise({.entry = 0x379070, .count = 15, .mask = 0x1, .skew = 12});
    for (Word entry : {0x183910, 0x183960}) {
        exercise({.entry = entry, .left = 0});
        exercise({.entry = entry, .right = 0});
        exercise({.entry = entry, .left = one, .right = one});
        exercise({.entry = entry, .left = 0x42000000, .right = one});
        exercise({.entry = entry, .left = one, .right = 0x42000000, .overwrite = true, .alias = true});
        exercise({.entry = entry, .left = 0x7f810234, .right = 0xffc10001});
    }
    for (Word mask : {0, 1, 2, 3, 5, 7}) {
        exercise({.entry = 0x2295f0, .mask = mask, .x = 0x41200000});
        exercise({.entry = 0x2295f0, .mask = mask, .x = one, .x2 = 0, .clobber = true});
    }
    exercise({.entry = 0x2295f0, .cutoff = 0x42000000, .x2 = 0, .overwrite = true});
    check({.entry = 0x379070, .invalid = true}, 2);
    check({.entry = 0x183960, .invalid = true}, 2);
}

void callbacks() {
    for (const auto &route : routes) {
        const auto next = route.next;
        if (!reached.contains(next)) {
            std::fprintf(stderr, "missing continuation %x\n", next);
            std::exit(2);
        }
        auto test = reached.at(next);
        for (bool selected : {false, true}) {
            test.selected = selected;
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
    std::mt19937 source{0x18396099};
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
        test.depth = random() % 7;
        test.count = 1 + random() % 19;
        test.mask = random();
        test.mode = random() % 5;
        test.skew = random() & 15;
        test.capacity = (random() & 1 ? test.count : random() & 31) | (random() & 0x80000000u);
        test.refs = random() & 1 ? random() & 3 : random();
        test.found = random() % (test.count + 1);
        test.queued = random() & 1;
        if (test.entry == 0x31d360 || test.entry == 0x31d980) {
            test.incoming = random() % 3;
            test.outgoing = random() % 3;
            test.previous = random() % 4;
            test.mode = random() & 511;
        }
        test.left = value();
        test.right = value();
        test.threshold = random() & 1 ? value() : 0x3d800000;
        test.cutoff = value();
        test.x = value();
        test.y = value();
        test.z = value();
        test.x2 = value();
        test.y2 = value();
        test.z2 = value();
        for (auto &gain : test.gains) gain = value();
        test.selected = random() & 1;
        test.overwrite = random() & 1;
        test.clobber = random() & 1;
        test.alias = random() & 1;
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
    if (!counts.pairs || !counts.scaled || !counts.bound || !counts.nested ||
        !counts.accepted || !counts.matches || !counts.sorted ||
        !counts.tails || !counts.constraints || !counts.listeners || !counts.queued ||
        !counts.agents || !counts.deferred || !counts.merges || !counts.published || !counts.allocations ||
        counts.activated != 4 * std::size(routes) || counts.stops != 2 * std::size(routes) + 1 ||
        !counts.rejected || !counts.children || (!reference && !counts.views)) return 3;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"sorted\":%u,\"pairs\":%u,\"scaled\":%u,"
                "\"accepted\":%u,\"matches\":%u,\"bound\":%u,"
                "\"constraints\":%u,\"tails\":%u,\"listeners\":%u,\"queued\":%u,"
                "\"agents\":%u,\"deferred\":%u,\"merges\":%u,\"published\":%u,\"allocations\":%u,"
                "\"nested\":%u,\"children\":%u,\"returns\":%zu}\n",
                counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
                counts.observed, counts.sorted, counts.pairs, counts.scaled,
                counts.accepted, counts.matches, counts.bound,
                counts.constraints, counts.tails, counts.listeners, counts.queued,
                counts.agents, counts.deferred, counts.merges, counts.published, counts.allocations,
                counts.nested, counts.children, reached.size());
}
