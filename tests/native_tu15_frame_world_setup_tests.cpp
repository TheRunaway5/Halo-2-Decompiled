// Built by tools/validate_native_frame_world_setup.py. Each side runs
// the same child scripts against the installed ABI, including direct and
// virtual calls, mutation, visible faults and mid-call service changes.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_frame_world_setup.hpp"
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
#include "world_setup_fixture.inc"
using Registers = native_object_tick_detail::Registers<ObservedWorldState>;
struct Snapshot : Registers {
    Word x87;
    static Snapshot capture(const ObservedWorldState &s) {
        return {Registers::capture(s), source_x87_exception_flags()};
    }
    bool same(const Snapshot &other) const { return x87 == other.x87 && Registers::same(other); }
};
constexpr Word none = ~0u, one = 0x3f800000, half = 0x3f000000;
constexpr Word base = 0x64000000, table = base + 0x100, data_table = base + 0x300;
constexpr Word fs = base + 0x900, first = base + 0xc00, list = base + 0x1000;
constexpr Word objects = base + 0x1500, components = base + 0x1900, tags = base + 0x1e00;
constexpr Word pool = base + 0x2000, stack = base + 0x6100, request = base + 0x3000;
constexpr Word row = base + 0x3200, axis = base + 0x3400, fallback = base + 0x3500;
constexpr Word body = base + 0x3800, island = base + 0x3c00, agent = base + 0x4000;
constexpr Word allocator = base + 0x4300, methods = base + 0x4400, listener = base + 0x4500;
constexpr Word pointers = base + 0x4600, grown = base + 0x4800, pair = base + 0x4a00;
constexpr Word owner = base + 0x4c00, target = base + 0x4e00, other = base + 0x5000;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};

Word arguments(Word entry) {
    switch (entry) {
    case 0x209040: return 4;
    case 0x315d50: return 8;
    case 0x31f740: case 0x2f2070: return 4;
    case 0x312010: case 0x3114f0: return 8;
    case 0x314020: case 0x3140f0: case 0x314180: case 0x2efb60: case 0x311680: case 0x3119f0: return 4;
    case 0x2e2530: return 12;
    case 0x2285a0: case 0x22a2a0: case 0x2dd590: return 8;
    default: return 0;
    }
}

enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_records };

