// Built by tools/validate_native_frame_decals.py. Each side runs
// the same child scripts against the installed ABI, including direct and
// virtual calls, mutation, visible faults and mid-call service changes.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_bsp_packed_normal.hpp"
#include "rendering/effects/native_tu15_frame_decals.hpp"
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
#include "decals_fixture.inc"
using Registers = native_object_tick_detail::Registers<WorldState>;
struct Snapshot : Registers {
    Word x87;
    static Snapshot capture(const WorldState &s) {
        return {Registers::capture(s), source_x87_exception_flags()};
    }
    bool same(const Snapshot &other) const { return x87 == other.x87 && Registers::same(other); }
};
constexpr Word base = 0x64000000, owner = base + 0x100, object = base + 0x600, center = base + 0x905;
constexpr Word surface = base + 0xb00, output = base + 0xf00, source = base + 0x1400;
constexpr Word instances = base + 0x2000, table = base + 0x3000, data_indices = base + 0x3800;
constexpr Word slots = base + 0x4000, methods = base + 0x5000, request = base + 0x5800;
constexpr Word matrix = base + 0x6000, fs = base + 0x6500, stack = base + 0x1f100;
constexpr Word none = ~0u, one = 0x3f800000, half = 0x3f000000;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};
constexpr Word child_shape = source + 0x180;
constexpr Word decal = base + 0x7000, image = base + 0x7400, sequence = base + 0x7800;
constexpr Word sprites = base + 0x7c00, history = base + 0x8100, settings = base + 0x8b00;
constexpr Word clock_data = base + 0x8c00, random_data = base + 0x8d00, vertices = base + 0x9200;
constexpr Word edges = base + 0x9600, planes = base + 0x9a00, surfaces = base + 0x9d00;
constexpr Word geometry = base + 0xa000;
constexpr Word shapes[]{4, 5, 6, 7, 8, 9, 2, 10, 11, 17, 19, 20, 21, 23, 24};

Word arguments(Word entry) {
    switch (entry) {
    case 0x181320: case 0x182bb0: return 16;
    case 0x181cb0: return 28;
    case 0x181da0: return 36;
    case 0x181500: case 0x183c10: return 24;
    case 0x185910: case 0x1870c0: case 0x18d540: return 4;
    case 0x185c00: return 20;
    default: return 0;
    }
}
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_records };

struct Case {
    Word entry = 0x181320;
    bool map{};
    Word salt = 0xf04a9b12, csr = 0x1f80, cw = 0x27f, depth = 1;
    Word count = 3, mask = 5, mode{}, capacity = 10, opcode{};
    Word x = one, y = 0xbf800000, z = half, r = 0x41000000, threshold{}, branch{}, skew{};
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool overwrite{}, clobber{}, invalid{}, repeat{}, reverse{}, missing{}, alias{}, nested{}, chain{};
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
    std::array<std::byte, 0x42000> data;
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
        if (address >= base && end <= base + 0x20000) return address - base;
        if (address >= 0x1864a8 && end <= 0x186500) return 0x41000 + address - 0x1864a8;
        if (address < 0x400000 || end > 0x570000) return none;
        constexpr Word pages[]{0x4f9, 0x4f3, 0x46a, 0x4ec, 0x474, 0x456, 0x44a, 0x4f0, 0x502, 0x48c,
                               0x47a, 0x51d, 0x449, 0x475, 0x492, 0x4f7, 0x4f2, 0x44e, 0x515};
        for (Word i = 0; i < std::size(pages); ++i)
            if (address >> 12 == pages[i] && (end - 1) >> 12 == pages[i])
                return 0x20000 + 0x1000 * i + (address & 4095);
        return none;
    }
    Word access(Word address, std::size_t size, bool write) const {
        accesses.push_back({pc, address, Word(size), write});
        const auto offset = position(address, size);
        if (accesses.size() == test.fail_access) throw Fault{1};
        if (offset == none || (!address && test.invalid)) throw Fault{2};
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
            (test.views == Views::no_records && a >= base && a < stack)) return {};
        const auto offset = position(a, n);
        if (offset == none || n == 0 || (!a && test.invalid)) return {};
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
    void invoke(WorldState &s, Word entry) {
        if (test.map) (native_run ? map::native::run : map::original::run)(s, entry);
        else (native_run ? live::native::run : live::original::run)(s, entry);
    }
};

