// Built by tools/validate_native_frame_world_factory.py. Each side runs
// the same child scripts against the installed ABI, including direct and
// virtual calls, mutation, visible faults and mid-call service changes.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_frame_world_factory.hpp"
#include "physics/runtime/native_observed_body_property.hpp"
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
#include "world_factory_fixture.inc"
using Registers = native_object_tick_detail::Registers<ObservedWorldState>;
struct Snapshot : Registers {
    Word x87;
    static Snapshot capture(const ObservedWorldState &s) {
        return {Registers::capture(s), source_x87_exception_flags()};
    }
    bool same(const Snapshot &other) const { return x87 == other.x87 && Registers::same(other); }
};
constexpr Word base = 0x64000000, table = base + 0x100, model = base + 0x300;
constexpr Word fs = base + 0x900, first = base + 0xc00, list = base + 0x1000;
constexpr Word vertices = base + 0x3000, planes = base + 0x3400, child_bank = base + 0x3c00;
constexpr Word code = base + 0x4000, methods = base + 0x4c00, stack = base + 0x6100;
constexpr Word component = base + 0x400, object_table = base + 0x600, object = base + 0x700;
constexpr Word world = base + 0xa00, allocator = base + 0xd00, motion = base + 0xe00;
constexpr Word body = base + 0x1400, island = base + 0x1b00, properties = base + 0x1c00;
constexpr Word records = base + 0x1d00, previous = base + 0x2100, scale = base + 0x2500;
constexpr Word bounds = base + 0x2600, listeners = base + 0x2800, grown = base + 0x2c00;
constexpr Word phantom = base + 0x3000, pairs = base + 0x3200, broadphase = base + 0x3400;
constexpr Word manager = base + 0x3500, tolerance = base + 0x3700, collection = base + 0x3800;
constexpr Word events = base + 0x3900, observer_node = base + 0x3a00, next_island = base + 0x3b00;
constexpr Word relocation = base + 0x4100, collider = base + 0x4200, assigned = base + 0x4300;
constexpr Word info = base + 0x4600, transform = base + 0x4800;
constexpr Word none = ~0u, one = 0x3f800000, half = 0x3f000000;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};
constexpr Word motion_methods[]{0x41e458, 0x41f360, 0x41e4d8, 0x41f2e0, 0x41f1e0, 0x41f260,
                                0x41a9e8, 0x41b8f0, 0x41aa68, 0x41b870, 0x41b770, 0x41b7f0};

Word arguments(Word entry) {
    switch (entry) {
    case 0x1ee380: case 0x312360: case 0x3123a0: case 0x1d47c0: case 0x1d4840:
    case 0x1d5210: case 0x315820: return 4;
    case 0x31d730: case 0x31d250: case 0x312dd0: case 0x3144d0: case 0x314a00: return 4;
    case 0x1c7320: case 0x318900: return 8;
    case 0x1d2ca0: case 0x31c5a0: case 0x318a20: case 0x318af0: case 0x312410: return 4;
    case 0x378ab0: case 0x31fd40: case 0x317bf0: case 0x318100: return 4;
    case 0x317e80:
    case 0x317a30: case 0x31f970: case 0x320cc0: case 0x321320: case 0x320e50: case 0x317df0:
        return 8;
    default: return 0;
    }
}
bool rotation(Word entry) {
    switch (entry) {
    case 0x378ab0: case 0x317a30: case 0x31f970: case 0x320cc0:
    case 0x321320: case 0x320e50: case 0x317df0: case 0x317e80: return true;
    default: return false;
    }
}
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_records };

struct Case {
    Word entry = 0x1ee380, salt = 0xf04a9b12, csr = 0x1f80, cw = 0x27f, depth = 1;
    Word count = 2, mask = 0x3ff, mode{}, skew{}, offset{};
    Word left = one, right = half;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool selected = true, overwrite{}, clobber{}, alias{}, invalid{}, nested{};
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
    Word islands{};
    mutable unsigned views{};
    Snapshot final{};

