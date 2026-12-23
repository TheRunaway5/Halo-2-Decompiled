// Built by tools/validate_native_frame_map_support.py. Each side runs
// the same child scripts against the installed ABI, including direct and
// virtual calls, mutation, visible faults and mid-call service changes.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_frame_map_support.hpp"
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
#include "map_support_fixture.inc"
using Registers = native_object_tick_detail::Registers<WorldState>;
struct Snapshot : Registers {
    Word x87;
    static Snapshot capture(const WorldState &s) {
        return {Registers::capture(s), source_x87_exception_flags()};
    }
    bool same(const Snapshot &other) const { return x87 == other.x87 && Registers::same(other); }
};
constexpr Word base = 0x64000000, body_a = base + 0x100, body_b = base + 0x140;
constexpr Word shape_a = base + 0x200, shape_b = base + 0x240, shape_c = base + 0x280;
constexpr Word input = base + 0x300, filter = base + 0x340, collector = base + 0x380;
constexpr Word methods = base + 0x410, alt_methods = base + 0x4a0, fs = base + 0x540;
constexpr Word object = base + 0x600, old_body = base + 0x680, replacement = base + 0x750;
constexpr Word other = base + 0x800, rows = base + 0x900, reserved = base + 0xa00;
constexpr Word monitor = base + 0xb00, diagnostic = base + 0xb80, root = base + 0xc00;
constexpr Word query = base + 0xd04, center = base + 0xd43, bounds = base + 0xe00;
constexpr Word output = base + 0xf00, code = base + 0x1000, node = code + 48;
constexpr Word source = base + 0x1ffd, dispatcher = base + 0x2500, stack = base + 0x6100;
constexpr Word tags = base + 0x3000, model = base + 0x3100, shape_table = base + 0x3200;
constexpr Word instance = base + 0x3400, transforms = base + 0x3800, geometry = base + 0x3a00;
constexpr Word partition = base + 0x3c00, shapes = base + 0x3d00, detail = base + 0x3e00;
constexpr Word matrix = base + 0x3f00, pool = base + 0x3900;
constexpr Word none = ~0u, one = 0x3f800000, half = 0x3f000000;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};

Word arguments(Word entry) {
    switch (entry) {
    case 0xc5b00: case 0x1f7330: return 8;
    case 0x30a960: return 12;
    case 0x2e9610: case 0x30a320: return 8;
    case 0x2e4820: case 0x2e88b0: case 0x315e10: case 0x325bd0: case 0x325c40: return 4;
    default: return 0;
    }
}
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_records };

struct Case {
    Word entry = 0x2f5e60, salt = 0xf04a9b12, csr = 0x1f80, cw = 0x27f, depth = 1;
    Word count = 3, mask = 5, refs = 1, mode{}, capacity{}, stamps = 2, displacement = 0x100;
    Word opcode = 0x31, axis = 17, radius = 1000, offset{}, scale = one, shift = 16;
    Word x = one, y = 0xbf800000, z = half, r = 0x41000000, threshold{}, branch{}, skew{};
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool overwrite{}, clobber{}, invalid{}, repeat{}, reverse{}, missing{}, alias{}, authored{};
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
    std::array<std::byte, 0x7400> data;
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
        if (address >= 0x30a870 && end <= 0x30a95c) return 0x7000 + address - 0x30a870;
        if (address >= 0x48c974 && end <= 0x48c9a0) return 0x7100 + address - 0x48c974;
        if (address >= 0x4f721c && end <= 0x4f7224) return 0x7240 + address - 0x4f721c;
        if (address == 0x48c938 && size == 4) return 0x7248;
        if (address == 0x52be70 && size == 4) return 0x724c;
        if (address == 0x4ecbd0 && size == 4) return 0x7250;
        if (address == 0x4f0414 && size == 4) return 0x7254;
        if (address == 0x4f3cd8 && size == 4) return 0x7258;
        if (address == 0x4ecbec && size == 4) return 0x725c;
        if (address == 0x51df54 && size == 4) return 0x7260;
        if (address >= 0x46a0c8 && end <= 0x46a164) return 0x7300 + address - 0x46a0c8;
        if (end <= 4) return 0x7200 + address;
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
        if (test.authored && address >= authored_code &&
            std::uint64_t(address) + bytes.size() <= authored_code + scene.size()) {
            accesses.push_back({pc, address, Word(bytes.size()), false});
            std::memcpy(bytes.data(), scene.data() + (address - authored_code), bytes.size());
            return;
        }
        const auto offset = access(address, bytes.size(), false);
        std::memcpy(bytes.data(), data.data() + offset, bytes.size());
    }
    void write(Word address, std::span<const std::byte> bytes) override {
        const auto offset = access(address, bytes.size(), true);
        std::memcpy(data.data() + offset, bytes.data(), bytes.size());
        if (test.overwrite && pc == 0x2e4826) put(source + 20, test.salt);
        if (test.overwrite && pc == 0x2e88eb) put(object + 12, other);
        if (test.overwrite && pc == 0x506be) put(peek(0x4f3cd8) + 4, test.mask);
        if (test.overwrite && pc == 0xc5caa) put(model + 2, std::uint16_t(0));
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if (test.views == Views::none || (test.views == Views::stack && a >= stack - 512) ||
            (test.views == Views::no_records && a >= base && a < stack)) return {};
        if (test.authored && a >= authored_code && std::uint64_t(a) + n <= authored_code + scene.size()) {
            ++views;
            return std::span(scene).subspan(a - authored_code, n);
        }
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
    void program();
    void install_replacement() {
        services.instruction = [this](Word site) { trace.push_back(pc = site); };
    }
    void run(bool native);
};