// Script only the services outside the selected group. Verify whether the
// source called a direct, dispatched or required service at every return.
void service(WorldState &s, Word target, Word site, Word kind) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto &test = bank.test;
    const auto next = bank.peek(s.gp[4]);
    const Route *route{};
    for (const auto &r : routes) if (r.next == next && r.map == test.map) route = &r;
    if (!route || route->kind != kind || (site && route->site != site) ||
        (route->target && route->target != target))
        throw std::logic_error("wrong decal child route");
    site = route->site;
    bank.children.push_back({target, site, next, Snapshot::capture(s)});
    if (next == test.stop_child) throw Fault{3};
    const auto sp = s.gp[4];
    Word answer = test.salt, cleanup = 0;
    if (target == 0x32a660) {
        // Emulate _chkstk's return with the reserved frame in place.
        s.pop();
        s.gp[4] -= s.gp[0];
        s.gp[0] = next;
    } else if (target == 0x183af0) {
        // Both providers already own 183AF0. Use that incumbent service
        // for fault injection, where its PUSH commits ESP after a valid
        // write. Compare successful calls to the original instruction body.
        if (bank.native_run || test.fail_access) native_bsp_packed_normal::pack<true>(s);
        else (test.map ? map::original_pack : live::original_pack)(s);
    } else if (test.nested && (target == 0x185c00 || target == 0x181320 || target == 0x181cb0 ||
                               (target == 0x181da0 && test.entry == 0x181cb0) ||
                               (test.chain && (target == 0x182bb0 || target == 0x183c10)))) {
        ++bank.nested;
        bank.invoke(s, target);
    } else {
        switch (site) {
        case 0x183d32: break;
        case 0x183daf:
            if (test.chain && bank.peek(sp + 8) != 3 * 64) throw std::logic_error("wrong decal page count");
            cleanup = 12;
            answer = test.mode == 1 ? none : 0x12340001;
            break;
        case 0x183de7:
            cleanup = 12;
            answer = test.mode == 2 ? none : 0x43210002;
            break;
        case 0x183e17:
            if (s.gp[0] != 0x12340001) throw std::logic_error("wrong vertex allocation");
            answer = test.mode == 3 ? 0 : vertices;
            break;
        case 0x183e5a:
            cleanup = 4;
            bank.put(s.gp[0], test.x);
            bank.put(s.gp[0] + 4, test.y);
            bank.put(s.gp[0] + 8, test.z);
            answer = test.mask & 1;
            break;
        case 0x1841ac:
            bank.put(s.gp[7], test.y);
            bank.put(s.gp[7] + 4, test.z);
            bank.put(s.gp[7] + 8, test.x);
            break;
        case 0x1841b4: answer = test.salt; break;
        case 0x184649: cleanup = 12; break;
        case 0x184667: break;
        case 0x182c4f: {
            cleanup = 44;
            if (test.chain) {
                // Two clipped polygons from the external BSP surface scan.
                const auto dst = bank.peek(sp + 12);
                bank.put(bank.peek(sp + 44), 0u);
                bank.put(dst + 0x5802, std::uint16_t(2));
                bank.put(dst + 0x5000, std::uint16_t(8));
                bank.put(dst + 0x5002, std::uint16_t(3));
                bank.put(dst + 0x5004, std::uint16_t(5));
                for (Word i = 0; i < 8; ++i) {
                    bank.put(dst + 20 * i, one + (i << 20));
                    bank.put(dst + 20 * i + 4, half + (i << 20));
                    bank.put(dst + 20 * i + 8, one);
                    bank.put(dst + 20 * i + 12, i & 1 ? half : one);
                    bank.put(dst + 20 * i + 16, i & 2 ? one : half);
                }
                break;
            }
            const auto list = bank.peek(sp + 40);
            bank.put(bank.peek(sp + 44), test.count);
            for (Word i = 0; i < test.count; ++i) bank.put(list + 4 * i, i);
            if (test.repeat && s.gp[6] == 1) {
                bank.put(bank.peek(sp + 32) + 4, 2u);
                bank.put(bank.peek(sp + 36), 2u);
            }
            break;
        }
        case 0x182ea0: case 0x183346:
            s.fp.st(0) = test.overwrite ? 0.4375L : 0.0L;
            break;
        case 0x182f03: case 0x182f18:
            s.xmm[0] = _mm_set_ss((test.mode & 2) ? 3.0f : 0.0f);
            s.xmm[1] = _mm_set_ss(1.0f);
            break;
        case 0x183874: cleanup = 8; break;
        case 0x1839a2:
            cleanup = 44;
            bank.put(bank.peek(sp + 12) + 0x5802, std::uint16_t(s.gp[3]));
            break;
        case 0x18222c:
            for (Word j = 0; j < 13; ++j) {
                const Word value = !j ? (test.overwrite ? test.x : one) :
                    (j & 3) == 1 ? one : test.overwrite ? test.y : 0;
                bank.put(s.gp[7] + j * 4, value);
            }
            break;
        case 0x1829dd: cleanup = 16; answer = test.mask & 1; break;
        case 0x182b17:
            if (s.gp[2] != 2 || s.gp[6] != image) throw std::logic_error("wrong bitmap query");
            answer = test.mode & 1;
            break;
        case 0x182b26:
            if (bank.peek(sp + 4) != image || bank.peek(sp + 8) != 2)
                throw std::logic_error("wrong bitmap request");
            cleanup = 8;
            answer = test.mode & 2 ? 0 : 1;
            break;
        case 0x182b49: cleanup = 8; break;
        case 0x181597: case 0x1818a0:
            s.xmm[0] = _mm_castsi128_ps(_mm_cvtsi32_si128(test.mode & 4 ? 0 : int(one)));
            break;
        case 0x181615: case 0x18194f: case 0x181b67: {
            cleanup = 24;
            const auto dest = bank.peek(sp + 24);
            bank.put(dest, site == 0x181b67 ? 1u : 3u);
            bank.put(dest + 8, test.x);
            bank.put(dest + 12, test.y);
            bank.put(dest + 16, test.z);
            bank.put(dest + 32, std::uint16_t(0));
            bank.put(dest + 60, site == 0x18194f ? s.gp[5] : 0);
            answer = !(test.mode & 4);
            break;
        }
        case 0x1816aa: case 0x181799: case 0x1819e2: case 0x181bb4:
            cleanup = 28;
            answer = (test.mask & 1) && (site != 0x181bb4 || s.gp[7] >= (test.count % 6));
            break;
        case 0x1816f1: case 0x18171c: case 0x18172a: case 0x181735:
        case 0x18198e: case 0x18199c: case 0x1819a7: break;
        case 0x1817ab: cleanup = 16; break;
        case 0x181823:
            cleanup = 16;
            for (Word i = 0; i < test.count; ++i) bank.put(bank.peek(sp + 16) + i * 4, instances + i * 88);
            answer = test.count;
            break;
        case 0x181379: {
            cleanup = 20;
            const Word list = bank.peek(sp + 20);
            for (Word i = 0; i < 512; ++i) bank.put(list + 2 * i, std::uint16_t(i & 1));
            answer = test.mode & 4 ? 0xffff : test.count;
            break;
        }
        case 0x181d30:
            cleanup = 36;
            answer = !(test.mode & 1);
            break;
        case 0x181d57:
            cleanup = 16;
            bank.put(bank.peek(sp + 12) + 0x5802, std::uint16_t(test.count));
            break;
        case 0x181d74:
            cleanup = 24;
            answer = test.repeat && !bank.current++ ? 0x11110001u : none;
            break;
        case 0x1859eb: cleanup = 20; break;
        case 0x185c47: case 0x185ca2: case 0x185d6d: case 0x185de9:
        case 0x185e2c: case 0x185e6f: case 0x185eb2: case 0x185ef5:
            answer = s.gp[1] == child_shape ? 4 : test.opcode;
            if (test.overwrite) bank.put(s.gp[1], methods + 128);
            break;
        case 0x185c5f:
            cleanup = 8;
            for (Word i = 0; i < 16; ++i) bank.put(s.gp[1] + 4 * i, bank.peek(bank.peek(sp + 4) + 4 * i));
            break;
        case 0x185c7c: case 0x185db4: case 0x185e06: case 0x185e49:
        case 0x185e8c: case 0x185ecf: cleanup = 20; break;
        case 0x185d83: answer = test.count ? 0 : none; break;
        case 0x185da1: cleanup = 8; answer = child_shape; break;
        case 0x185dcc:
            cleanup = 4;
            answer = bank.peek(sp + 4) + 1;
            if (answer >= test.count) answer = none;
            break;
        case 0x185fb1: case 0x18601a: answer = test.count; break;
        case 0x1863dc: {
            cleanup = 12;
            const auto bounds = bank.peek(sp + 12);
            for (Word i = 0; i < 8; ++i) bank.put(bounds + 4 * i, i * test.salt);
            break;
        }
        case 0x187171: case 0x1871ac: break;
        case 0x1871a9: {
            cleanup = 8;
            const auto array = bank.peek(sp + 8);
            bank.put(array + 4, test.count);
            if (test.overwrite) {
                bank.put(array, output);
                bank.put(array + 8, 24u);
            }
            for (Word i = 0; i < test.count; ++i) bank.put(bank.peek(array) + 4 * i, i);
            break;
        }
        case 0x1871f3: answer = test.mask >> (s.gp[0] & 31); break;
        case 0x187207: case 0x187242: cleanup = 12; break;
        case 0x187253: break;
        case 0x18d54e:
            answer = test.mode & 1 ? none : 0xfefe0002;
            if (test.overwrite) bank.put(table + 0x44, slots + 2048);
            break;
        default: std::fprintf(stderr, "unexpected child %x\n", site);
            throw std::logic_error("unexpected decal service");
        }
        s.gp[0] = answer;
        if (test.clobber) {
            s.gp[1] = test.salt;
            if (site != 0x18d54e) s.gp[2] = ~test.salt;
            s.flags.load(test.salt);
            std::memset(s.xmm, int(test.salt >> 24), sizeof s.xmm);
        }
        s.pop();
        s.gp[4] += cleanup;
    }
    if (next == test.trace_after) bank.tracing = true;
    if (next == test.replace_after) bank.install_replacement();
}

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("unexpected effect tail");
    service(s, target, site, 1);
}

