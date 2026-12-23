// Built by tools/validate_native_render_tables.py with the authenticated
// TU1.5 routines and Zanzibar's original material, plane and part records.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "rendering/effects/native_tu15_lens_frame_texture.hpp"
#include "rendering/shadows/native_tu15_shadow_frame_table.hpp"
#include "halo2/native_tu15_command_part_prepare.hpp"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <random>
#include <string_view>

namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;
using Snapshot = native_object_tick_detail::Registers<WorldState>;
constexpr Word base = 0x64000000, bitmap = base + 0x1000, device = base + 0x1200, output = base + 0x2000;
constexpr Word bsp = base + 0x2300, planes = base + 0x2500, stack = base + 0x2d00, table = base + 0x3000;
constexpr Word materials = base + 0x16000, instances = base + 0x17000, clusters = base + 0x19000;
constexpr Word definitions = base + 0x1c000, sections = base + 0x1d000, parts = base + 0x1e000;
constexpr Word visibility = base + 0x25000, unit = 0x4c6958, commands = 0x40ef08, none = ~0u;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, multi, short_read, stack, literal, bitmap, direct };
struct Case {
    Word entry = 0x1301e0, flags{}, format = 10, width = 128, height = 64, depth = 1;
    Word type = 1, mips = 3, level{}, mode{}, plane_count = 3, capacity = 5, buckets = 7, stride = 16;
    Word salt = 0x357a915b, csr = 0x1f80, one = 0x3f800000, two = 0x40000000;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool full{}, alias{}, rebind{}, backward{}, no_table{}, rewrite{};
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
    std::vector<std::byte> data;
    std::unique_ptr<SourceDirectPageIndex> direct;
    mutable std::vector<Access> accesses;
    std::vector<SourcePhysicsContactRecordStore> writes;
    std::vector<Snapshot> observed;
    std::vector<Child> children;
    std::vector<Word> trace;
    SourcePhysicsWorldRuntimeServices services;
    bool tracing{}, second{};
    Word pc{}, failed{};
    mutable unsigned views{};
    Snapshot final{};

    Word position(Word address, std::size_t size) const {
        const auto end = address + std::uint64_t(size);
        if (address >= base && end <= base + data.size()) return address - base;
        if (address >= 0x45c488 && end <= 0x45c548) return 0x100 + address - 0x45c488;
        if (address >= 0x45f290 && end <= 0x45f2c0) return 0x200 + address - 0x45f290;
        if (address >= unit && end <= unit + 32) return 0x400 + address - unit;
        if (address >= commands && end <= commands + 0x300) return 0x500 + address - commands;
        if (size == 2 && address == 0x474c24) return 0x44;
        if (size != 4) return none;
        switch (address) {
        case 0x46a0d0: return 0x20;
        case 0x46a11c: return 0x24;
        case 0x4ecc18: return 0x28;
        case 0x52dfd0: return 0x2c;
        case 0x4f9b50: return 0x30;
        default: return none;
        }
    }
    Word access(Word address, std::size_t size, bool write) const {
        if (!test.full) accesses.push_back({pc, address, Word(size), write});
        const auto offset = position(address, size);
        if (test.fail_access && accesses.size() == test.fail_access) throw Fault{1};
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
        if (test.rewrite && pc == 0x4000fc)
            put(commands + (test.mode ? 0x80 : 0) + 4, test.salt);
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if (test.views == Views::none || test.views == Views::direct || (test.views == Views::multi && n > 4) ||
            (test.views == Views::stack && a >= stack - 128) || (test.views == Views::literal && a < base) ||
            (test.views == Views::bitmap && a >= bitmap && a < bitmap + 0x80)) return {};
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
    explicit Bank(const Case &input);
    void install_replacement() {
        services.instruction = [this](Word site) { trace.push_back(pc = site); };
    }
    void run(bool native, Word entry);
};

void call(WorldState &s, Word target, Word site, bool tail, void (*function)(WorldState &)) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto next = bank.peek(s.gp[4]);
    bank.children.push_back({target, site, next, Snapshot::capture(s)});
    const auto &test = bank.test;
    if (site == test.stop_child) throw Fault{3};
    function(s);
    if (test.rebind && !tail) {
        if (site == 0x1e1f7) {
            bank.put(0x52dfd0, table + 0x800u);
            bank.put(table + 0x838, 0u);
        } else {
            bank.put(bitmap + 4, test.salt);
            bank.put(bitmap + 12, 0x20000bu);
        }
    }
    if (next == test.trace_after) bank.tracing = true;
    if (next == test.replace_after) bank.install_replacement();
}