struct Case {
    Word entry = 0x22e4e0, salt = 0xf04a9b12, csr = 0x1f80, cw = 0x27f, depth = 1;
    Word count = 2, mask = 0x3ff, mode{}, skew{}, offset{};
    Word left = one, right = half;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool selected = true, overwrite{}, clobber{}, alias{};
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
        if (address >= pool + 0xf0200 && end <= pool + 0xf0600)
            return 0x7400 + address - pool - 0xf0200;
        constexpr Word external[]{0x4f0414, 0x4eb114, 0x52be5c, 0x526248, 0x4ecbd0, 0x4e78d0,
            0x52d68c, 0x52648c, 0x46a0d0, 0x465030, 0x46a0ec, 0x46504c, 0x474d10, 0x46fc50,
            0x48c938, 0x487638, 0x46e44c, 0x46938c, 0x46a100, 0x465060,
            0x486070, 0x480da4, 0x486074, 0x480da8, 0x52d690, 0x526490};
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
    if (target == 0x2efac0) {
        ++bank.nested;
        (bank.native_run ? native::run : original::run)(s, target);
        return;
    }
    if (target == 0x3138e0) {
        ++bank.nested;
        if (next != 0x4ce4b1) throw std::logic_error("incorrect compaction tail");
        (bank.native_run ? native::run : original::run)(s, target);
        return;
    }
    const Route *route{};
    for (const auto &r : routes) if ((disc ? r.resume : r.next) == next) route = &r;
    if (!route || (site ? route->site != site || route->direct : target != route->direct))
        throw std::logic_error("wrong World child route");
    bank.children.push_back({target, route->site, next, Snapshot::capture(s)});
    if (next == test.stop_child) throw Fault{3};
    site = route->site;
    if (target == 0x321f80 || target == 0x31bad0 || target == 0x31f640 ||
        target == 0x315c00 || target == 0x301400 ||
        target == 0x313870 || target == 0x314180 || target == 0x2efb60 ||
        target == 0x2dd590 || target == 0x1218c0 || target == 0x22a4e0 ||
        target == 0x22a2a0 || target == 0x2298b0) {
        ++bank.nested;
        (bank.native_run ? native::run : original::run)(s, target);
    } else {
        const auto sp = s.gp[4];
        switch (site) {
        case 0x209050:
            s.gp[0] = 0x92110001;
            if (test.overwrite) bank.put(s.gp[2] + 0x44, grown);
            if (test.clobber) s.gp[2] = data_table + 0x300;
            break;
        case 0x31f683: bank.put(bank.peek(sp + 4), std::uint8_t(test.mask)); break;
        case 0x321fbd: case 0x321ff5:
            if (test.overwrite) bank.put(s.gp[6] + (site == 0x321fbd ? 12 : 16), other);
            break;
        case 0x321fd1: case 0x322009: case 0x315de0: s.gp[0] = (test.mask >> 3) & 1; break;
        case 0x31bb1a: case 0x31bb40: case 0x31bb63: case 0x2efb0c:
            if (bank.peek(sp + 12) != 18) throw std::logic_error("incorrect array class");
            if (site == 0x31bb1a && test.overwrite) bank.put(s.gp[6] + 60, none);
            break;
        case 0x315c34:
            if (test.overwrite) bank.put(body + 36, 1u);
            break;
        case 0x315c28: case 0x315c3a: case 0x315db7: case 0x315dbe: case 0x315dc4: case 0x315dcf:
        case 0x315e04: case 0x321feb: case 0x322023: case 0x322036: case 0x31f75f: case 0x31f6b8:
        case 0x2ef662: case 0x2ef672: case 0x2f208f: break;
        case 0x315d7b:
        case 0x3138ca: case 0x31393a: case 0x3139aa:
        case 0x31407b: case 0x3140cb: case 0x31419d: case 0x314165: case 0x31208a: {
            const Word array = bank.peek(sp + 4);
            const Word width = bank.peek(sp + (target == 0x2df710 ? 12 : 8));
            if (width != 4 && width != 8) throw std::logic_error("incorrect reserve width");
            const Word dst = grown + 64 * bank.current++;
            for (Word i = 0; i < bank.peek(array + 4) * width; i += 4)
                bank.put(dst + i, bank.peek(bank.peek(array) + i));
            bank.put(array, dst);
            bank.put(array + 8, 8u);
            if (test.overwrite) bank.put(array + 4, 1u);
            break;
        }
        case 0x31205e:
            s.gp[0] = (test.mask >> 4) & 1;
            if (test.overwrite) bank.put(body + 196, 0u);
            break;
        case 0x311522:
            if (test.overwrite) bank.put(body + 60, pointers + 192);
            break;
        case 0x300193:
            if (bank.peek(sp + 4) != 64 || bank.peek(sp + 8) != 26) throw std::logic_error("agent size");
            s.gp[0] = agent;
            break;
        case 0x318873:
            bank.put(s.gp[1], methods);
            break;
        case 0x2285ae:
            s.gp[0] = 0x99990000;
            if (test.overwrite) bank.put(data_table + 68, row);
            break;
        case 0x228660:
            s.xmm[0] = _mm_set_ss(f(test.salt));
            if (test.overwrite) bank.put(request + 52, none);
            break;
        case 0x22a2c7: case 0x22a3fc:
            for (Word i = 0; i < 13; ++i)
                bank.put(s.gp[6] + i * 4, i == 10 ? test.left : i == 11 ? test.right : test.salt);
            if (test.overwrite) bank.put(row + 156, none);
            break;
        case 0x22a2fd: case 0x22a407:
            for (Word i = 0; i < 13; ++i)
                bank.put(s.gp[0] + i * 4, i == 0 ? (test.mask & 16 ? one : test.left) :
                         i % 3 == 1 ? test.right : i % 3 == 2 ? test.salt : test.left);
            if (test.overwrite) bank.put(row + 108, test.mask);
            break;
        case 0x2298e0:
            bank.put(bank.peek(sp + 12), test.left);
            bank.put(bank.peek(sp + 16), test.right);
            break;
        case 0x2298ec: break;
        case 0x2298fc:
            if (test.overwrite) bank.put(row + 8, std::uint16_t(test.salt));
            break;
        default: throw std::logic_error("unexpected setup service");
        }
        if (test.clobber && site != 0x2285ae && site != 0x209050) {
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
    if (tail && site == 0x302075) {
        auto &bank = static_cast<Bank &>(s.memory);
        if (target != 0x332244 || s.gp[1] != listener) throw std::logic_error("wrapped shape");
        bank.children.push_back({target, site, bank.peek(s.gp[4]), Snapshot::capture(s)});
        s.gp[0] = s.pop();
        return;
    }
    if (tail) throw std::logic_error("unexpected setup tail");
    switch (site) {
    case 0x31bb1a: case 0x31bb40: case 0x31bb63: case 0x2efb0c: case 0x2f208f: case 0x31f75f:
        return service(s, target, site, 12);
    case 0x315c34: return service(s, target, site, 8);
    case 0x315db7: case 0x315dcf: case 0x315e04: case 0x321feb: case 0x322023:
    case 0x31f6b8: case 0x2ef672: return service(s, target, site, 4);
    case 0x315c28: case 0x315c3a: case 0x315dbe: case 0x315dc4: case 0x2ef662:
        return service(s, target, site, 0);
    case 0x300193: return service(s, target, site, 8);
    case 0x311522: return service(s, target, site, 4);
    case 0x2298e0:
        if (target == selected(0x229a90, s.image)) return service(s, target, site, 16);
        break;
    case 0x2298ec:
        if (target == selected(0x22b530, s.image)) return service(s, target, site, 0);
        break;
    case 0x2298fc:
        if (target == selected(0x22b5a0, s.image)) return service(s, target, site, 12);
        break;
    }
    throw std::logic_error("unexpected setup dispatch");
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
    put(disc ? 0x465030 : 0x46a0d0, one);
    put(disc ? 0x46504c : 0x46a0ec, 0x38d1b717u);
    put(disc ? 0x46fc50 : 0x474d10, fallback);
    put(disc ? 0x52648c : 0x52d68c, data_table);
    put(disc ? 0x526248 : 0x52be5c, data_table + 0x100);
    put(disc ? 0x4e78d0 : 0x4ecbd0, data_table + 0x200);
    put(disc ? 0x4eb114 : 0x4f0414, tags);
    put(data_table + 68, row);
    put(data_table + 0x144, components);
    put(data_table + 0x244, table);
    for (Word i = 0; i < 2; ++i) {
        const Word object = objects + i * 0x100;
        put(components + i * 160 + 8, 0x90000000u | i);
        put(table + i * 12 + 8, object);
        put(object, 0x10000u | i);
        put(object + 136, i ? test.left : test.right);
        put(object + 140, i ? test.right : test.salt);
        put(object + 144, i ? test.salt : test.mask);
        put(tags + i * 16 + 8, first + 256 * i);
        put(first + 256 * i + 26, std::uint8_t(i ? test.mode : test.salt));
    }
    put(request + 4, 0x90550000u);
    put(request + 8, test.salt);
    put(request + 12, test.mask);
    put(request + 16, test.mask & 1 ? none : 0x99bb0001u);
    put(request + 20, test.left);
    put(request + 24, test.right);
    put(request + 52, test.mask & 2 ? test.salt : none);
    put(request + 56, std::uint8_t(test.mode));
    put(request + 58, test.mask & 4 ? test.mode : none);
    put(row + 8, std::uint16_t(test.count));
    put(row + 16, std::uint8_t(test.mode));
    put(row + 20, test.left);
    put(row + 36, peek(request + 4));
    put(row + 40, peek(request + 16));
    put(row + 156, peek(request + 58));
    for (const auto p : {axis + test.offset, row + 104, request + 28, request + 40}) {
        put(p, test.left);
        put(p + 4, test.right);
        put(p + 8, test.salt);
    }
    put(fallback, one);
    put(fallback + 4, test.mask);
    put(fallback + 8, 0u);
    put(sp + 4, request);
    put(sp + 8, test.salt);
    put(disc ? 0x487638 : 0x48c938, allocator);
    put(disc ? 0x46938c : 0x46e44c, 0x3d4ccccdu);
    put(disc ? 0x465060 : 0x46a100, 0x40a00000u);
    put(allocator, methods);
    put(methods + 16, 0x233250u);
    put(methods + 4, 0x312190u);
    put(listener, test.entry == 0x312010 && (test.mask & 32) ? 0u : methods);
    put(listener + 6, std::uint16_t(test.salt));
    put(listener + 12, test.salt);
    put(body + 56, test.mode);
    put(body + 60, pointers);
    put(body + 64, test.count);
    put(body + 4, test.mask & 16 ? 0u : owner);
    put(pair, test.mask & 8 ? target + 16 : owner + 16);
    put(pair + 4, test.mask & 8 ? owner + 16 : target + 16);
    for (Word p : {target, owner}) put(p + 32, other);
    put(other + 64, std::uint8_t(test.mask >> 6 & 1));
    put(other + 68, island);
    for (Word j = 0; j < 3; ++j) {
        const Word array = body + 124 + 12 * j;
        const Word rows = pointers + 64 * j;
        put(array, rows);
        put(array + 4, test.count);
        put(array + 8, test.mask & 8 ? test.count : 0x80000000u);
        for (Word i = 0; i < 4; ++i)
            put(rows + 4 * i, (test.mask >> i) & 1 ? 0u : listener);
    }
    for (Word h : {body + 8, body + 192, island + 128, island + 140}) {
        put(h, pointers);
        put(h + 4, test.count);
        put(h + 8, test.mask & 2 ? 8u : test.count);
    }
    if (test.entry == 0x314020 || test.entry == 0x3140f0 || test.entry == 0x314180) {
        put(sp + 4, pair);
        if (test.mask & 1) put(pointers, island);
    }
    if (test.entry == 0x2e2530 || test.entry == 0x312010) {
        put(sp + 4, listener);
        put(sp + 8, test.mode);
        put(sp + 12, test.left);
    }
    if (test.entry == 0x311680 && test.alias) put(sp + 4, body + 112);
    if (test.entry == 0x311680)
        for (Word i = 0; i < 8; ++i) put(body + 96 + 4 * i, test.salt + i);
    put(methods, 0x331100u);
    put(methods + 20, 0x233420u);
    put(methods + 24, 0x332244u);
    put(disc ? 0x480da4 : 0x486070, test.mask & 1 ? 0u : owner);
    put(disc ? 0x480da8 : 0x486074, test.mask & 2 ? 0u : target);
    for (Word h : {owner, target, other}) {
        put(h, methods);
        put(h + 6, std::uint16_t(test.mask & 16 ? test.salt : 1u));
        put(h + 24, 32u);
        put(h + 28, pointers);
    }
    switch (test.entry) {
    case 0x209040:
        put(disc ? 0x526490 : 0x52d690, data_table);
        put(data_table + 0x344, grown);
        put(data_table + 0x44, test.alias ? sp - 64 : pointers);
        put(pointers + 66, std::uint16_t(test.count));
        put(body + 32, (test.mode & 1) ? none : 0x31410001u);
        put(sp + 4, test.salt);
        break;
    case 0x148800:
        put(owner + 32, test.count);
        put(target + 32, test.mode & 3u);
        for (Word i = 0; i < 8; ++i) put(pointers + 4 * i, test.salt ^ i);
        break;
    case 0x321f80: case 0x31bad0: case 0x31f640: case 0x31f740: {
        put(body + 4, std::uint16_t(test.salt));
        put(body + 8, island);
        put(body + 164, test.mask & 1 ? 0u : 1u);
        put(sp + 4, test.mode);
        const Word constraint = body + (test.entry == 0x31f640 || test.entry == 0x31f740 ? 16 : 0);
        put(constraint + 12, test.mask & 2 ? 0u : owner);
        put(constraint + 16, test.mask & 4 ? 0u : target);
        for (Word offset : {40u, 60u, 152u}) {
            put(constraint + offset - 8, pointers + offset);
            put(constraint + offset, test.mask & 32 ? none : test.count);
        }
        break;
    }
    case 0x2ef640: case 0x2efac0: case 0x2f2070: case 0x301400:
        put(body, methods);
        put(body + 4, std::uint16_t(test.salt));
        put(body + 12, pointers);
        put(body + 16, test.count);
        put(body + 20, test.mask & 1 ? none : test.count);
        for (Word i = 0; i < test.count; ++i) put(pointers + i * 12 + 8, test.mask & 2 ? 0u : listener);
        put(sp + 4, test.mode);
        break;
    case 0x315c00: case 0x315d50:
        put(body + 32, pair);
        put(body + 36, test.count);
        put(body + 300, std::uint8_t(test.mask & 1));
        put(body + 240, pointers);
        put(body + 244, test.count);
        put(body + 248, test.mask & 2 ? 8u : test.count);
        put(owner + 68, island);
        put(target + 68, test.mask & 4 ? island : other);
        for (Word i = 0; i < test.count; ++i) {
            put(pair + i * 8, owner);
            put(pair + i * 8 + 4, target);
        }
        put(sp + 4, request);
        put(sp + 8, owner);
        break;
    case 0x302070: put(body + 12, listener); break;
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
    s.gp = {0x12340001, test.salt, ~test.salt, 0x55667788, stack + test.skew,
            0xdd58c9e7, first, test.salt};
    switch (test.entry) {
    case 0x209040: s.gp[0] = body; break;
    case 0x321f80: case 0x31bad0: case 0x31f640: case 0x31f740: case 0x302070:
    case 0x315c00: case 0x315d50: case 0x2ef640: case 0x2efac0: case 0x301400:
    case 0x2f2070: case 0x148800: s.gp[1] = body; break;
    case 0x31f6b0: s.gp[1] = test.mask & 1 ? 0 : listener; break;
    case 0x313870: case 0x3138e0: case 0x313950: case 0x3114f0: case 0x312010:
    case 0x314020: case 0x3140f0: case 0x2e2530: case 0x300170: case 0x2efb60:
    case 0x318870: case 0x311680: case 0x3119f0: case 0x3126d0: s.gp[1] = body; break;
    case 0x314180: s.gp[1] = island; break;
    case 0x22e4e0: s.gp[6] = pool + test.offset; break;
    case 0x2dd590: s.gp[1] = test.alias ? s.gp[4] - 4 : pool; break;
    case 0x2285a0: break;
    case 0x1218c0:
        s.gp[0] = axis + test.offset;
        s.gp[1] = test.alias ? s.gp[0] - 4 : fallback;
        break;
    case 0x2298b0: case 0x22a2a0: s.gp[0] = row; break;
    case 0x22a4e0: s.gp[0] = peek(request + 4); s.gp[1] = peek(request + 16); break;
    default: throw std::logic_error("unexpected setup entry");
    }
    s.fs_base = fs;
    s.other_flags = (test.mask & 1024) | 2;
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
    unsigned nested{}, children{}, pools{}, constraints{}, anchors{}, normalized{}, defaults{}, releases{};
    unsigned compact{}, grow{}, notifications{}, pairs{}, agents{}, radii{};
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
    std::fprintf(stderr, "World setup mismatch %s, entry %x, case %u, flags %x, salt %x, stop %u, "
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
    if (a.nested != b.nested || a.trace != b.trace) mismatch("trace", a, b);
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
    if (!reference && !b.failed && !test.trace_after && !test.replace_after &&
        test.observe == Observe::live && test.views == Views::all && !b.views)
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
        for (const auto &child : a.children) {
            if (test.observe == Observe::live && !test.trace_after && !test.replace_after)
                reached.try_emplace(child.next, test);
            counts.anchors += child.pc == 0x22a2fd || child.pc == 0x22a407;
            counts.releases += child.pc == 0x2298fc;
            counts.notifications += child.pc == 0x311522 || child.pc == 0x31205e;
            counts.grow += child.target == 0x2df780 || child.target == 0x2df710;
            counts.agents += child.pc == 0x300193;
            ++counts.children;
        }
        counts.nested += a.nested;
        counts.pools += test.entry == 0x22e4e0;
        counts.constraints += test.entry == 0x2285a0;
        counts.compact += test.entry == 0x313950;
        counts.pairs += test.entry == 0x314020 || test.entry == 0x3140f0;
        counts.radii += test.entry == 0x2e2530;
        if (test.entry == 0x1218c0) {
            const auto end = test.selected ? 0x122bdcu : 0x12193cu;
            if (a.pc == end) ++counts.defaults;
            else ++counts.normalized;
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
        const bool x87 = test.entry == 0x1218c0 || test.entry == 0x2285a0 || test.entry == 0x2e2530;
        check(test, x87 && observe == Observe::mmx ? 6 : 0);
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
    for (Word entry : entries) exercise({.entry = entry, .count = 1, .mask = 0, .mode = 1});
    exercise({.entry = 0x209040, .count = 0xffff, .skew = 3});
    exercise({.entry = 0x209040, .count = 14, .selected = false});
    exercise({.entry = 0x209040, .mode = 1, .overwrite = true, .clobber = true});
    exercise({.entry = 0x209040, .mode = 1, .alias = true});
    exercise({.entry = 0x315d50, .count = 3, .mask = 1});
    exercise({.entry = 0x315d50, .count = 2, .mask = 8, .overwrite = true, .clobber = true});
    exercise({.entry = 0x31f740, .mask = 0, .mode = 1, .overwrite = true, .clobber = true});
    exercise({.entry = 0x31f740, .mask = 8, .mode = 0});
    exercise({.entry = 0x2f2070, .mask = 1, .mode = 0});
    exercise({.entry = 0x313950, .count = 4, .mask = 5, .overwrite = true, .clobber = true});
    exercise({.entry = 0x3114f0, .count = 3, .mask = 0, .overwrite = true, .clobber = true});
    exercise({.entry = 0x312010, .count = 3, .mask = 0, .mode = 0, .clobber = true});
    exercise({.entry = 0x312010, .count = 2, .mask = 3, .mode = 1});
    exercise({.entry = 0x314020, .count = 2, .mask = 9, .overwrite = true});
    exercise({.entry = 0x3140f0, .count = 2, .mask = 8, .overwrite = true, .clobber = true});
    exercise({.entry = 0x311680, .alias = true});
    check({.entry = 0x2e2530, .depth = 7}, 5);
    exercise({.entry = 0x22e4e0, .mask = 1024, .skew = 3, .offset = 7, .selected = false});
    exercise({.entry = 0x2dd590, .alias = true});
    exercise({.entry = 0x2285a0, .mask = 1, .skew = 3, .selected = false, .clobber = true});
    exercise({.entry = 0x2285a0, .mask = 2});
    exercise({.entry = 0x2285a0, .mask = 4});
    exercise({.entry = 0x2285a0, .mask = 0, .overwrite = true, .clobber = true});
    exercise({.entry = 0x2285a0, .salt = 0, .mask = 16, .left = 0, .right = 0});
    exercise({.entry = 0x2298b0, .count = 1, .mode = 0xff});
    exercise({.entry = 0x2298b0, .count = 1, .mode = 1, .overwrite = true, .clobber = true});
    exercise({.entry = 0x22a4e0, .salt = 0, .mask = 0, .left = one, .right = 0});
    exercise({.entry = 0x1218c0, .salt = 0, .left = 0, .right = 0, .alias = true});
    for (Word depth = 4; depth <= 8; ++depth) check({.entry = 0x1218c0, .depth = depth}, 5);
    for (Word x : {0x38d1b716u, 0x38d1b717u, 0x38d1b718u})
        exercise({.entry = 0x1218c0, .salt = 0, .left = x, .right = 0});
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
        test.depth = random() % 4;
        test.count = random() % 4;
        test.mode = random() & 1 ? random() : 0;
        test.mask = random();
        test.skew = random() % 8;
        test.offset = random() % 4;
        test.left = value();
        test.right = value();
        test.selected = random() & 1;
        test.overwrite = random() & 1;
        test.clobber = random() & 1;
        test.views = Views(random() % 6);
        if (test.entry == 0x22e4e0 && (i & 15)) test.entry = 0x2285a0;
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
    if (!counts.anchors || !counts.normalized || !counts.defaults || !counts.releases ||
        !counts.compact || !counts.grow || !counts.notifications || !counts.pairs || !counts.agents || !counts.radii ||
        !counts.pools || !counts.constraints || !counts.faults || !counts.rejected || !counts.nested ||
        (!reference && !counts.views)) return 3;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"nested\":%u,\"children\":%u,\"returns\":%zu,"
                "\"pools\":%u,\"constraints\":%u,\"anchors\":%u,\"normalized\":%u,\"defaults\":%u,"
                "\"releases\":%u,\"compactions\":%u,\"growths\":%u,\"notifications\":%u,"
                "\"pairs\":%u,\"agents\":%u,\"radii\":%u}\n",
                counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
                counts.observed, counts.nested, counts.children, reached.size(), counts.pools,
                counts.constraints, counts.anchors, counts.normalized, counts.defaults, counts.releases,
                counts.compact, counts.grow, counts.notifications, counts.pairs, counts.agents, counts.radii);
}