Bank::Bank(const Case &parameters) : test(parameters) {
    data.fill(std::byte{});
    put(0x46a338, 0x43ffc000u);
    put(0x46a33c, 0x447fe000u);
    put(0x46a0dc, 0xbf800000u);
    if (test.views == Views::ordinary_page) {
        direct = std::make_unique<SourceDirectPageIndex>();
        auto &block = direct->blocks[base >> 22];
        block = std::make_unique<SourceDirectPageIndex::Block>();
        for (Word i = 0; i < 32; ++i) (*block)[i] = {data.data() + i * 4096, true};
        direct_pages_ = direct.get();
    }
    const auto sp = stack + test.skew;
    put(sp, 0x267810u);
    put(0x4ecc18, owner);
    put(0x4f9b54, slots);
    put(0x4f9b5c, table);
    put(table + 0x44, slots);
    put(center, test.x);
    put(center + 4, test.y);
    put(center + 8, test.z);
    if (test.entry == 0x185910 || test.entry == 0x185c00) {
        std::memcpy(data.data() + position(0x1864a8, sizeof shape_table), shape_table, sizeof shape_table);
        if (test.branch) put(0x1864a8, test.branch);
        put(object, methods);
        put(child_shape, methods);
        put(child_shape + 12, test.r);
        for (Word i = 0; i < 64; ++i) put(methods + 4 * i, 0x3b0000u + 16 * i);
        put(object + 12, test.opcode == 9 ? test.count : test.opcode == 4 || test.opcode == 7 ? test.r : child_shape);
        for (Word i = 0; i < 8; ++i) {
            put(object + 16 + 16 * i, test.x);
            put(object + 20 + 16 * i, test.y);
            put(object + 24 + 16 * i, test.z);
            put(object + 28 + 16 * i, test.r);
        }
        if (test.opcode == 23) put(object + 48, child_shape);
        put(0x46a0cc, half);
        put(0x46a0d0, one);
        put(0x46a11c, 0x40000000u);
    }
    switch (test.entry) {
    case 0x183c10: {
        put(sp + 4, test.nested ? matrix : 0);
        put(sp + 8, 0xabcd0001u);
        put(sp + 12, surface);
        put(sp + 16, test.salt);
        put(sp + 20, geometry);
        put(sp + 24, settings);
        put(0x4f0414, table);
        put(table + 24, decal);
        put(decal, test.mask);
        put(decal + 4, std::uint16_t(test.opcode & 3));
        put(decal + 12, none);
        put(decal + 52, test.x);
        put(decal + 56, test.y);
        put(decal + 60, test.z);
        put(decal + 64, test.r);
        put(0x515f28, request);
        put(0x4f7220, owner);
        put(owner + 68, slots);
        put(0x51df54, clock_data);
        put(clock_data + 8, test.salt);
        put(0x4f3cd8, random_data);
        put(random_data + 4, test.salt);
        put(0x46a0cc, half);
        put(0x46a0d0, one);
        put(0x46a4d4, half);
        put(0x46a1c4, test.x);
        put(0x46a1c8, test.y);
        put(0x46a1cc, test.z);
        put(0x46a160, 0x37800000u);
        put(settings, std::uint8_t(test.alias));
        put(settings + 8, test.x);
        put(settings + 12, test.y);
        put(settings + 16, test.z);
        put(surface + 8, test.z);
        put(surface + 12, test.x);
        put(surface + 16, test.y);
        put(surface + 32, std::uint16_t(test.invalid ? 0xffff : 1));
        put(output + 144, test.mode & 4 ? one : 0);
        put(output + 236, test.overwrite ? test.x : 0);
        put(output + 240, test.overwrite ? test.y : one);
        put(output + 244, test.overwrite ? test.z : 0);
        put(output + 248, test.overwrite ? test.salt : one);
        put(output + 256, test.salt);
        const auto total = test.count + (test.repeat ? 6 : 0);
        put(geometry + 0x5802, std::uint16_t(test.repeat ? 2 : 1));
        put(geometry + 0x5000, std::uint16_t(total));
        put(geometry + 0x5002, std::uint16_t(test.count));
        put(geometry + 0x5004, std::uint16_t(6));
        for (Word i = 0; i < total; ++i) {
            const auto v = geometry + 20 * i;
            put(v, test.x + i);
            put(v + 4, test.y + i);
            put(v + 8, test.z + i);
            put(v + 12, i & 1 ? test.x : 0xbf800000u);
            put(v + 16, i & 2 ? test.r : half);
        }
        for (Word i = 0; i < 13; ++i) put(matrix + 4 * i, i == 0 && test.alias ? one : test.salt + i);
        break;
    }
    case 0x182bb0:
        put(sp + 4, request);
        put(sp + 8, 0xabcd0001u);
        put(sp + 12, geometry);
        put(sp + 16, output);
        put(0x4f0414, table);
        put(table + 24, decal);
        put(decal + 2, std::uint16_t(0));
        put(0x44eb3c, std::uint8_t(!test.invalid));
        put(0x44eb30, one);
        put(0x46a0d0, one);
        put(0x46a0dc, 0xbf800000u);
        put(0x46a0ec, 0x35800000u);
        put(0x46a164, one);
        put(0x46a12c, one);
        put(surface + 80, 0u);
        put(request + 12, planes);
        put(request + 44, surfaces);
        put(request + 52, edges);
        put(request + 60, vertices);
        put(output + 164, one);
        put(output + 68, test.mode & 1 ? 0 : one);
        put(output + 72, test.mode & 1 ? one : 0);
        put(output + 76, 0u);
        for (Word i = 0; i < 12; ++i) put(output + 172 + 4 * i, test.salt + i);
        for (Word i = 0; i < test.count; ++i) {
            const Word shape = test.alias ? 0 : i;
            put(surfaces + 8 * i, std::uint16_t(shape | (test.mask & 1u << i ? 0x8000 : 0)));
            put(surfaces + 8 * i + 2, std::uint16_t(i));
            put(planes + 16 * i, test.overwrite ? test.x : i & 1 ? 0 : one);
            put(planes + 16 * i + 4, test.overwrite ? test.y : i & 1 ? one : 0);
            put(planes + 16 * i + 8, test.overwrite ? test.z : 0u);
            put(edges + 12 * i, std::uint16_t(2 * i));
            put(edges + 12 * i + 2, std::uint16_t(2 * i + 1));
            put(edges + 12 * i + 4, std::uint16_t(i));
            put(edges + 12 * i + 6, std::uint16_t(i));
            put(edges + 12 * i + 10, std::uint16_t(i & 1 ? i : 0xffff));
            put(vertices + i * 32 + 16, test.mode & 4 ? 0u : test.x);
            put(vertices + i * 32 + 20, test.mode & 4 ? 0u : test.y);
            put(vertices + i * 32 + 24, test.mode & 4 ? 0u : test.z);
        }
        break;
    case 0x181cb0: case 0x181da0: {
        put(sp + 4, 0xabcd0001u);
        put(sp + 8, surface);
        put(sp + 12, center);
        put(sp + 16, test.r);
        put(sp + 20, Word(test.mode & 4));
        put(sp + 24, test.repeat ? 1 : none);
        put(sp + 28, 0u);
        put(sp + 32, output);
        put(sp + 36, settings);
        put(0x4f0414, table);
        put(table + 24, decal);
        put(table + 40, object);
        put(decal, (test.mask & 2 ? 8u : 0u) | (test.mask & 4 ? 32u : 0u) |
                   (test.mask & 8 ? 256u : 0u));
        put(decal + 6, std::uint16_t(test.capacity));
        put(decal + 16, half);
        put(decal + 20, test.r);
        put(decal + 24, test.overwrite ? test.z : 0);
        put(decal + 56, test.mode & 2 ? one : 0);
        put(decal + 140, 0x55550002u);
        put(object, std::uint16_t(test.mask & 1 ? 3 : 0));
        put(object + 60, test.count);
        put(object + 64, sequence);
        put(object + 72, image);
        for (Word j = 0; j < 8; ++j) put(sequence + j * 60 + 56, sprites);
        put(image + 4, std::uint16_t(test.salt));
        put(image + 6, std::uint16_t(test.salt >> 16));
        put(image + 80, test.mode & 1 ? output : 0u);
        put(image + 112, test.repeat ? 3u : 0u);
        put(0x4f2d58, 2u);
        put(surface + 8, test.x);
        put(surface + 12, test.y);
        put(surface + 16, test.z);
        put(surface + 40, test.overwrite ? test.x : 0u);
        put(surface + 44, test.overwrite ? test.y : 0u);
        put(surface + 48, test.overwrite ? test.z : 0xbf800000u);
        put(0x4f3cd8, random_data);
        put(random_data + 4, test.salt);
        put(0x51df54, test.repeat ? 0u : clock_data);
        put(clock_data, 1u);
        put(clock_data + 4, half);
        put(clock_data + 8, 12u);
        put(0x4f721c, history - 0x380c);
        put(0x4922c0, test.salt);
        for (Word j = 0; j < 24; ++j) {
            Word row = history + 44 * j;
            put(row, test.mode & 4 ? 0x12340001u : j < test.count ? 0xabcd0001u : 0);
            put(row + 4, test.x);
            put(row + 8, test.y);
            put(row + 12, test.z);
            put(row + 16, test.mask & 16 ? one : 0);
            put(row + 36, test.mode & 1 ? one : 0);
            put(row + 40, (j * 7) % 24);
        }
        put(0x46a0d0, one);
        put(0x46a0dc, 0xbf800000u);
        put(0x46a0ec, 0x35800000u);
        put(0x46a0e8, 0u);
        put(0x46a30c, 0x40000000u);
        put(0x46a160, 0x37800000u);
        put(0x44923c, 0x40c90fdbu);
        put(0x45695c, 0x7f7fffffu);
        put(settings, std::uint8_t(test.alias));
        put(settings + 4, test.x);
        put(settings + 20, test.salt);
        put(settings + 24, test.salt);
        for (Word j = 0; j < 8; ++j) {
            put(0x47520c + j * 2, std::uint16_t((j & 3) - 1));
            put(0x475220 + j * 2, std::uint16_t(((j + 1) % 3) - 1));
        }
        for (Word j = 0; j < 13; ++j) put(matrix + j * 4, j ? j & 1 ? test.z : test.x : test.y);
        if (test.entry == 0x181cb0) {
            put(decal + 12, none);
            put(0x515f28, request);
            put(0x4f7220, owner);
            put(owner + 68, slots);
            put(0x46a0cc, half);
            put(0x46a1c4, one);
            put(0x46a1c8, half);
            put(0x46a1cc, half);
            put(sp + 4, request);
            put(sp + 8, test.mode & 1 ? matrix : 0);
            put(sp + 20, test.repeat ? 1 : none);
            put(sp + 24, 0u);
            put(sp + 28, 0u);
            put(surface + 32, std::uint16_t(test.mode & 2 ? 0xffff : 1));
        }
        break;
    }
    case 0x181500:
        put(sp + 4, 0xfefe0001u);
        put(sp + 8, matrix);
        put(sp + 12, test.x);
        put(sp + 16, Word(test.alias));
        put(sp + 20, test.y);
        put(sp + 24, test.z);
        put(0x47a2a8, std::uint8_t(!test.invalid));
        put(0x4f0414, table);
        put(table + 24, object);
        put(object + 20, test.r);
        put(0x4f3cd8, slots);
        put(slots + 4, test.salt);
        put(0x4ecc10, request);
        put(owner + 0x144, instances);
        put(owner + 0x13c, source);
        put(owner + 0xa0, data_indices);
        put(0x46a18c, half);
        put(0x46a11c, 0x40000000u);
        put(0x46a0ec, half);
        put(0x46a16c, test.threshold);
        put(0x46a0d0, one);
        put(0x46a0dc, 0xbf800000u);
        put(0x46a130, one);
        put(matrix, test.y);
        put(matrix + 4, test.x);
        put(matrix + 8, test.z);
        put(surface, test.mode & 1 ? 3u : 1u);
        put(surface + 8, test.x);
        put(surface + 12, test.y);
        put(surface + 16, test.z);
        put(surface + 32, std::uint16_t(0));
        put(surface + 60, 0u);
        for (Word i = 0; i < 8; ++i) {
            put(instances + i * 88 + 60, test.y);
            put(instances + i * 88 + 64, test.z);
            put(instances + i * 88 + 68, test.salt);
        }
        break;
    case 0x181320:
        put(sp + 4, center);
        put(sp + 8, test.r);
        put(sp + 12, test.capacity);
        put(sp + 16, test.alias ? sp - 0x480 : output);
        put(0x46a0e8, test.threshold);
        put(0x4f3ce4, test.salt);
        put(owner + 0xa0, table);
        put(owner + 0x144, instances);
        for (Word i = 0; i < 2; ++i) {
            put(table + i * 176 + 0x98, i == 0 ? test.count : test.mode & 1);
            put(table + i * 176 + 0x9c, data_indices + i * 32);
            for (Word j = 0; j < 8; ++j)
                put(data_indices + i * 32 + j * 2, std::uint16_t((j + i) & 3));
        }
        for (Word j = 0; j < 4; ++j) {
            put(instances + j * 88 + 60, test.overwrite ? test.z : j * one);
            put(instances + j * 88 + 64, test.overwrite ? test.x : half);
            put(instances + j * 88 + 68, test.overwrite ? test.y : 0u);
            put(instances + j * 88 + 72, test.overwrite ? test.salt : one);
        }
        break;
    case 0x185c00:
        put(sp + 4, object);
        put(sp + 8, test.threshold);
        put(sp + 12, matrix);
        put(sp + 16, output);
        put(sp + 20, test.alias ? output : output + 4);
        put(output, test.z);
        put(output + 4, test.r);
        for (Word i = 0; i < 16; ++i) put(matrix + 4 * i, test.salt + i);
        break;
    case 0x185910:
        put(sp + 4, object);
        put(0x474d30, matrix);
        for (Word i = 0; i < 12; ++i) put(matrix + 4 + 4 * i, test.salt + i);
        put(0x45695c, test.x);
        put(0x44aac8, test.y);
        break;
    case 0x1870c0:
        put(sp + 4, request);
        put(0x4f9b50, slots);
        put(slots, std::uint8_t(!(test.mode & 1)));
        put(0x4f0414, table);
        put(request, 0xcafe0001u);
        put(table + 24, object);
        put(object + 4, test.r);
        put(object + 32, test.x);
        put(object + 36, test.y);
        put(request + 48, test.x);
        put(request + 52, test.y);
        put(request + 56, test.z);
        put(0x502088, test.mode & 2 ? 0u : source);
        put(source, methods);
        put(methods + 40, 0x123400u);
        put(methods + 20, 0x123500u);
        put(0x48c938, source);
        put(owner + 0x210, instances);
        for (Word i = 0; i < test.count; ++i) {
            put(instances + 32 * i, std::uint16_t(test.salt + i));
            put(instances + 32 * i + 2, std::uint16_t(i + 1));
            put(instances + 32 * i + 4, test.salt ^ i);
        }
        break;
    case 0x18a850:
        for (Word i = 0; i < 4; ++i) put(slots + 0x58 + 0x94 * i, (test.mask >> i) & 1 ? object : ~object);
        break;
    case 0x18d540:
        put(sp + 4, test.salt);
        break;
    }
    if (!test.missing) services.required_owner = [this](SourcePhysicsContactMemory &memory,
        const SourcePhysicsContactRuntimeCall &call, SourcePhysicsContactRuntimeAbi &abi,
        const SourcePhysicsContactRecordObserver &observer) {
        WorldState child{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
        if (call.tail && call.instruction == 0x185f02 && call.target == 0) throw Fault{10};
        child.load(abi);
        service(child, call.target, call.instruction, 2);
        abi = child.save();
    };
}

void Bank::run(bool use_native) {
    tracing = test.observe == Observe::first_trace;
    second = test.observe == Observe::second_trace;
    const bool plain = test.observe == Observe::plain;
    WorldState *state{};
    services.instruction = [this, &state, plain](Word site) {
        pc = site;
        if (tracing || second || plain) trace.push_back(site);
    };
    if (!plain) {
        services.instruction_cursor = {&pc, &tracing, &second, sites, std::this_thread::get_id(),
            &services.instruction.target_type(), true, test.observe != Observe::arbitrary_store};
    }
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
    s.gp = {0x41ac0001, object, ~test.salt, test.salt, stack + test.skew, 0xdd58c9e7, 0x13572468, 0xabcd2323};
    switch (test.entry) {
    case 0x183c10: s.gp[1] = output; break;
    case 0x182bb0: s.gp[2] = surface; break;
    case 0x181da0: s.gp[1] = test.mode & 1 ? matrix : 0; break;
    case 0x181500:
        s.gp[1] = test.mode & 2 ? 0 : surface;
        s.gp[2] = center;
        break;
    case 0x181320:
        s.gp[0] = test.mode & 1 ? 0u : none;
        s.gp[1] = test.mode & 2 ? none : 0x84210000;
        break;
    case 0x181cb0:
        s.gp[1] = test.mode & 4 ? none : 0x12340001;
        s.gp[3] = surface;
        break;
    case 0x185910:
        s.gp[1] = test.alias ? output : output + 4;
        s.gp[2] = output;
        break;
    case 0x18a850: s.gp[2] = object; break;
    case 0x18d540: s.gp[6] = test.mode & 2 ? none : object; break;
    }
    s.fs_base = fs;
    s.other_flags = test.reverse ? 1026 : 2;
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
        invoke(s, test.entry);
    } catch (Fault e) { failed = e.cause; }
    catch (const std::runtime_error &error) {
        const std::string_view reason(error.what());
        if (reason == "Required original solver x87 stack-fault owner unavailable") failed = 5;
        else if (reason == "Required original mixed MMX/x87 operation owner unavailable") failed = 6;
        else if (reason == "Required original contact RDTSC owner unavailable") failed = 7;
        else if (reason == "Unbound TU1.5 contact dispatch target") failed = 8;
        else if (reason == "Required original solver dispatch target unavailable") failed = 9;
        else if (reason == "Required original active MMX callee owner unavailable") failed = 11;
        else if (reason == "Required original contact runtime callee unavailable") failed = 12;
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
    unsigned pages{}, allocations{}, mappings{}, released{}, packed{};
    unsigned nested{}, children{}, collected{}, published{}, radial{}, queries{}, requests{}, directions{}, basis{};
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
    std::fprintf(stderr, "Decal mismatch %s, entry %x, case %u, opcode %x, salt %x, stop %u, "
        "cursor %x/%x, faults %u/%u\n", reason, a.test.entry, counts.total, a.test.opcode, a.test.salt,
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
        if (test.chain) {
            constexpr Word fan[]{0, 1, 2, 0, 3, 4, 5, 6, 3, 6, 7, 3};
            for (Word i = 0; i < std::size(fan); ++i) {
                const auto address = vertices + 16 * i;
                if (a.peek(address) != one + (fan[i] << 20) ||
                    a.peek(address + 4) != half + (fan[i] << 20) ||
                    a.peek(address + 8) != one)
                    mismatch("published fan", a, b);
            }
            counts.pages += 3;
        }
        for (const auto &child : a.children) {
            if (test.observe == Observe::live && !test.trace_after && !test.replace_after)
                reached.try_emplace(child.next | (test.map ? 0x80000000u : 0), test);
            ++counts.children;
            counts.queries += child.pc == 0x182b17;
            counts.requests += child.pc == 0x182b26;
            counts.directions += child.pc == 0x18222c;
            counts.allocations += child.pc == 0x183daf;
            counts.mappings += child.pc == 0x183e17;
            counts.released += child.pc == 0x184667;
            counts.packed += child.pc == 0x183fd8;
        }
        counts.nested += a.nested;
        for (const auto &event : a.writes) {
            counts.collected += event.instruction == 0x1814ac;
            counts.published += event.instruction == 0x181d86;
            counts.radial += event.instruction == 0x18720c;
            counts.basis += event.instruction == 0x182884;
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
        if ((test.chain || test.entry == 0x183c10) && observe == Observe::mmx) {
            check(test, test.invalid || !test.count || test.mode == 1 || test.mode == 2 ? 0 : 11);
            continue;
        }
        check(test, test.entry == 0x181da0 && !test.map && observe == Observe::mmx &&
                    !(test.mode & 4) && !(test.repeat && (test.mode & 1)) &&
                    !((test.mask & 16) && test.capacity && test.capacity <= test.count) ? 11 : 0);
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
    for (const auto [n, map] : entries) if (n != 0x185c00) exercise({.entry = n, .map = map});
    for (bool map : {false, true}) {
        exercise({.entry = 0x183c10, .map = map, .count = 5, .clobber = true, .repeat = true, .nested = true});
        exercise({.entry = 0x183c10, .map = map, .count = 4, .mode = 4, .alias = true, .nested = true});
        exercise({.entry = 0x183c10, .map = map, .mode = 1});
        exercise({.entry = 0x183c10, .map = map, .mode = 2});
        exercise({.entry = 0x183c10, .map = map, .mode = 3});
        exercise({.entry = 0x183c10, .map = map, .invalid = true});
        exercise({.entry = 0x182bb0, .map = map, .mask = 0, .mode = 4, .alias = true});
        exercise({.entry = 0x182bb0, .map = map, .count = 2, .mask = 0, .mode = 3,
                  .skew = 5, .overwrite = true, .clobber = true, .repeat = true});
        exercise({.entry = 0x182bb0, .map = map, .count = 1, .mask = 0, .reverse = true});
        exercise({.entry = 0x182bb0, .map = map, .count = 1, .mask = 0, .mode = 4, .reverse = true});
        check({.entry = 0x181cb0, .map = map, .mask = 7, .nested = true});
        exercise({.entry = 0x181cb0, .map = map, .mask = 0, .nested = true, .chain = true});
        check({.entry = 0x181cb0, .map = map, .mask = 0, .repeat = true, .nested = true});
        exercise({.entry = 0x181da0, .map = map, .mask = 7, .mode = 2, .clobber = true});
        exercise({.entry = 0x181da0, .map = map, .mask = 2, .mode = 1, .alias = true});
        exercise({.entry = 0x181da0, .map = map, .mask = 16, .capacity = 2});
        exercise({.entry = 0x181da0, .map = map, .mask = 12, .mode = 6, .skew = 7, .repeat = true});
        exercise({.entry = 0x181da0, .map = map, .mask = 15, .mode = 3, .overwrite = true});
    }
    check({.entry = 0x181da0, .missing = true}, 12);
    check({.entry = 0x181da0, .depth = 7}, 5);
    for (const auto type : shapes)
        exercise({.entry = 0x185c00, .opcode = type, .skew = type & 15, .overwrite = true, .clobber = true});
    for (const auto type : shapes)
        exercise({.entry = 0x185910, .opcode = type, .alias = true, .nested = true}, false);
    check({.entry = 0x185c00, .opcode = 12}, 10);
    check({.entry = 0x185c00, .opcode = 4, .branch = 0x123456}, 8);
    check({.entry = 0x185c00, .opcode = 4, .branch = 0x1d4a9}, 9);
    exercise({.entry = 0x181500, .mode = 1, .skew = 3, .overwrite = true, .clobber = true});
    exercise({.entry = 0x181500, .count = 0, .mask = 0, .mode = 2});
    exercise({.entry = 0x181500, .alias = true});
    exercise({.entry = 0x181500, .mode = 1, .nested = true}, false);
    exercise({.entry = 0x181500, .invalid = true});
    check({.entry = 0x181500, .depth = 8}, 5);
    exercise({.entry = 0x181320, .r = 0, .alias = true});
    exercise({.entry = 0x181320, .mode = 2, .skew = 3});
    exercise({.entry = 0x181320, .count = 5, .skew = 7, .overwrite = true, .clobber = true});
    exercise({.entry = 0x181cb0, .skew = 3, .repeat = true});
    exercise({.entry = 0x181cb0, .map = true, .mode = 1});
    exercise({.entry = 0x185910, .skew = 9, .alias = true});
    exercise({.entry = 0x1870c0, .skew = 2, .overwrite = true, .clobber = true});
    exercise({.entry = 0x18a850, .mask = 15});
    exercise({.entry = 0x18d540, .overwrite = true, .clobber = true});
}

void callbacks() {
    for (const auto &route : routes) {
        const auto key = route.next | (route.map ? 0x80000000u : 0);
        if (!reached.contains(key)) {
            std::fprintf(stderr, "missing continuation %x\n", key);
            std::exit(2);
        }
        auto test = reached.at(key);
        test.trace_after = route.next;
        check(test);
        test.trace_after = 0;
        test.replace_after = route.next;
        check(test);
        test.replace_after = 0;
        test.stop_child = route.next;
        check(test, 3);
    }
}

void randomized(unsigned cases) {
    std::mt19937 source{0x312e9610};
    const auto random = [&] { return Word(source()); };
    constexpr Word floating[]{0, 0x80000000, 1, 0x7fffff, 0x7f800000, 0x7fffffff, 0x7fc12345, 0x7f800123,
                              0xffc12345, 0xff802244, 0x40000000, 0xbf800000, one, half};
    const auto value = [&] { return (random() & 1) ? random() : floating[random() % std::size(floating)]; };
    for (unsigned i = 0; i < cases; ++i) {
        Case test{};
        test.entry = entries[i % std::size(entries)].address;
        test.map = entries[i % std::size(entries)].map;
        test.salt = random();
        test.csr = 0x1f80 | (random() & 0xe07f);
        test.cw = 0x27f | (random() & 0xc00);
        test.depth = random() % 7;
        test.count = random() & 7;
        test.mask = random();
        test.mode = random() & 7;
        test.capacity = random() & 15;
        test.opcode = shapes[random() % std::size(shapes)];
        test.x = value();
        test.y = value();
        test.z = value();
        test.r = value();
        test.threshold = random();
        test.skew = random() & 15;
        test.overwrite = random() & 1;
        test.clobber = random() & 1;
        test.repeat = random() & 1;
        test.alias = random() & 1;
        test.nested = random() & 1;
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
    if (!counts.queries || !counts.requests || !counts.directions || !counts.basis ||
        !counts.pages || !counts.packed || !counts.released ||
        !counts.collected || !counts.published || !counts.radial || !counts.faults ||
        !counts.rejected || (!reference && !counts.views)) return 3;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"collected\":%u,\"published\":%u,"
                "\"radial\":%u,\"nested\":%u,\"children\":%u,\"returns\":%zu,"
                "\"queries\":%u,\"requests\":%u,\"directions\":%u,\"basis\":%u,"
                "\"pages\":%u,\"allocations\":%u,\"mappings\":%u,\"released\":%u,\"packed\":%u}\n",
                counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
                counts.observed, counts.collected, counts.published, counts.radial, counts.nested,
                counts.children, reached.size(), counts.queries, counts.requests, counts.directions, counts.basis,
                counts.pages, counts.allocations, counts.mappings, counts.released, counts.packed);
}