#include "render_tables_fixture.inc"

Bank::Bank(const Case &input) : test(input), data(test.full ? 0x27000 : 0x4000, std::byte{0xa5}) {
    if (test.views == Views::direct) {
        direct = std::make_unique<SourceDirectPageIndex>();
        auto &block = direct->blocks[base >> 22];
        block = std::make_unique<SourceDirectPageIndex::Block>();
        for (unsigned i = 1; i < data.size() / 4096; ++i)
            (*block)[i] = {data.data() + i * 4096, true};
        direct_pages_ = direct.get();
    }
    put(0x46a0d0, test.one);
    put(0x46a11c, test.two);
    put(0x4ecc18, bsp);
    put(0x52dfd0, test.no_table ? 0u : table);
    put(0x4f9b50, visibility);
    put(0x474c24, std::uint16_t(0));
    std::memcpy(data.data() + 0x100, formats, sizeof formats);
    std::memcpy(data.data() + 0x200, widths, sizeof widths);
    for (unsigned i = 0; i < 4; ++i)
        for (unsigned j = 0; j < 6; ++j) put(commands + i * 128 + j * 4, (test.salt + i) ^ (j << 16));
    put(device + 0x784, test.mode);
    put(bitmap + 4, std::uint16_t(test.width));
    put(bitmap + 6, std::uint16_t(test.height));
    put(bitmap + 8, std::uint8_t(test.depth));
    put(bitmap + 0xa, std::uint16_t(test.type));
    put(bitmap + 0xc, std::uint16_t(test.format));
    put(bitmap + 0xe, std::uint16_t(test.flags));
    put(bitmap + 0x14, std::uint16_t(test.mips));
    for (unsigned i = 0; i < 3; ++i) put(bitmap + 0x40 + 4 * i, test.salt ^ (i << 18));
    put(stack, 0x1e123u);
    put(stack + 4, test.entry == 0x1e8a0 ? planes : test.level);
    put(stack + 8, test.alias ? bitmap : output);
    put(bsp + 0x158, test.plane_count);
    put(bsp + 0x15c, planes);
    put(table + 0x20, test.buckets);
    put(table + 0x24, test.capacity);
    put(table + 0x28, test.stride);
    put(table + 0x2c, 0x1e8a0u);
    put(table + 0x30, 0x1e8d0u);
    if (test.full) return;
    for (Word i = 0; i < 10; ++i) {
        const auto row = planes + i * 20;
        put(row, test.salt ^ (i << 16));
        for (Word j = 1; j < 5; ++j) put(row + 4 * j, (test.salt + j) ^ (i << 20));
    }
    Word head{};
    for (Word i = 0; i < test.buckets; ++i) put(table + 0x3c + 4 * i, 0u);
    for (Word i = 0; i < test.capacity; ++i) {
        const auto next = table + 0x3c + 4 * test.buckets + (test.stride + 12) * i;
        put(next + 8, head);
        head = next;
    }
    put(table + 0x38, head);
}