    static Word position(Word address, std::size_t size) {
        const auto end = std::uint64_t(address) + size;
        if (address >= base && end <= base + 0x7000) return address - base;
        if (end <= 0x40) return 0x7800 + address;
        constexpr Word external[]{0x4f0414, 0x4eb114, 0x461fc0, 0x45d168,
            0x52be48, 0x526234, 0x4ecbd0, 0x4e78d0, 0x52d880, 0x526538,
            0x48c938, 0x487638, 0x46a0d0, 0x465030, 0x48b868, 0x486558, 0x461970, 0x45cad0,
            0x46a0cc, 0x46502c, 0x41f090, 0x41b620, 0x46a178, 0x4650d8, 0x48d3de, 0x4880de};
        if (size <= 4)
            for (Word i = 0; i < std::size(external); ++i)
                if (address == external[i]) return 0x7100 + i * 4;
        if (address >= 0x31bc24 && end <= 0x31bc3c) return 0x71a0 + address - 0x31bc24;
        if (address >= 0x3180e4 && end <= 0x3180fc) return 0x71c0 + address - 0x3180e4;
        for (Word i = 0; i < std::size(motion_methods); ++i)
            if (address >= motion_methods[i] && end <= motion_methods[i] + 88)
                return 0x7200 + 96 * i + address - motion_methods[i];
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
    void shapes(Word sp, bool disc);
    void bodies(Word sp, bool disc);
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
    if (target == 0x318a90) {
        ++bank.nested;
        native_observed_body_property::add(s, [&](ObservedWorldState &child) {
            const auto array = bank.peek(child.gp[4] + 4);
            if (bank.peek(child.gp[4] + 8) != 8) throw std::logic_error("wrong property stride");
            bank.put(array + 8, 16u);
            child.pop();
        });
    } else if (target == 0x31c110 || target == 0x31c1a0 || target == 0x318900 || target == 0x318a20 ||
        target == 0x318af0 || target == 0x312360 || target == 0x3123a0 || target == 0x1d47c0 || target == 0x1d4840 ||
        target == 0x1d5210 || target == 0x1c7320 || target == 0x315820 || target == 0x31d730 ||
        target == 0x31d250 || target == 0x312dd0 || target == 0x3144d0 || target == 0x314a00 ||
        target == 0x312410 || target == 0x317ea0 || target == 0x317bf0 || target == 0x317d10 ||
        target == 0x31e610 || target == 0x31e6f0 || target == 0x31fd40 || rotation(target)) {
        ++bank.nested;
        (bank.native_run ? native::run : original::run)(s, target);
    } else {
        Word answer = test.salt;
        const auto sp = s.gp[4];
        switch (site) {
        case 0x3181b6: case 0x3181e2:
            answer = bank.peek(sp + 4);
            bank.put(answer, std::uint8_t(test.mask >> 8 & 1));
            if (!(test.mask & 128)) bank.put(s.gp[1] + 68, island);
            break;
        case 0x3181ca: case 0x3181f5: break;
        case 0x317c78: case 0x317cd2: answer = test.mask >> 4 & 1; break;
        case 0x318158: case 0x317ee7: case 0x317f19: case 0x317f4b: case 0x317f7d:
        case 0x317ffb: case 0x318025: case 0x318054: case 0x318083:
            if (bank.peek(sp + 8) != 0x29) throw std::logic_error("wrong motion class");
            answer = test.alias ? info + 48 : transform;
            break;
        case 0x3181d8: case 0x318203: case 0x3180b5: case 0x3180c1: case 0x3180cd: break;
        case 0x317d2d: {
            const auto dest = bank.peek(sp + 12);
            const Word lanes[]{test.left, test.right, test.salt, test.mask,
                               test.right, test.salt, test.left, test.mode};
            for (Word i = 0; i < 8; ++i) bank.put(dest + i * 4, lanes[i]);
            if (test.overwrite) bank.put(body + 60, bounds);
            break;
        }
        case 0x317c16: answer = 0; break;
        case 0x317c3d: answer = records; break;
        case 0x317c55:
            bank.put(s.gp[1], methods);
            bank.put(s.gp[1] + 6, std::uint16_t(test.mask & 4 ? 2 : 1));
            answer = s.gp[1];
            break;
        case 0x317c67: bank.put(s.gp[1] + 84, bank.peek(sp + 4)); break;
        case 0x317ca3: case 0x317cec: break;
        case 0x318a51: {
            if (bank.peek(sp + 12) != 8) throw std::logic_error("wrong property reserve");
            const auto bank_address = bank.peek(sp + 4);
            bank.put(bank_address, test.alias ? properties + 8 : grown);
            bank.put(bank_address + 8, bank.peek(sp + 8));
            if (test.overwrite) bank.put(info + 16, 1u);
            break;
        }
        case 0x312e1e: case 0x312ea7:
            if (bank.peek(sp + 4) != 0xb0) throw std::logic_error("island allocation size");
            answer = next_island + 256 * bank.islands++;
            break;
        case 0x31d271: case 0x312e69: case 0x312eea: case 0x314ae7: {
            const auto array = bank.peek(sp + 4);
            const auto address = array == world + 8 ? relocation : array == world + 0x120 ?
                relocation + 64 : assigned;
            for (Word i = 0; i < bank.peek(array + 4); ++i)
                bank.put(address + 4 * i, bank.peek(bank.peek(array) + 4 * i));
            bank.put(array, address);
            bank.put(array + 8, 16u);
            break;
        }
        case 0x31d292:
            if (test.overwrite) bank.put(bank.peek(s.gp[7]) + 16, 0x334500u);
            break;
        case 0x31d298: break;
        case 0x31e62e: case 0x31e70e:
            if (test.overwrite) bank.put(bank.peek(s.gp[6] + (site == 0x31e62e ? 72 : 84)), 0u);
            break;
        case 0x31450f: case 0x314a34:
            bank.put(s.gp[1], pairs);
            bank.put(s.gp[1] + 4, 0u);
            break;
        case 0x314542: case 0x314a4a:
            bank.put(bank.peek(sp + (site == 0x314542 ? 12 : 4)), test.salt);
            break;
        case 0x31455b: case 0x314a6e:
            bank.put(bank.peek(sp + 12) + 4, test.count);
            break;
        case 0x3145d1: {
            const auto listener = bank.peek(s.gp[1] + 36);
            for (Word i = 0; i < test.count; ++i) bank.put(bank.peek(listener + 8) + 4 * i, island);
            bank.put(listener + 12, test.count);
            break;
        }
        case 0x31460e: case 0x31464a: case 0x314660: case 0x314671:
        case 0x314a91: case 0x314abf: case 0x314b14: break;
        case 0x312376: case 0x3123b6:
            bank.put(bank.peek(s.gp[4] + 4), grown);
            break;
        case 0x1d4811: case 0x1d489f:
            answer = bank.peek(s.gp[4] + 4);
            bank.put(answer, std::uint8_t(test.mask >> 8 & 1));
            break;
        case 0x1d4824: case 0x1d48b2: case 0x1d4833: case 0x1d48c1:
        case 0x1c7388: case 0x1c738d: case 0x1d50d0: case 0x1d5174: case 0x1d519f: break;
        case 0x1c7355:
            bank.put(disc ? 0x486558 : 0x48b868, 100u);
            break;
        case 0x1d5216:
            bank.put(s.gp[1] + 6, std::uint16_t(test.mask & 4 ? 0 : 1));
            break;
        case 0x1d4fcb: answer = test.mask & 8 ? 6 : 3; break;
        case 0x1d5032: answer = records + 0x80 * bank.current++; break;
        case 0x1d50dc: {
            const auto dst = bank.peek(s.gp[4] + 4);
            for (Word i = 1; i <= 4; ++i) bank.put(dst + i * 4, i & 1 ? test.left : test.right);
            break;
        }
        case 0x1d5130: {
            const auto src = bank.peek(s.gp[4] + 4);
            for (Word i = 1; i <= 4; ++i) bank.put(bounds + i * 4, bank.peek(src + i * 4));
            break;
        }
        case 0x1d5154: case 0x1d5185: answer = test.mask >> 4 & 1; break;
        case 0x1d51de: if (test.overwrite) bank.put(component + 0x80, 0u); break;
        case 0x1ee3c6: case 0x1ee731: case 0x1ee88a:
            if (target != selected(0x1ee8f0, s.image) || s.gp[2] != model)
                throw std::logic_error("wrong shape lookup");
            answer = first + std::uint16_t(s.gp[1]) * 4u;
            if (test.overwrite && site == 0x1ee3c6) bank.put(model + 0x38, 1u);
            break;
        case 0x1ee715: case 0x1ee74a: {
            const auto row = s.gp[1];
            if (target != 0x334500 && target != 0x334600)
                throw std::logic_error("wrong list virtual count");
            answer = bank.peek(row + 16);
            if (test.overwrite) {
                bank.put(row, methods);
                bank.put(row + 16, 0u);
            }
            break;
        }
        default: throw std::logic_error("unexpected factory service");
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
    if (tail) throw std::logic_error("unexpected World factory tail");
    switch (site) {
    case 0x317d2d: return service(s, target, site, 12);
    case 0x318158: case 0x317ee7: case 0x317f19: case 0x317f4b: case 0x317f7d:
    case 0x317ffb: case 0x318025: case 0x318054: case 0x318083: case 0x317c3d:
        return service(s, target, site, 8);
    case 0x3181d8: case 0x318203: case 0x3180b5: case 0x3180c1: case 0x3180cd:
    case 0x317c55: case 0x317c67: case 0x317ca3: case 0x317cec:
        return service(s, target, site, 4);
    case 0x317c16: return service(s, target, site, 0);
    case 0x314542: case 0x31455b: case 0x314a6e: return service(s, target, site, 12);
    case 0x312e1e: case 0x312ea7: return service(s, target, site, 8);
    case 0x31e62e: case 0x31e70e: case 0x31d298: case 0x314a4a: return service(s, target, site, 4);
    case 0x31d292: case 0x31464a: return service(s, target, site, 0);
    case 0x1d5032: return service(s, target, site, 8);
    case 0x1d4833: case 0x1d48c1: case 0x1d5216: case 0x1d50dc:
    case 0x1d5130: case 0x1d5174: case 0x1d519f: return service(s, target, site, 4);
    case 0x1c7355: case 0x1c7388: case 0x1d4fcb: case 0x1d50d0:
    case 0x1ee3c6: case 0x1ee731: case 0x1ee88a: case 0x1ee715: case 0x1ee74a:
        return service(s, target, site, 0);
    default: throw std::logic_error("unexpected World factory dispatch");
    }
}

void Bank::shapes(Word sp, bool disc) {
    put(sp + 4, test.mode);
    put(disc ? 0x4eb114 : 0x4f0414, table);
    put(disc ? 0x45d168 : 0x461fc0, 0x334500u);
    put(methods + 40, 0x334600u);
    put(table + 24, model);
    constexpr Word blocks[]{0x38, 0x48, 0x50, 0x58, 0x60, 0x68, 0x70, 0x90, 0xa0, 0x108};
    constexpr Word stride[]{0x90, 0x80, 0xb0, 0x50, 0x90, 0x60, 0x100, 0x38, 0x14, 0x20};
    for (Word i = 0; i < std::size(blocks); ++i) {
        const auto bank = list + i * 0x300 + test.offset;
        put(model + blocks[i], test.mask & (1u << i) ? test.count : 0u);
        put(model + blocks[i] + 4, bank);
        for (Word j = 0; j < test.count; ++j) {
            const auto row = bank + stride[i] * j;
            for (Word k = 0; k < stride[i]; k += 4) put(row + k, test.salt ^ (k * 31 + j));
            if (i == 6) {
                put(row + 0x58, ((test.salt >> (8 * j)) & 0x80000000) | (j == 1 ? 3u : 4u));
                put(row + 0x54, j + 1);
                put(row + 0xf8, j + 2);
            }
            if (i == 7) {
                put(row + 20, j == 1 ? 0x80000004u : 5u);
                put(row + 16, j == 1 ? 4u : 5u);
            }
            if (i == 8) put(row + 12, test.salt);
        }
    }
    put(model + 0x7c, vertices);
    put(model + 0x84, planes);
    put(model + 0x9c, child_bank);
    put(model + 0xac, code);
    for (Word i = 0; i < 16; ++i) put(child_bank + i * 8, test.salt + i * 0x10000);
    for (Word i = 0; i < 3; ++i) put(code + 32 + i * 64, 55u);
}

void Bank::bodies(Word sp, bool disc) {
    put(disc ? 0x526234 : 0x52be48, world);
    put(disc ? 0x4e78d0 : 0x4ecbd0, object_table);
    put(disc ? 0x526538 : 0x52d880, test.mask & 32 ? 0u : listeners);
    put(disc ? 0x487638 : 0x48c938, allocator);
    put(disc ? 0x465030 : 0x46a0d0, one);
    put(disc ? 0x486558 : 0x48b868, test.mask & 64 ? 0u : 0x352u);
    put(disc ? 0x4eb114 : 0x4f0414, table);
    put(disc ? 0x45cad0 : 0x461970, 0x330000u);
    put(component + 0x9c, test.mask & 1 ? 0u : phantom);
    put(component + 0x98, test.mask & 2 ? 0u : phantom + 0x80);
    put(phantom, methods);
    put(phantom + 0x80, methods);
    put(disc ? 0x46502c : 0x46a0cc, half);
    put(disc ? 0x41b620 : 0x41f090, 0x334400u);
    put(world + 8, collection);
    put(world + 12, test.mask & 0x10000 ? 1u : 0u);
    put(world + 16, test.mask & 0x10000 ? 1u : 0u);
    put(collection, island);
    put(world + 44, island);
    put(world + 0x23c, std::uint8_t(test.mask & 0x20000 ? 1 : 0));
    put(world + 0x120, collection + 32);
    put(world + 0x128, 0x80000000u);
    put(world + 0xc4, broadphase);
    put(world + 0xcc, tolerance);
    put(tolerance + 8, test.left);
    put(world + 0xd0, test.alias ? 0u : allocator);
    put(world + 0x138, manager);
    put(broadphase, methods);
    put(collider, methods);
    put(observer_node, methods);
    for (Word field : {72u, 84u}) {
        const auto bucket = events + field * 2;
        put(world + field, bucket);
        put(world + field + 4, 4u);
        put(bucket, observer_node);
        put(bucket + 8, observer_node);
    }
    put(component + 4, test.mode);
    put(component + 8, 0xabcd0001u);
    put(component + 0x70, list);
    put(component + 0x74, test.count);
    put(component + 0x7c, list + 0x300);
    put(component + 0x80, test.count);
    put(object_table + 68, object_table + 0x58);
    put(object_table + 0x58 + 20, object);
    put(object, 0xabcd0002u);
    put(table + 40, scale);
    put(scale + 0x38, 0xffff0002u);
    put(scale + 0x24, 0x12340002u);
    put(scale + 8, test.right);
    put(scale + 12, test.left);
    put(object + 0xc1, std::uint8_t(test.mask & 128 ? 0 : 1));
    for (Word i = 0; i < 6; ++i) put(object + 0x88 + 4 * i, i & 1 ? test.left : test.right);
    put(world + 0x12c, std::uint8_t(test.salt));
    put(world + 0x130, test.salt);
    put(world + 0x134, ~test.salt);
    put(allocator, methods);
    put(motion, methods);
    for (Word i = 0; i < 32; ++i) put(methods + 4 * i, 0x331000u + i * 16);
    put(island + 0x40, test.mask & 512 ? 2u : 1u);
    put(island, methods);
    put(island + 60, collection + 64);
    put(island + 68, test.mask & 512 ? 2u : 1u);
    put(island + 0x80, pairs);
    put(island + 0x84, test.count);
    put(island + 0x88, test.salt);
    for (Word j = 0; j < 3; ++j) {
        const auto row = body + 256 * j, old = previous + j * 0x80;
        put(list + 0x40 + 0x60 * j, row);
        put(row + 6, std::uint16_t(test.salt));
        put(row + 12, test.mask & 0x40000 ? 0u : collider);
        put(row + 20, motion);
        put(row + 0x30, properties);
        put(row + 0x34, test.count);
        put(row + 0x3c, motion);
        put(row + 0x40, std::uint8_t(test.mask & 1024 ? 1 : 0));
        put(row + 0x44, island);
        put(row + 0x54, test.mask & 2048 ? 0u : old);
        put(old, methods);
        put(old + 6, std::uint16_t(test.mask & 4096 ? 2 : 1));
        for (Word k : {0x60u, 0x70u}) {
            const auto start = row + k;
            put(start, test.alias ? start + 4 : listeners + 64 * j + (k - 0x60));
            put(start + 4, 0u);
            put(start + 8, test.mask & 8192 ? 16u : 0x80000000u);
        }
        put(properties + j * 8, 0x2000u + j);
        put(properties + j * 8 + 4, test.salt ^ j);
    }
    put(sp + 4, test.entry == 0x1d47c0 || test.entry == 0x1d4840 ? component : body);
    put(sp + 8, 1u);
    if (test.entry == 0x31d730 || test.entry == 0x31e610 || test.entry == 0x31e6f0) {
        put(sp + 4, world);
        put(sp + 8, body);
    }
    if (test.entry == 0x314a00) put(sp + 4, phantom);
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
    if (rotation(test.entry) || test.entry == 0x31fd40) {
        const auto q = info + 48 + test.offset;
        put(disc ? 0x465030 : 0x46a0d0, one);
        put(sp + 4, test.entry == 0x378ab0 ? q : info + 32 + test.offset);
        put(sp + 8, q);
        put(q - 16, test.salt);
        put(q - 12, test.left);
        put(q - 8, test.right);
        put(q - 4, one);
        put(q, test.left);
        put(q + 4, test.right);
        put(q + 8, test.salt);
        put(q + 12, test.mode);
        return;
    }
    switch (test.entry) {
    case 0x1ee380: shapes(sp, disc); break;
    case 0x318100: case 0x317ea0: case 0x317bf0: case 0x317d10: {
        bodies(sp, disc);
        const Word targets[]{0x317fa0, 0x317ed8, 0x317f3c, 0x317f0a, 0x317f6e, 0x318045};
        for (Word i = 0; i < 6; ++i) {
            const auto table = motion_methods[(disc ? 6 : 0) + i];
            const bool box = i == 1 || i == 3;
            put(table + 28, box ? 0x324bc0u : 0x323860u);
            put(table + 44, box ? 0x324f00u : i < 4 ? 0x323bb0u : 0x2e4d60u);
            put(table + 60, 0x3238b0u);
            put(table + 80, 0x3239f0u);
            put(table + 84, 0x323a00u);
            put((disc ? 0x3180e4 : 0x31bc24) + i * 4, test.invalid ? test.salt :
                targets[test.overwrite ? 5 - i : i] + (disc ? 0 : 0x3b40));
        }
        put(disc ? 0x4650d8 : 0x46a178, 0x3dcccccdu);
        put(disc ? 0x4880de : 0x48d3de, std::uint16_t(test.salt));
        put(info + 4, test.mask & 2 ? 0u : collider);
        put(info + 16, 0u);
        for (Word i = 32; i < 180; i += 4) put(info + i, test.salt);
        put(info + 96, test.left);
        put(info + 116, test.right);
        put(info + 136, one);
        put(info + 180, std::uint8_t(test.mode % 8));
        put(info + 181, std::uint8_t(test.mask & 1 ? 1 : 2));
        put(body + 12, collider);
        put(body + 60, transform);
        put(body + 84, previous);
        put(previous, methods);
        put(previous + 6, std::uint16_t(test.mask & 4 ? 2 : 1));
        put(sp + 4, test.entry == 0x318100 ? info : test.mode % 8);
        put(sp + 8, test.salt);
        put(sp + 12, info + 96);
        put(sp + 16, info + 144);
        break;
    }
    case 0x31c110: case 0x31c1a0: case 0x31c140: case 0x317890: case 0x31c5a0:
    case 0x318900: case 0x1d2ca0: case 0x318a20: case 0x318af0: case 0x312410:
        for (Word i = 0; i < 192; i += 4) put(info + i, test.salt);
        put(info + 4, test.mask & 1 ? 0u : collider);
        put(info + 12, properties);
        put(info + 16, test.count);
        put(collider + 6, std::uint16_t(test.salt));
        put(body + 20, test.left);
        put(body + 40, test.mask & 2 ? 0u : test.salt);
        put(body + 48, test.alias ? properties + 8 : properties);
        put(body + 52, test.count);
        put(body + 56, test.mask & 4 ? test.count : 0x80000000u);
        for (Word i = 0; i < 5; ++i) {
            put(properties + 8 * i, 0x2000u + i);
            put(properties + 8 * i + 4, test.salt ^ i);
        }
        put(sp + 4, info);
        if (test.entry == 0x318900) {
            put(sp + 4, test.alias ? properties + 8 : info);
            put(sp + 8, test.mask & 1 ? 0x2001u : 0x2000u);
        }
        break;
    case 0x1d4f30: case 0x312360: case 0x3123a0: case 0x1d47c0: case 0x1d4840:
    case 0x1d5210: case 0x315820: case 0x1c7320: case 0x31d730: case 0x31d250:
    case 0x312dd0: case 0x3144d0: case 0x314a00: case 0x31e610: case 0x31e6f0:
        bodies(sp, disc); break;
    default: throw std::logic_error("unexpected World factory setup");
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
    case 0x318100: case 0x317bf0: case 0x317d10: s.gp[1] = body; break;
    case 0x317ea0: s.gp[1] = info + 48; s.gp[7] = info + 32; break;
    case 0x31c110: case 0x31c1a0: case 0x31c140: case 0x317890: s.gp[1] = info; break;
    case 0x1d2ca0: s.gp[6] = body; break;
    case 0x318900: case 0x318a20: case 0x318af0: case 0x312410: case 0x31c5a0: s.gp[1] = body; break;
    case 0x1d4f30: s.gp[1] = component; break;
    case 0x312360: case 0x3123a0: s.gp[1] = body; break;
    case 0x1d47c0: s.gp[0] = object + 0x88; s.gp[1] = 0; break;
    case 0x1d4840: s.gp[0] = 0; s.gp[1] = object + 0x94; break;
    case 0x1d5210: s.gp[0] = body; s.gp[6] = records; break;
    case 0x315820: case 0x312dd0: case 0x3144d0: case 0x314a00: s.gp[1] = world; break;
    case 0x31d730: case 0x31d250: s.gp[1] = island; break;
    }
    if (rotation(test.entry) || test.entry == 0x31fd40)
        s.gp[1] = test.alias ? info + 48 + test.offset : transform;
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
    unsigned shapes{}, lists{}, selectors{}, refreshes{}, nested{}, children{};
    unsigned entities{}, policies{}, scaled{}, released{}, constraints{}, velocities{};
    unsigned islands{}, broadphase{}, inserted{}, additions{};
    unsigned rotations{}, round_up{}, rigid{}, sphere{}, box{}, bounds{};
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
    std::fprintf(stderr, "World factory mismatch %s, entry %x, case %u, flags %x, salt %x, stop %u, "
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
            counts.selectors += child.pc == 0x1ee3c6 || child.pc == 0x1ee731 || child.pc == 0x1ee88a;
            counts.lists += child.pc == 0x1ee715 || child.pc == 0x1ee74a;
            counts.entities += child.pc == 0x315864;
            counts.policies += child.pc == 0x1d5216;
            counts.scaled += child.pc == 0x1d5130;
            counts.released += child.pc == 0x1d5174 || child.pc == 0x1d519f;
            counts.constraints += child.pc == 0x1d51de;
            counts.velocities += child.pc == 0x1d4833 || child.pc == 0x1d48c1;
            counts.islands += child.pc == 0x312e36 || child.pc == 0x312ebf;
            counts.broadphase += child.pc == 0x31455b || child.pc == 0x314a6e;
            counts.inserted += child.pc == 0x31460e || child.pc == 0x314660;
            counts.additions += child.pc == 0x31e62e || child.pc == 0x31e70e;
            counts.sphere += child.pc == 0x317ffb;
            counts.box += child.pc == 0x318025;
            counts.bounds += child.pc == 0x317d2d;
            ++counts.children;
        }
        counts.rigid += test.entry == 0x318100;
        counts.nested += a.nested;
        if (rotation(test.entry)) {
            ++counts.rotations;
            counts.round_up += (a.final.fp.status >> 9) & 1;
        }
        if (test.entry == 0x1ee380) {
            ++counts.shapes;
            if (test.mode & 0xff) ++counts.refreshes;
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
        const bool x87 = (test.entry == 0x3144d0 || test.entry == 0x315820 || test.entry == 0x1c7320 ||
            (test.entry == 0x1d4f30 && test.count)) && !(test.mask & 0x40000);
        const bool rigid = test.entry == 0x318100 || test.entry == 0x317ea0 || test.entry == 0x317d10;
        check(test, (x87 || rigid || rotation(test.entry)) && observe == Observe::mmx ? 6 : 0);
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
    exercise({});
    exercise({.mode = 1, .skew = 3});
    exercise({.count = 3, .offset = 3, .selected = false, .overwrite = true, .clobber = true});
    exercise({.count = 0});
    for (Word entry : entries) if (entry != 0x1ee380) exercise({.entry = entry, .count = 3, .mask = 0});
    for (Word code = 1; code <= 7; ++code) {
        exercise({.entry = 0x318100, .mask = 0, .mode = code, .skew = 7, .clobber = true});
        exercise({.entry = 0x317ea0, .mode = code, .right = one, .selected = false});
    }
    exercise({.entry = 0x318100, .mask = 1, .mode = 1, .right = one, .alias = true});
    exercise({.entry = 0x317ea0, .mode = 1, .overwrite = true});
    exercise({.entry = 0x317bf0, .mask = 0, .mode = 1});
    exercise({.entry = 0x317bf0, .mask = 0, .mode = 2});
    exercise({.entry = 0x317d10, .left = 0x7fc01122, .right = 0xffc03344, .overwrite = true});
    check({.entry = 0x317ea0, .depth = 5, .mode = 1}, 5);
    check({.entry = 0x317ea0, .mode = 1, .invalid = true}, 7);
    check({.entry = 0x317ea0, .salt = 0, .mode = 1, .invalid = true}, 8);
    exercise({.entry = 0x1d4f30, .count = 3, .mask = 4, .mode = 0x801, .skew = 7,
              .selected = false, .overwrite = true, .clobber = true});
    exercise({.entry = 0x1d4f30, .count = 2, .mask = 20, .mode = 0x801,
              .left = 0xffc12456, .right = 0x7fc12345, .alias = true});
    exercise({.entry = 0x1d4f30, .count = 1, .mask = 1024, .mode = 0x803});
    exercise({.entry = 0x315820, .count = 2, .mask = 0x30000, .overwrite = true});
    exercise({.entry = 0x315820, .count = 3, .mask = 1024, .clobber = true});
    exercise({.entry = 0x3144d0, .count = 0});
    exercise({.entry = 0x3144d0, .mask = 0x40000});
    check({.entry = 0x3144d0, .depth = 8}, 5);
    exercise({.entry = 0x318900, .count = 0});
    exercise({.entry = 0x318900, .count = 3, .mask = 1, .alias = true});
    exercise({.entry = 0x1d2ca0, .count = 0, .mask = 4});
    exercise({.entry = 0x312410, .count = 3, .mask = 1, .overwrite = true, .alias = true});
    for (Word depth : {6u, 7u, 8u}) check({.entry = 0x378ab0, .depth = depth}, 5);
    exercise({.entry = 0x378ab0, .salt = 0x7f800001, .mode = 0x7fc10002, .offset = 3,
              .left = 0xff800003, .right = 0xff801234, .alias = true});
}

void callbacks() {
    for (const auto &route : routes) {
        const auto next = route.next;
        // AND EAX,7FFFFFFFh clears SF and OF immediately before JGE.
        // The fixture pins those seven bytes in the selected image.
        if (route.site == 0x31462d) {
            if (reached.contains(next)) throw std::logic_error("unreachable island growth");
            continue;
        }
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
        test.depth = random() % (rotation(test.entry) ? 6 : 7);
        if (test.entry == 0x318100 || test.entry == 0x317ea0) test.depth %= 5;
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
    if (!counts.shapes || !counts.selectors || !counts.lists || !counts.refreshes ||
        !counts.entities || !counts.policies || !counts.scaled || !counts.released || !counts.velocities ||
        !counts.constraints || !counts.nested ||
        !counts.islands || !counts.broadphase || !counts.inserted || !counts.additions ||
        !counts.rotations || !counts.rigid || !counts.sphere || !counts.box || !counts.bounds ||
        !counts.faults || !counts.rejected || (!reference && !counts.views)) return 3;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"shapes\":%u,\"lists\":%u,"
                "\"selectors\":%u,\"refreshes\":%u,\"nested\":%u,\"children\":%u,\"returns\":%zu,"
                "\"entities\":%u,\"policies\":%u,\"scaled\":%u,\"released\":%u,\"constraints\":%u,\"velocities\":%u,"
                "\"islands\":%u,\"broadphase\":%u,\"inserted\":%u,\"additions\":%u,"
                "\"rotations\":%u,\"round_up\":%u,\"rigid\":%u,"
                "\"automatic_sphere\":%u,\"automatic_box\":%u,\"bounds\":%u}\n",
                counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
                counts.observed, counts.shapes, counts.lists, counts.selectors, counts.refreshes, counts.nested,
                counts.children, reached.size(), counts.entities, counts.policies, counts.scaled, counts.released,
                counts.constraints, counts.velocities, counts.islands, counts.broadphase, counts.inserted,
                counts.additions, counts.rotations, counts.round_up, counts.rigid,
                counts.sphere, counts.box, counts.bounds);
}