// A call into another installed body executes that body. The remaining
// services are fixtures, with the original cleanup and volatile registers.
void service(WorldState &s, Word target, Word site) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto &test = bank.test;
    const auto next = bank.peek(s.gp[4]);
    const Route *route{};
    for (const auto &r : routes) if (r.next == next) route = &r;
    if (!route || (site ? route->site != site || route->direct : target != route->direct))
        throw std::logic_error("wrong map support child route");
    site = route->site;
    bank.children.push_back({target, site, next, Snapshot::capture(s)});
    if (next == test.stop_child) throw Fault{3};
    if (target == 0x2f5e60 || target == 0x30a960 || target == 0x30a320 || target == 0x315e10 ||
        target == 0x2e88b0 || target == 0x50680) {
        ++bank.nested;
        (bank.native_run ? native::run : original::run)(s, target);
        if (target == 0x50680 && test.overwrite) bank.put(model + 0x68, 1u);
    } else {
        Word answer = test.salt, cleanup = 0;
        switch (site) {
        case 0xc5ba9: answer = 0x25670011; break;
        case 0xc5bb6:
            if (target != 0xbcdf0 || bank.peek(s.gp[4] + 4) != none)
                throw std::logic_error("unexpected attachment lookup");
            cleanup = 4;
            answer = test.mode == 4 ? 0 : instance;
            break;
        case 0xc5bc7: answer = test.mode == 5 ? none : 1; break;
        case 0xc5c29:
            if (target != 0xc62b0 || bank.peek(s.gp[4] + 4) != 0x25670011)
                throw std::logic_error("unexpected attachment comparison");
            cleanup = 8;
            answer = test.mode == 6 ? none : 2;
            if (test.overwrite) bank.put(s.gp[4] + 40, test.salt);
            break;
        case 0xc5c3a:
            bank.put(s.gp[6], s.gp[0]);
            break;
        case 0xc5c48:
            answer = (s.gp[0] & 0xffff) == 3 ? none : s.gp[0] + 1;
            break;
        case 0xc5c69:
            if (target != 0x16e6a0 || s.gp[2] != pool)
                throw std::logic_error("unexpected effect allocation");
            answer = test.mode == 7 ? none : 0xb35d0001;
            break;
        case 0x1f752b:
            bank.put(s.gp[6] + 0x48, model);
            bank.put(s.gp[6] + 0x50, transforms);
            for (Word i = 4; i <= 48; i += 4) bank.put(s.gp[6] + 8 + i, test.salt + i);
            break;
        case 0x1f7420: case 0x1f758a:
            if (target != 0x283450) throw std::logic_error("wrong shape reference service");
            answer = (test.mode >> 1) & 1;
            if (test.overwrite) bank.put(shape_c, alt_methods);
            break;
        case 0x1f743a: case 0x1f75a4:
            if (target != bank.peek(bank.peek(s.gp[1]))) throw std::logic_error("wrong shape destructor");
            cleanup = 4;
            if (test.overwrite) bank.put(instance + 0x116, std::uint16_t(0x180));
            break;
        case 0x2f7620:
            answer = object;
            cleanup = 8;
            break;
        case 0x2f769d:
            bank.put(s.gp[1], test.salt);
            if (test.overwrite) bank.put(shape_c, alt_methods);
            cleanup = 8;
            break;
        case 0x2f76c6:
            answer = 2;
            if (test.overwrite) bank.put(shape_a, alt_methods);
            break;
        case 0x2f76d2:
            answer = 3;
            if (test.overwrite) bank.put(dispatcher + 0x18c + 4 * 67, 0xa31875u);
            break;
        case 0x2f76f3:
            if (target != bank.peek(dispatcher + 0x18c + 4 * 67))
                throw std::logic_error("wrong transformed pair service");
            if (test.overwrite) bank.put(bank.peek(fs), test.salt + 4);
            break;
        case 0x2f5eb0: answer = 3; break;
        case 0x2f5ebb: answer = test.count ? 0 : none; break;
        case 0x2f5edd:
            cleanup = 24;
            answer = bank.peek(s.gp[4] + 4);
            bank.put(answer, std::uint8_t((test.mask >> (s.gp[7] & 31)) & 1));
            if (test.overwrite) bank.put(shape_a, alt_methods);
            break;
        case 0x2f5eee:
            cleanup = 8;
            answer = shape_c;
            if (test.overwrite) bank.put(shape_c, alt_methods);
            break;
        case 0x2f5efd:
            answer = 2;
            if (test.overwrite) bank.put(input, dispatcher + 8);
            break;
        case 0x2f5f19: break;
        case 0x2f5f28:
            cleanup = 4;
            answer = s.gp[7] + 1 < test.count ? s.gp[7] + 1 : none;
            break;
        case 0x2f297a:
            if (test.overwrite) bank.put(bank.peek(fs), test.salt);
            break;
        case 0x315e2c: case 0x30a84b: {
            const auto field = bank.peek(s.gp[4] + 4);
            if (bank.peek(s.gp[4] + 8) != 4) throw std::logic_error("incorrect array growth stride");
            bank.put(field, reserved);
            bank.put(field + 8, 0x80000010u);
            if (test.overwrite) bank.put(field + 4, 2u);
            break;
        }
        case 0x325bf1: case 0x325c61:
            cleanup = 4;
            if (test.overwrite) bank.put(object + (site == 0x325bf1 ? 12 : 16), other);
            break;
        case 0x325c05: case 0x325c75: answer = (test.salt & ~255u) | ((test.mode >> 2) & 1); break;
        case 0x325c26: case 0x325c96: cleanup = 4; break;
        case 0x30a7ae: case 0x30a7c2: answer = diagnostic; break;
        case 0x30a7b2: case 0x30a7c7: break;
        default: throw std::logic_error("unexpected map support child");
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

void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail && target == 0x16e8a0 &&
        (site == 0x180740 || site == 0x180760 || site == 0x18077f)) {
        auto &bank = static_cast<Bank &>(s.memory);
        bank.children.push_back({target, site, bank.peek(s.gp[4]), Snapshot::capture(s)});
        if (bank.test.stop_child == site) throw Fault{3};
        s.gp[0] ^= bank.test.salt;
        s.pop();
        return;
    }
    if (tail) throw std::logic_error("unexpected map support tail");
    service(s, target, site);
}