void Bank::run(bool use_native, Word entry) {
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
    s.gp = {bitmap, test.level, device, test.salt, stack, bitmap, bitmap, ~test.salt};
    if (entry == 0x4000d0) s.gp[0] = test.alias ? commands + (test.mode ? 128 : 0) : output;
    if (entry == 0x140cf0) s.gp[2] = table;
    s.fs_base = 0x71fef010;
    s.other_flags = test.backward ? 0x402 : 2;
    s.flags.load(test.salt);
    s.fp = {};
    if (test.observe == Observe::mmx) s.begin_mmx();
    else s.fp.push(1.25L);
    std::memset(s.xmm, int(test.salt & 255), sizeof s.xmm);
    _mm_setcsr(test.csr);
    try {
        if (entry == 0x140cf0) reset::run_140cf0(s);
        else (use_native ? native::run : original::run)(s, entry);
    } catch (Fault e) { failed = e.cause; }
    catch (const std::runtime_error &e) {
        if (std::string_view(e.what()) != "Required original world integer division-fault owner unavailable") throw;
        failed = 5;
    }
    final = Snapshot::capture(s);
    if (s.active_mmx.has_value() != (test.observe == Observe::mmx))
        throw std::logic_error("MMX state changed");
    _mm_setcsr(0x1f80);
}

struct Counts {
    unsigned total{}, faults{}, stops{}, rejected{}, views{}, activated{}, observed{}, commands{}, tiled{}, linear{};
    unsigned cold_parts{}, warm_parts{}, hidden{}, hits{}, accepted{};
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
    std::fprintf(stderr, "render table mismatch %s, entry %x, case %u, flags %x, salt %x, stop %u, "
        "cursor %x/%x, faults %u/%u\n", reason, a.test.entry, counts.total, a.test.flags, a.test.salt,
        a.test.fail_access, a.pc, b.pc, a.failed, b.failed);
    diff(a.final, b.final);
    std::exit(1);
}
void compare(const Bank &a, const Bank &b) {
    const auto &test = a.test;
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
}

struct Size { unsigned accesses, stores; };
Size check(const Case &test, Word expected = 0) {
    Bank a{test}, b{test};
    a.run(false, test.entry);
    b.run(true, test.entry);
    ++counts.total;
    compare(a, b);
    if (a.failed != expected) mismatch("fixture outcome", a, b);
    if (!reference && !expected && test.observe == Observe::live && test.views == Views::all &&
        !test.no_table && test.entry != 0x22690 && test.plane_count == 3 && !b.views)
        mismatch("ordinary views not reached", a, b);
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
        if (test.entry == 0x1301e0) {
            if (test.flags & 16) ++counts.linear;
            else ++counts.tiled;
            if (!test.alias && a.peek(output + 4) != ((test.salt ^ (test.level << 18)) & 0x0fffffffu))
                mismatch("texture address", a, b);
        }
        if (test.entry == 0x4000d0) {
            ++counts.commands;
            if (!test.alias)
                for (Word i = 0; i < 3; ++i)
                    if (a.peek(output + i * 28) != 0x181b68u + i * 64) mismatch("command method", a, b);
        }
    }
    return {unsigned(a.accesses.size()), unsigned(a.writes.size())};
}

// Test what 45CD0 sees. Populate the original table from the real records
// once after the constructor's pool reset and again after the frame's reset.
// The input stream contains no expected lookup results or command packets.
struct Zanzibar {
    std::array<Word, 74> part_counts{};
    void load(Bank &bank) {
        std::ifstream source("zanzibar.bin", std::ios::binary);
        source.exceptions(std::ios::failbit | std::ios::badbit);
        const auto count = [&] {
            Word value;
            source.read(reinterpret_cast<char *>(&value), 4);
            return value;
        };
        const auto copy = [&](Word address, Word n) {
            const auto offset = bank.position(address, n);
            if (offset == none) throw std::logic_error("bad Zanzibar record");
            source.read(reinterpret_cast<char *>(bank.data.data() + offset), n);
        };
        const auto rows = [&](Word at, Word n, Word step) {
            if (count() != n) throw std::logic_error("bad Zanzibar row count");
            copy(at, n * step);
        };
        rows(planes, 34, 20);
        rows(materials, 93, 32);
        rows(instances, 62, 88);
        bank.put(bsp + 0xa8, materials);
        bank.put(bsp + 0x144, instances);
        bank.put(bsp + 0xa0, clusters);
        bank.put(bsp + 0x13c, definitions);
        Word cursor = parts;
        for (Word i = 0; i < 74; ++i) {
            if ((i == 0 && count() != 55) || (i == 55 && count() != 19))
                throw std::logic_error("bad Zanzibar section count");
            const auto row = i < 55 ? clusters + i * 176 : definitions + (i - 55) * 200;
            const auto section = sections + i * 8;
            bank.put(row + 0x50, section);
            bank.put(section + 4, cursor);
            part_counts[i] = count();
            const auto n = part_counts[i] * 72;
            copy(cursor, n);
            cursor += n;
        }
        if (cursor != parts + 283 * 72) throw std::logic_error("bad Zanzibar part count");
    }

    using Packets = std::vector<std::array<std::byte, 44>>;
    Packets prepare(Bank &a, Bank &b, bool warm) {
        Packets result;
        const auto put = [&](Word address, Word value) { a.put(address, value); b.put(address, value); };
        put(unit + 4, none);
        std::array<std::byte, 44> initial;
        initial.fill(std::byte{0x6c});
        NativeTu15PhysicsFrameFp afp{}, bfp{};
        unsigned accepted{}, hidden{}, hits{}, total{};
        for (bool visible : {true, false}) {
            for (auto *bank : {&a, &b})
                std::memset(bank->data.data() + (visibility - base), visible ? 255 : 0, 1024);
            for (Word i = 0; i < 55 + 62; ++i) {
                const bool instance = i >= 55;
                const Word inst = instance ? instances + (i - 55) * 88 : 0;
                const Word index = instance ? a.peek(inst + 0x34) & 0xffff : i;
                const Word section = instance ? 55 + index : i;
                put(unit, instance ? 0x1000 : 0);
                put(unit + 12, instance ? (i - 55) << 18 : (i << 9) | (2047u << 18));
                for (Word part = 0; part < part_counts.at(section); ++part) {
                    const auto p = a.peek(sections + section * 8 + 4) + 72 * part;
                    const auto material = materials + (a.peek(p + 4) & 0xffff) * 32;
                    const bool expected = visible || (a.peek(material + 0x1c) & 255) == 255;
                    const auto original = native_tu15_command_part_prepare_45cd0(a, 0, part, 0, initial, afp);
                    const auto native = native_tu15_command_part_prepare_45cd0(b, 0, part, 0, initial, bfp);
                    const auto same = [](const auto &x, const auto &y) {
                        return x.instruction == y.instruction && x.offset == y.offset &&
                               x.bytes == y.bytes && x.value == y.value;
                    };
                    const auto as = original.stores(), bs = native.stores();
                    if (original.accepted != native.accepted || original.bytes != native.bytes ||
                        !std::equal(as.begin(), as.end(), bs.begin(), bs.end(), same) ||
                        afp.control_word != bfp.control_word || afp.status != bfp.status || afp.mxcsr != bfp.mxcsr)
                        mismatch("45CD0 visible geometry packet", a, b);
                    result.push_back(native.bytes);
                    if (native.accepted != expected) mismatch("Zanzibar material acceptance", a, b);
                    if (visible) ++total;
                    if (!expected) { ++hidden; continue; }
                    ++accepted;
                    const auto origin = instance ? inst + 0x3c : p + 0x10;
                    if (std::memcmp(native.bytes.data() + 4, a.data.data() + (origin - base), 12))
                        mismatch("Zanzibar part origin", a, b);
                    const auto key = index | ((part * 2 + Word(instance)) << 16);
                    Word found{};
                    for (Word j = 0; j < 34; ++j)
                        if (a.peek(planes + j * 20) == key) found = planes + j * 20 + 4;
                    if (native.bytes[0x14] != std::byte(found != 0)) mismatch("Zanzibar plane presence", a, b);
                    if (found) {
                        // All authored planes in this exact map belong to clusters.
                        if (instance || std::memcmp(native.bytes.data() + 0x18, a.data.data() + (found - base), 16))
                            mismatch("Zanzibar plane equation", a, b);
                        if (visible) ++hits;
                    }
                }
            }
        }
        if (hits != 34 || !hidden || accepted + hidden != 2 * total)
            mismatch("Zanzibar geometry coverage", a, b);
        if (warm) counts.warm_parts = total;
        else counts.cold_parts = total;
        counts.hits += hits;
        counts.accepted += accepted;
        counts.hidden += hidden;
        return result;
    }
    void compare_frames() {
        Case test{.entry = 0x1e1a0, .plane_count = 34, .capacity = 2048, .buckets = 4096,
                  .observe = Observe::silent, .full = true};
        Bank a(test), b(test);
        load(a);
        load(b);
        Packets cold;
        for (bool warm : {false, true}) {
            for (auto *bank : {&a, &b}) {
                bank->children.clear();
                bank->run(bank == &b, warm ? 0x22690 : 0x140cf0);
                bank->run(bank == &b, 0x1e1a0);
                if (bank->failed || bank->children.size() != 34 + unsigned(warm))
                    mismatch("Zanzibar population", a, b);
            }
            auto packets = prepare(a, b, warm);
            if (!warm) cold = std::move(packets);
            else if (packets != cold) mismatch("Zanzibar cold/warm geometry", a, b);
            compare(a, b);
        }
        if (!reference && !b.views) mismatch("cold table never admitted", a, b);
    }
};