// Use the actual TU1.5 dispatch tables. Both branches of a split end in
// distinct keys. A repeated property or key operation reuses local bounds.
void Bank::program() {
    for (Word i = 0; i < std::size(selector); ++i) put(0x30a8f0 + i, selector[i]);
    for (Word i = 0; i < std::size(targets); ++i) put(0x30a870 + i * 4, targets[i]);
    put(0x48c99c, diagnostic);
    put(diagnostic, methods);
    const auto op = test.opcode;
    if (test.branch) put(0x30a870 + 4 * selector[op], test.branch);
    auto byte = [&](Word index, Word value) { put(node + index, std::uint8_t(value)); };
    byte(0, op);
    for (Word i = 0; i < 4; ++i) byte(i + 1, test.salt >> (i * 8));
    const auto leaf = [&](Word at) {
        if (test.repeat) {
            byte(at, 0x09);
            byte(++at, 0xfb);
            ++at;
        }
        byte(at, 0x31);
    };
    if (op >= 1 && op <= 4) {
        leaf(4);
    } else if (op >= 5 && op <= 7) {
        const Word width = op - 4;
        for (Word i = 1; i < width; ++i) byte(i, 0);
        byte(width, 2);
        leaf(3 + width);
    } else if ((op >= 9 && op <= 11) || (op >= 0x60 && op <= 0x6b)) {
        const Word group = op < 12 ? op - 9 : (op - 0x60) / 4;
        leaf(1u + (1u << group));
    } else if (op >= 0x10 && op <= 0x1c) {
        byte(1, test.threshold);
        byte(2, test.threshold >> 8);
        byte(3, 4);
        leaf(4);
        byte(8, 0x32);
    } else if (op >= 0x20 && op <= 0x22) {
        byte(1, test.threshold);
        byte(2, 4);
        leaf(3);
        byte(7, 0x32);
    } else if (op >= 0x23 && op <= 0x25) {
        byte(1, test.threshold);
        byte(2, test.threshold >> 8);
        byte(3, 0);
        byte(4, 1);
        byte(5, 0);
        byte(6, 5);
        leaf(8);
        byte(12, 0x32);
    } else if (op >= 0x26 && op <= 0x28) {
        byte(1, test.threshold);
        byte(2, test.threshold >> 8);
        leaf(3);
    } else if (op >= 0x29 && op <= 0x2b) {
        byte(5, test.threshold);
        byte(6, test.threshold >> 8);
        leaf(7);
    }
}