void exercise(Case input) {
    for (auto views : {Views::all, Views::none, Views::short_read, Views::multi, Views::direct,
                      Views::literal, Views::stack, Views::bitmap}) {
        input.views = views;
        check(input);
    }
    input.views = Views::all;
    for (auto observe : {Observe::plain, Observe::first_trace, Observe::second_trace, Observe::arbitrary_store,
                         Observe::silent, Observe::stale, Observe::other_image, Observe::mmx}) {
        input.observe = observe;
        check(input);
    }
    input.observe = Observe::live;
    input.views = Views::none;
    auto size = check(input);
    for (Word i = 1; i <= size.accesses; ++i) {
        input.fail_access = i;
        check(input, 1);
    }
    input.fail_access = 0;
    input.views = Views::all;
    for (Word i = 1; i <= size.stores; ++i) {
        input.reject_store = i;
        check(input, 4);
    }
}

void directed() {
    exercise({.entry = 0x1301e0});
    exercise({.entry = 0x1301e0, .flags = 0x20, .format = 11});
    exercise({.entry = 0x1301e0, .flags = 0x32});
    exercise({.entry = 0x139080, .flags = 2, .width = 123});
    exercise({.entry = 0x4000d0});
    exercise({.entry = 0x1e8a0});
    exercise({.entry = 0x1e1a0});
    exercise({.entry = 0x1e1a0, .stride = 19});
    exercise({.entry = 0x1e1a0, .plane_count = 1, .stride = 15, .backward = true});
    exercise({.entry = 0x22690});
    exercise({.entry = 0x22690, .no_table = true});
    for (auto input : {Case{.entry = 0x1301e0}, Case{.entry = 0x1301e0, .flags = 0x32}, Case{.entry = 0x1e1a0}}) {
        const Word next = input.entry == 0x1e1a0 ? 0x1e1fa : input.flags ? 0x130238 : 0x1302c5;
        for (bool rebind : {false, true}) {
            input.rebind = rebind;
            check(input);
            input.trace_after = next;
            check(input);
            input.trace_after = 0;
            input.replace_after = next;
            check(input);
            input.replace_after = 0;
            input.stop_child = next - (input.entry == 0x1e1a0 ? 3 : 5);
            check(input, 3);
            input.stop_child = 0;
        }
    }
    check({.entry = 0x22690, .stop_child = 0x2269a}, 3);
    check({.entry = 0x1e1a0, .buckets = 0}, 5);
    for (auto n : {0u, 0xffffffffu, 0x80000000u})
        check({.entry = 0x1e1a0, .plane_count = n});
    for (auto entry : {0x1301e0u, 0x139080u}) {
        for (auto flags : {0u, 0x32u}) check({.entry = entry, .flags = flags, .format = 0x6000}, 2);
    }
    check({.entry = 0x139080, .format = none});
    check({.entry = 0x1e1a0, .no_table = true});
    check({.entry = 0x1e1a0, .capacity = 0});
    check({.entry = 0x1e1a0, .capacity = 2, .buckets = 1});
    for (auto input : {Case{.entry = 0x4000d0}, Case{.entry = 0x4000d0, .mode = 1}}) {
        input.alias = true;
        check(input);
        input.rewrite = true;
        check(input);
    }
    for (auto level : {0u, 1u, 2u})
        for (auto scalar : {0u, 0x7f800001u, 0x7fc00123u, 0x7f800000u, 0x00000001u, 0x7f7fffffu, 0x80000000u})
            check({.entry = 0x1301e0, .level = level, .one = scalar, .two = scalar});
}

void randomized(unsigned cases) {
    std::mt19937 source{0x303841u};
    const auto random = [&] { return Word(source()); };
    constexpr Word entries[]{0x1301e0, 0x1301e0, 0x1301e0, 0x139080, 0x1e8a0, 0x1e1a0, 0x4000d0, 0x22690};
    for (unsigned i = 0; i < cases; ++i) {
        Case c{};
        c.entry = entries[random() % std::size(entries)];
        c.flags = random();
        c.format = random() % 24;
        c.width = i & 1 ? random() : 1u << (random() % 16);
        c.height = i & 1 ? random() : 1u << (random() % 16);
        c.depth = i & 1 ? random() : 1u << (random() % 8);
        c.type = random() % 5;
        c.mips = random();
        c.level = c.entry == 0x139080 ? random() : random() % 3;
        c.mode = random() & 1;
        c.plane_count = random() % 10;
        c.capacity = random() % 8;
        c.buckets = 1 + random() % 11;
        c.stride = random() % 22;
        c.salt = random();
        c.csr = 0x1f80 | (random() & 0xe07f);
        c.views = Views(random() % 7);
        c.alias = (random() & 15) == 0;
        c.no_table = (random() & 31) == 0;
        c.rewrite = random() & 1;
        c.rebind = (random() & 15) == 0;
        if ((random() & 15) == 0) { c.one = random(); c.two = random(); }
        // A linear destination alias overwrites its own format with the
        // emitted format word before the pitch helper reads it again.
        const bool invalid_alias = c.entry == 0x1301e0 && c.alias && (c.flags & 16);
        check(c, invalid_alias ? 2 : 0);
    }
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    reference = std::string_view(argv[2]) == "reference";
    Zanzibar{}.compare_frames();
    directed();
    randomized(std::stoul(argv[1]));
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"commands\":%u,\"tiled\":%u,\"linear\":%u,"
                "\"cold_parts\":%u,\"warm_parts\":%u,\"accepted\":%u,\"masked_rejections\":%u,"
                "\"plane_hits\":%u}\n", counts.total, counts.faults, counts.stops, counts.rejected,
                counts.views, counts.activated, counts.observed, counts.commands, counts.tiled, counts.linear,
                counts.cold_parts, counts.warm_parts, counts.accepted, counts.hidden, counts.hits);
}