Bank::Bank(const Case &parameters) : test(parameters) {
    data.fill(std::byte{});
    if (test.views == Views::ordinary_page) {
        direct = std::make_unique<SourceDirectPageIndex>();
        auto &block = direct->blocks[base >> 22];
        block = std::make_unique<SourceDirectPageIndex::Block>();
        for (Word i = 0; i < 7; ++i) (*block)[i] = {data.data() + i * 4096, true};
        direct_pages_ = direct.get();
    }
    const auto sp = stack + test.skew;
    put(sp, 0x4ce4b1u);
    put(fs, test.salt);
    for (const auto v : {methods, alt_methods})
        for (Word i : {0, 4, 20, 44, 48, 52}) put(v + i, v + 0x60000 + 4 * i);
    switch (test.entry) {
    case 0x50680: case 0xc5b00: {
        // Conflicting seed and output fields are legal. Exercise stream
        // aliasing in both directions, including unaligned stack entries.
        put(0x46a0c8, 0x4f800000u);
        put(0x46a160, test.scale);
        put(0x46a0dc, test.y);
        put(0x46a0d0, test.z);
        const Word destination = test.entry == 0x50680 ? output : transforms + 0x130;
        const Word rng = test.alias ? destination - 4 : monitor;
        put(0x4f3cd8, rng);
        put(rng + 4, test.salt);
        if (test.entry == 0x50680) break;
        put(sp + 4, test.mode == 10 ? none : 0x87210001u);
        put(sp + 8, test.mode == 11 ? none : 0xb53c0001u);
        put(0x4ecbec, test.mode == 8 ? 0u : pool);
        put(pool + 0x29, std::uint8_t(test.mode != 9));
        put(pool + 0x24, 0x110u);
        put(pool + 0x44, transforms);
        put(0x51df54, test.mode == 12 ? 0u : input);
        put(input, std::uint8_t(test.mode != 13));
        put(input + 4, test.x);
        put(input + 8, test.salt);
        put(0x4f0414, tags);
        put(tags + 24, model);
        put(tags + 40, detail);
        put(model + 2, std::uint16_t(test.mode >= 2 && test.mode <= 6 ? 2 : test.mode & 1));
        put(model + 4, Word(test.mode != 14));
        put(model + 0x68, test.count);
        put(detail + 2, std::uint16_t(1));
        put(0x4ecbd0, object);
        put(object + 0x44, rows);
        put(rows + 15, std::uint8_t(test.mode == 3 ? 4 : 5));
        put(rows + 20, instance);
        put(instance + 0xc8, 0x99850003u);
        for (Word i = 1; i <= 3; ++i) {
            const Word row = transforms + i * 0x110;
            put(row, 0x34bc9088u);
            put(row + 8, i == 2 ? 1u : 2u);
            put(row + 12, test.salt + i);
        }
        break;
    }
    case 0x1806f0: {
        put(0x4f721c, base + 0x1400);
        put(0x4f7220, pool);
        put(pool + 0x44, rows);
        const auto row = rows + 64;
        put(row + 0x34, test.alias ? 0xa34c0001u : test.mode & 1 ? none : 0xa34c0002u);
        put(row + 0x30, test.mode & 2 ? none : 0xa4320003u);
        put(row + 10, std::uint16_t(test.mode & 4 ? none : test.overwrite ? -3 : 19));
        put(row + 3, std::uint8_t(test.overwrite ? 255 : 1));
        break;
    }
    case 0x2f75f0:
        put(sp + 4, body_a);
        put(sp + 8, body_b);
        put(sp + 12, input);
        put(sp + 16, collector);
        put(0x48c938, filter);
        put(filter, methods);
        put(methods + 16, 0x3a5420u);
        put(body_a, shape_a);
        put(body_b, shape_b);
        put(body_b + 4, test.mask);
        put(body_b + 8, test.alias ? source : transforms + test.skew);
        for (Word i = 0; i < 96; i += 4) put(peek(body_b + 8) + i, test.salt ^ i);
        put(shape_a, methods);
        put(shape_b + 12, shape_c);
        put(shape_c, methods);
        put(input, dispatcher);
        put(dispatcher + 0x18c + 4 * 67, 0xa188b2u);
        break;
    case 0x1f7330: {
        const bool collision = (test.mode & 1) != 0;
        const Word key = (collision ? 0x80000000u : 0xa0000000u) | (0x22u << 16) | 2;
        put(sp + 4, key);
        put(sp + 8, test.invalid ? 0u : test.alias ? matrix : output + test.skew);
        put(0x52be70, rows);
        put(rows + 8, 0xd0410001u);
        put(0x4ecbd0, pool);
        put(pool + 0x44, rows);
        put(rows + 20, instance);
        put(instance, 0x918a0001u);
        put(instance + 0x116, std::uint16_t(0x140));
        put(0x4f0414, tags);
        put(tags + 24, geometry);
        put(geometry + 0x38, 0xa0000002u);
        put(tags + 40, model);
        put(model + 0x74, partition);
        put(partition + 0x2c, shape_table);
        put(model + 12, 0xe8160003u);
        put(tags + 56, detail);
        const int group = test.overwrite ? -1 : 1;
        const int child = test.overwrite ? -1 : 2;
        put(partition + 0x24, std::uint8_t(group));
        put(partition + 0x25, std::uint8_t(group));
        put(shape_table + 13, std::uint8_t(child));
        put(shape_table + 14, std::uint8_t(child));
        put(detail + 0x20, shapes);
        put(model + 0xc4, shapes);
        put(shapes + 8 + 12 * group, reserved);
        if (collision) put(reserved + 16 + 20 * child, shape_c - 64);
        else {
            put(reserved + 8 + 12 * child, root);
            put(root, std::uint16_t(group));
            put(model + 0x3c, shape_table + 0x200);
            const Word shape = shape_table + 0x200 + group * 144;
            put(shape + 0x38, shape_c);
            put(shape, std::uint16_t(test.mode & 4 ? none : 2));
        }
        put(shape_c, methods);
        put(shape_c + 6, std::uint16_t(test.refs));
        for (Word axis : {instance + 0x140, instance + 0x180, transforms + 2 * 52})
            for (Word i = 4; i <= 48; i += 4) put(axis + i, test.salt + i);
        break;
    }
    case 0x2f2930: case 0x2f6390: case 0x2f5e60:
        put(0x48c974, monitor);
        put(0x48c978, monitor + 12 * test.stamps);
        put(sp + 4, test.entry == 0x2f5e60 ? body_a : body_b);
        put(sp + 8, test.entry == 0x2f5e60 ? body_b : body_a);
        put(sp + 12, input);
        put(sp + 16, collector);
        put(body_a, shape_a);
        put(body_a + 8, test.salt);
        put(body_b, shape_b);
        for (const auto shape : {shape_a, shape_b, shape_c, filter}) put(shape, methods);
        put(input + 4, filter);
        put(input, dispatcher);
        put(dispatcher + 0x218c + 4 * 67, 0x502b1au);
        put(dispatcher + 0x2194 + 4 * 67, 0x502440u);
        break;
    case 0x2e4820:
        put(sp + 4, source);
        for (Word i = 0; i < 48; i += 4) put(source + i, test.salt * (i + 1));
        break;
    case 0x2e88b0:
        put(sp + 4, test.invalid ? 0xfffffff7u : test.alias ? object : shape_a);
        put(shape_a + 6, std::uint16_t(test.refs));
        put(other + 6, std::uint16_t(test.refs));
        for (Word i = 0; i < 80; i += 4) put(object + i, test.salt + i);
        break;
    case 0x315e10: case 0x325bd0: case 0x325c40:
        put(sp + 4, test.entry == 0x315e10 ? object : (test.mode & 1) ? 0u : replacement);
        put(object + (test.entry == 0x325bd0 ? 12 : 16),
            test.alias ? replacement : (test.mode & 2) ? 0u : old_body);
        for (const auto body : {replacement, old_body, other}) {
            put(body, methods);
            put(body + 6, std::uint16_t(test.refs));
        }
        put(replacement + 0x88, rows);
        put(replacement + 0x8c, test.count);
        put(replacement + 0x90, test.capacity);
        break;
    case 0x2e9610: case 0x30a960: case 0x30a320:
        put(root + 16, test.authored ? authored_code : code);
        put(code, test.offset);
        put(code + 4, test.offset);
        put(code + 8, test.offset);
        put(code + 12, test.scale);
        put(center, test.x);
        put(center + 4, test.y);
        put(center + 8, test.z);
        put(center + 12, test.r);
        put(output, test.authored ? base + 0x2000 : rows);
        put(output + 4, test.count);
        put(output + 8, test.capacity);
        put(query, output);
        put(query + 16, test.axis);
        put(query + 20, test.salt);
        put(query + 24, test.offset);
        put(query + 28, test.radius);
        for (Word i = 0; i < 3; ++i) {
            put(bounds + i * 4, test.axis + i * 4);
            put(bounds + i * 4 + 16, test.offset + i * 4);
        }
        put(bounds + 12, test.radius);
        put(bounds + 28, test.salt);
        put(bounds + 32, test.shift);
        put(bounds + 36, test.threshold);
        if (test.entry == 0x2e9610) {
            put(sp + 4, center);
            put(sp + 8, output);
        } else if (test.entry == 0x30a960) {
            put(sp + 4, code);
            put(sp + 8, center);
            put(sp + 12, output);
        } else {
            put(sp + 4, test.alias ? sp - 44 : bounds);
            put(sp + 8, node);
        }
        program();
        break;
    }
}

void Bank::run(bool use_native) {
    tracing = test.observe == Observe::first_trace;
    second = test.observe == Observe::second_trace;
    const bool plain = test.observe == Observe::plain;
    WorldState *state{};
    services.instruction = [this, &state, plain](Word site) {
        pc = site;
        if (tracing || second || plain) trace.push_back(site);
        if ((site == 0x5068b || site == 0x30a6a0 || site == 0x30a6d0 || site == 0x30a712 || site == 0x30a786)
                && !state->gp[1] && test.trace_after == site + 2)
            tracing = true;
    };
    if (!test.missing) services.timestamp_counter = [this, &state]() -> std::uint64_t {
        const auto next = current++ ? 0x2f5f48u : 0x2f5e85u;
        children.push_back({0, pc, next, Snapshot::capture(*state)});
        if (next == test.stop_child) throw Fault{3};
        if (next == test.trace_after) tracing = true;
        if (next == test.replace_after) install_replacement();
        return 0x2711ac58ull << 32 | (test.salt + current);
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
    case 0x50680: s.gp[2] = output; break;
    case 0x2e4820: s.gp[1] = test.invalid ? 0xfffffffdu : source + test.displacement; break;
    case 0x315e10: s.gp[1] = replacement; break;
    case 0x2e9610: s.gp[1] = root; break;
    case 0x30a960: case 0x30a320: s.gp[1] = query; break;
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
        (use_native ? native::run : original::run)(s, test.entry);
    } catch (Fault e) { failed = e.cause; }
    catch (const std::runtime_error &error) {
        const std::string_view reason(error.what());
        if (reason == "Required original solver x87 stack-fault owner unavailable") failed = 5;
        else if (reason == "Required original mixed MMX/x87 operation owner unavailable") failed = 6;
        else if (reason == "Required original contact RDTSC owner unavailable") failed = 7;
        else if (reason == "Unbound TU1.5 contact dispatch target") failed = 8;
        else if (reason == "Required original solver dispatch target unavailable") failed = 9;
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
    unsigned stamps{}, collisions{}, keys{}, diagnostics{}, subscriptions{}, nested{}, children{}, copies{};
    unsigned queries{}, hits{}, emitted{};
    Word handlers{};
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
    std::fprintf(stderr, "Map support mismatch %s, entry %x, case %u, opcode %x, salt %x, stop %u, "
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
        if (test.authored) {
            const auto count = a.peek(output + 4);
            if (count > 0x800 || a.peek(output) != base + 0x2000)
                mismatch("scene query result storage", a, b);
            ++counts.queries;
            counts.hits += count != 0;
            counts.emitted += count;
        }
        for (const auto &child : a.children) {
            if (test.authored && child.pc != 0x2e9629 && child.pc != 0x30aa28 &&
                child.pc != 0x30a487 && child.pc != 0x30a4c4 && child.pc != 0x30a532)
                mismatch("unexpected scene service", a, b);
            if (test.observe == Observe::live && !test.trace_after && !test.replace_after)
                reached.try_emplace(child.next, test);
            ++counts.children;
            counts.collisions += child.pc == 0x2f5f19;
            counts.stamps += child.target == 0;
        }
        counts.nested += a.nested;
        if (test.entry == 0x30a320 && test.opcode < std::size(selector) && !test.branch)
            counts.handlers |= 1u << selector[test.opcode];
        for (const auto &event : a.writes) {
            counts.keys += event.instruction == 0x30a859;
            counts.diagnostics += event.instruction == 0x30a7cc;
            counts.subscriptions += event.instruction == 0x315e3d;
            counts.copies += event.instruction == 0x30a6a0 || event.instruction == 0x30a6d0 ||
                             event.instruction == 0x30a712 || event.instruction == 0x30a786;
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
    exercise({.entry = 0x50680, .scale = 0x37800000, .skew = 3, .overwrite = true, .alias = true});
    exercise({.entry = 0x50680, .scale = 0x7f800123, .skew = 5, .reverse = true});
    check({.entry = 0x50680, .depth = 8}, 5);
    for (Word mode = 1; mode < 15; ++mode)
        exercise({.entry = 0xc5b00, .mode = mode, .skew = mode, .overwrite = true,
                  .clobber = true, .alias = (mode & 1) != 0}, mode == 1 || mode == 2);
    exercise({.entry = 0xc5b00, .mode = 2, .x = 0x7f800123});
    exercise({.entry = 0xc5b00, .count = 0, .mode = 1});
    for (Word mode = 0; mode < 8; ++mode) {
        exercise({.entry = 0x1806f0, .mode = mode, .overwrite = true});
        exercise({.entry = 0x1f7330, .refs = 0, .mode = mode, .skew = mode, .overwrite = true, .clobber = true});
    }
    check({.entry = 0x1f7330, .mode = 1, .invalid = true}, 2);
    check({.entry = 0x1f7330, .invalid = true}, 2);
    exercise({.entry = 0x2f75f0, .skew = 9, .overwrite = true, .clobber = true, .alias = true});
    check({.entry = 0x1806f0, .mode = 0, .stop_child = 0x180740}, 3);
    check({.entry = 0x1806f0, .mode = 2, .stop_child = 0x18077f}, 3);
    check({.entry = 0x1806f0, .mode = 6, .stop_child = 0x180760}, 3);
    for (Word displacement : {0u, 1u, 4u, Word(-4), 12u, 20u})
        exercise({.entry = 0x2e4820, .displacement = displacement, .overwrite = true});
    check({.entry = 0x2e4820, .invalid = true}, 2);
    exercise({.entry = 0x2e88b0, .refs = 65535, .skew = 11, .overwrite = true});
    exercise({.entry = 0x2e88b0, .alias = true});
    check({.entry = 0x2e88b0, .invalid = true}, 2);
    exercise({.entry = 0x2f5e60, .count = 0, .stamps = 0});
    exercise({.entry = 0x2f5e60, .mask = 0, .stamps = 1});
    exercise({.entry = 0x2f6390, .mask = 7, .skew = 9, .overwrite = true, .clobber = true});
    exercise({.entry = 0x2f2930, .overwrite = true, .clobber = true});
    check({.entry = 0x2f5e60, .missing = true}, 7);
    for (Word entry : {0x315e10, 0x325bd0, 0x325c40}) {
        exercise({.entry = entry, .capacity = 0x80000003, .overwrite = true, .clobber = true});
        exercise({.entry = entry, .refs = 0xffff, .capacity = 3});
        exercise({.entry = entry, .refs = 0, .alias = true});
        exercise({.entry = entry, .mode = 4});
        for (Word mode : {1, 2, 3}) exercise({.entry = entry, .mode = mode});
    }
    for (Word op = 0; op <= 0x6b; ++op)
        exercise({.entry = 0x30a320, .capacity = 3, .opcode = op, .overwrite = true, .clobber = true});
    for (Word op : {9, 10, 11, 0x60, 0x66, 0x6b}) {
        exercise({.entry = 0x30a320, .opcode = op, .repeat = true});
        exercise({.entry = 0x30a320, .opcode = op, .reverse = true});
        exercise({.entry = 0x30a320, .opcode = op, .alias = true});
    }
    for (Word op : {0x10, 0x13, 0x19, 0x20, 0x23, 0x26, 0x29}) {
        exercise({.entry = 0x30a320, .opcode = op, .axis = 0xffff0000, .radius = 0});
        exercise({.entry = 0x30a320, .opcode = op, .axis = 0x0007ffff, .radius = 0});
    }
    exercise({.entry = 0x30a320, .opcode = 0xff});
    check({.entry = 0x30a320, .opcode = 0x6c, .invalid = true}, 2);
    check({.entry = 0x30a320, .branch = 0xabcdef}, 8);
    check({.entry = 0x30a320, .branch = 0x1d4a9}, 9);
    for (Word entry : {0x30a960, 0x2e9610}) {
        exercise({.entry = entry, .opcode = 0x13, .scale = 0x47800000, .r = 0x45f00000, .skew = 5});
        exercise({.entry = entry, .opcode = 0x66, .offset = 0x7f800000, .scale = 0x7f80800f, .repeat = true});
        check({.entry = entry, .depth = 8}, 5);
    }
}

void callbacks() {
    auto activate = [](Word next) {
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
    };
    for (const auto &route : routes) activate(route.next);
    for (Word next : {0x2f5e85, 0x2f5f48}) activate(next);
    // The clear precedes the very first direct load. Check the complete
    // ordered access log there and the nested caller with direct views.
    check({.entry = 0x50680, .views = Views::none, .trace_after = 0x5068d});
    check({.entry = 0xc5b00, .trace_after = 0x5068d});
    for (const auto &[op, next] : std::array<std::pair<Word, Word>, 4>{
            {{9, 0x30a6a2}, {10, 0x30a6d2}, {11, 0x30a714}, {0x60, 0x30a788}}})
        check({.entry = 0x30a320, .opcode = op, .trace_after = next});
}

void zanzibar() {
    // Query the original, unmodified BSP program from each authored start.
    // The two radii are test inputs. Compare every recursive call, store
    // and resulting primitive key with the original in both memory modes.
    auto *stream = std::fopen("zanzibar.bin", "rb");
    if (!stream || std::fread(scene.data(), 1, scene.size(), stream) != scene.size())
        throw std::logic_error("missing Zanzibar program");
    std::fclose(stream);
    for (const auto &[x, y, z] : starts)
        for (const auto radius : {0x3e000000u, 0x3f800000u})
            for (auto view : {Views::all, Views::none})
                check({.entry = 0x2e9610, .count = 0, .capacity = 0x80000800u,
                       .x = x, .y = y, .z = z, .r = radius, .views = view, .authored = true});
}

void randomized(unsigned cases) {
    std::mt19937 source{0x312e9610};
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
        test.count = random() & 7;
        test.mask = random();
        test.refs = random() & 1 ? random() & 3 : random();
        test.mode = random() & 7;
        test.capacity = (random() & 1 ? test.count : random() & 15) | (random() & 0x80000000u);
        test.stamps = random() % 3;
        test.displacement = (random() % 97) - 48;
        test.opcode = (random() & 7) ? random() % std::size(selector) : random() & 255;
        test.axis = (random() & 1) ? random() : random() & 255;
        test.radius = (random() & 1) ? random() : random() & 255;
        test.offset = value();
        test.scale = value();
        test.shift = random();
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
    zanzibar();
    randomized(std::stoul(argv[1]));
    if (counts.queries != 4 * std::size(starts) || !counts.hits || !counts.emitted ||
        !counts.stamps || !counts.collisions || !counts.keys || !counts.diagnostics || !counts.subscriptions ||
        !counts.copies || counts.handlers != ~0u || !counts.nested || counts.activated != 2 * std::size(routes) + 10 ||
        counts.stops != std::size(routes) + 2 + 3 || !counts.rejected || (!reference && !counts.views)) return 3;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"stamps\":%u,\"collisions\":%u,\"keys\":%u,"
                "\"diagnostics\":%u,\"subscriptions\":%u,\"copies\":%u,\"handlers\":%d,"
                "\"scene_queries\":%u,\"scene_hits\":%u,\"scene_keys\":%u,"
                "\"nested\":%u,\"children\":%u,\"returns\":%zu}\n",
                counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
                counts.observed, counts.stamps, counts.collisions, counts.keys, counts.diagnostics,
                counts.subscriptions, counts.copies, std::popcount(counts.handlers),
                counts.queries, counts.hits, counts.emitted, counts.nested, counts.children, std::size(routes));
}
