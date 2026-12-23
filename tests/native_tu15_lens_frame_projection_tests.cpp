// tools/validate_native_lens_frame_projection.py supplies the authenticated
// original functions, the actual specialization output and the draw view.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "rendering/effects/native_tu15_lens_frame_projection.hpp"
#include "rendering/effects/native_tu15_lens_frame_projection_views.hpp"
#include <array>
#include <cstdio>
#include <cstring>
#include <random>
#include <string_view>

namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;
using Triple = std::array<Word, 3>;
using Snapshot = native_object_tick_detail::Registers<WorldState>;
constexpr Word base = 0x64000000, stack = base + 0x3900, direction = base + 0x100;
constexpr Word position = base + 0x200, flare = base + 0x300, outputs = base + 0x400;
constexpr Word table = base + 0x600, tag = base + 0x700, defaults = base + 0xa00;
constexpr Word bitmap = base + 0xb00, global_color = base + 0xc00, handle = 0x127a0002;
constexpr Word one = 0x3f800000, half = 0x3f000000, quarter = 0x3e800000;
constexpr Word service_sites[]{0x38846e, 0x21f590, 0x33b595};
constexpr Word jump[]{0x2f5ba, 0x2f2cc, 0x2f3e2, 0x2f3fe, 0x2f50a};
enum class Observe { live, plain, trace, observer, silent, stale, mmx };
struct Case {
    Word entry, stage = 1, options{}, mode = 1, tag = handle, sequence{}, type{};
    Word current = 73, expiry = 74, texture = 0xcafe6020, lookup{}, request = 0xabcd9812;
    Word pointer_mask = 127, packed = 0x7f18d312, alpha = half;
    Triple d{quarter, half, one}, point{one, one, quarter}, origin{}, forward{one, 0, 0};
    Triple axis{0, 0, one}, other{0, one, 0};
    Word salt = 0x91d5, csr = 0x1f80;
    std::uint16_t control = 0x27f;
    Observe observe = Observe::live;
    unsigned fail{}, reject{}, stop_after{}, trace_after{}, replace_after{}, depth = 1;
    bool disable_views{}, missing_default{}, no_bitmap{}, no_sequence{}, alias{}, global{}, bad_jump{};
};
struct Fault { Word kind; };
struct Event {
    Word pc, address, size;
    bool write;
    bool operator==(const Event &) const = default;
};
struct Child {
    Word target, site, next;
    Snapshot entry;
    bool operator==(const Child &o) const {
        return target == o.target && site == o.site && next == o.next && entry.same(o.entry);
    }
};

struct Bank final : SourcePhysicsContactMemory {
    const Case &test;
    std::array<std::byte, 0x10000> data;
    mutable std::vector<Event> accesses, graphics;
    std::vector<SourcePhysicsContactRecordStore> writes;
    std::vector<Snapshot> at_store;
    std::vector<Child> children;
    mutable unsigned views{};
    Word cursor{}, failed{};
    bool tracing{};
    std::vector<Word> trace;
    SourcePhysicsWorldRuntimeServices services;
    Snapshot final{};
    std::string exception;
    std::uint16_t hardware{};

    static Word index(Word address, std::size_t size) {
        if (address >= base && std::uint64_t(address) + size <= base + 0x4000) return address - base;
        constexpr Word pages[]{0x2f000, 0x40e000, 0x40f000, 0x411000, 0x46a000, 0x474000,
                              0x492000, 0x4c6000, 0x4f0000, 0x4f2000, 0x52d000, 0x56e000};
        for (unsigned i = 0; i < std::size(pages); ++i) {
            const auto offset = address - pages[i];
            if (offset < 4096 && offset + size <= 4096) return 0x4000 + 4096 * i + offset;
        }
        return ~0u;
    }
    Word access(Word address, std::size_t size, bool write) const {
        accesses.push_back({cursor, address, Word(size), write});
        if (address >= 0x4c65c0 && address < 0x4c66f4) graphics.push_back(accesses.back());
        if (accesses.size() == test.fail) throw Fault{1};
        const auto offset = index(address, size);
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
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t size) const noexcept override {
        if (test.disable_views || !native_lens_frame_projection::ordinary_draw_range(a, size, {}, nullptr))
            return {};
        const auto offset = index(a, size);
        if (offset == ~0u) return {};
        ++views;
        return std::span(data).subspan(offset, size);
    }
    template<class T> void put(Word address, T value) {
        const auto i = index(address, sizeof value);
        if (i == ~0u) throw std::logic_error("invalid test address");
        std::memcpy(data.data() + i, &value, sizeof value);
    }
    Word peek(Word address) const {
        const auto i = index(address, 4);
        if (i == ~0u) throw std::logic_error("invalid test stack");
        Word value;
        std::memcpy(&value, data.data() + i, 4);
        return value;
    }
    explicit Bank(const Case &c) : test(c) {
        data.fill(std::byte{0xa5});
        put(stack, 0xefcd9870u);
        put(0x46a0d0, one);
        put(0x46a148, 0x437f0000u);
        put(0x46a0c4, 0x3b808081u);
        put(0x46a268, 0x3c008081u);
        put(0x46a4b8, 0x3ea2f983u);
        put(0x4c65c0, c.origin);
        put(0x4c65cc, c.forward);
        put(0x4c666c, c.axis);
        put(0x4c6684, c.other);
        put(direction, c.d);
        put(position, c.point);
        put(0x411570, c.salt);
        put(0x4f2d58, c.current);
        put(0x4f0414, table);
        put(table + 2 * 16 + 8, tag);
        put(tag + 0x44, c.no_sequence ? 0u : 2u);
        put(tag + 0x48, bitmap);
        put(tag + 0x28, c.global ? 0x40u : 0u);
        put(0x4922a0, defaults);
        put(defaults + 0x34, c.missing_default ? ~0u : handle);
        put(defaults + 0x64, c.missing_default ? ~0u : handle);
        put(0x474c2c, global_color);
        put(global_color + 4, c.d);
        for (unsigned i = 0; i < 2; ++i) {
            const Word b = bitmap + i * 0x74;
            put(b + 4, 0x7ffa8003u + i);
            put(b + 10, std::uint16_t(c.type));
            put(b + 0x50, c.texture);
            put(b + 0x70, c.expiry);
        }
        put(flare, handle);
        put(flare + 4, c.point);
        put(flare + 16, c.salt);
        put(flare + 20, c.packed);
        for (unsigned i = 0; i != 5; ++i) put(0x2f5c8 + i * 4, c.bad_jump ? 0x22aabbccu : jump[i]);
    }
    void install_replacement() {
        services.instruction = [this](Word site) { trace.push_back(cursor = site); };
    }
    void after(Word next) {
        if (next == test.trace_after) tracing = true;
        if (next == test.replace_after) install_replacement();
    }
    void run(bool native);
};

template<class ChildFunction> void invoke(WorldState &s, Word target, ChildFunction child) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto next = bank.peek(s.gp[4]);
    bank.children.push_back({target, next - 5, next, Snapshot::capture(s)});
    if (next == bank.test.stop_after) throw Fault{3};
    child(s);
    bank.after(next);
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail || (target != 0x12f800 && target != 0x12f910)) throw std::logic_error("wrong resource service");
    invoke(s, target, [&](WorldState &v) { v.required(site, target, false); });
}

#include "lens_projection_fixture.inc"

void Bank::run(bool use_native) {
    const auto &c = test;
    const WorldState *live = nullptr;
    SourcePhysicsContactRecordObserver observer = [this, &live](const SourcePhysicsContactRecordStore &event) {
        writes.push_back(event);
        at_store.push_back(Snapshot::capture(*live));
        if (writes.size() == test.reject) throw Fault{4};
    };
    tracing = c.observe == Observe::trace;
    services.instruction = [this](Word site) {
        cursor = site;
        if (tracing || test.observe == Observe::plain) trace.push_back(site);
    };
    if (c.observe != Observe::plain)
        services.instruction_cursor = {&cursor, &tracing, nullptr, service_sites, std::this_thread::get_id(),
            &services.instruction.target_type(), true, c.observe != Observe::observer};
    if (c.observe == Observe::silent) { observer = {}; services.instruction = {}; }
    services.required_owner = [&](auto &, const auto &where, auto &abi, const auto &) {
        if (where.instruction + 5 != peek(abi.gp[4]) || where.tail)
            throw std::logic_error("wrong resource service site");
        const bool resident = where.target == 0x12f800;
        abi.gp[0] = resident ? c.lookup : c.request;
        abi.gp[4] += resident ? 4 : 12;
        abi.gp[2] ^= c.salt;
        abi.eflags ^= 0x815;
        abi.xmm[2][2] ^= c.salt;
    };
    FpScope scope({c.control, c.csr});
    asm volatile("fnclex");
    WorldState s{*this, observer, services, SourcePhysicsContactImage::TitleUpdate15};
    live = &s;
    if (c.observe == Observe::stale) install_replacement();
    s.gp = {c.tag, c.stage, 0xa1fb5302, 0x73a8cf32, stack, 0xa01afbf0, c.stage, bitmap};
    s.fs_base = 0x71ccc012;
    s.other_flags = 0x402;
    s.flags.load(c.salt);
    s.fp = {};
    if (c.observe == Observe::mmx) s.begin_mmx();
    else for (unsigned i = 0; i != c.depth; ++i) s.fp.push(1.25L + i);
    s.fp.status |= 0x200;
    std::memset(s.xmm, int(c.salt & 255), sizeof s.xmm);
    switch (c.entry) {
    case 0x47e90: s.gp[0] = c.stage; put(stack + 4, c.options); break;
    case 0x12310: case 0x12360: s.gp[0] = bitmap; break;
    case 0x14370: if (c.no_bitmap) s.gp[7] = 0; break;
    case 0x14540: put(stack + 4, 0u); put(stack + 8, 1u); put(stack + 12, c.sequence); break;
    case 0x47fc0: s.gp[1] = c.sequence; put(stack + 4, c.options); break;
    case 0x2e3d0:
        s.gp[6] = flare;
        s.gp[0] = c.pointer_mask & 1 ? outputs : 0;
        s.gp[2] = c.pointer_mask & 2 ? outputs + 16 : 0;
        s.gp[7] = c.pointer_mask & 4 ? (c.alias ? flare + 8 : outputs + 20) : 0;
        put(stack + 4, c.pointer_mask & 8 ? (c.alias ? flare + 17 : outputs + 32) : 0u);
        for (unsigned i = 0; i != 3; ++i)
            put(stack + 8 + i * 4, c.pointer_mask & (16u << i) ? outputs + 44 + i * 4 : 0u);
        break;
    case 0x134a50:
        put(stack + 4, c.alpha);
        put(stack + 8, c.alias ? stack - 8 : direction);
        break;
    case 0x2f2b0:
        s.gp[0] = c.alias ? stack - 12 : direction;
        s.gp[1] = position;
        s.gp[2] = c.mode;
        put(stack + 4, c.alpha);
        break;
    }
    try {
        (use_native ? native::run : original::run)(s, c.entry);
    } catch (Fault e) { failed = e.kind; }
    catch (const std::runtime_error &e) { failed = 5; exception = e.what(); }
    asm volatile("fnstsw %0" : "=m"(hardware));
    final = Snapshot::capture(s);
}

// Exercise the actual QueryMemory override with a backing owner that can
// independently refuse a range. Every single-byte device or projection
// overlap must still be routed to the graphics recorder.
struct Backing final : SourcePhysicsContactMemory {
    mutable unsigned attempts{};
    bool committed = true;
    std::array<std::byte, 256> resident{};
    std::optional<std::span<const std::byte>> try_read_view(Word, std::size_t bytes) const noexcept override {
        ++attempts;
        if (!committed || bytes > resident.size()) return {};
        return std::span(resident).first(bytes);
    }
    void read(Word, std::span<std::byte>) const override { throw std::logic_error("view read"); }
    void write(Word, std::span<const std::byte>) override { throw std::logic_error("view write"); }
};
struct Draw final : SourcePhysicsContactMemory {
    Backing source;
    bool draw = true;
    std::span<const SourceLensDeviceRegion> regions;
    const SourceLensDeviceDomains *domains{};
    void read(Word, std::span<std::byte>) const override { throw std::logic_error("view read"); }
    void write(Word, std::span<const std::byte>) override { throw std::logic_error("view write"); }
#include "lens_draw_view.inc"
};
unsigned view_tests() {
    Draw drawing;
    constexpr SourceLensDeviceRegion devices[]{{0x10000u, 32}, {0x10023u, 17}, {0x20000u, 4096}};
    constexpr SourceLensDeviceRegion camera[]{{0x491e38, 0x74}, {0x491eac, 0xc0}, {0x4c65c0, 0x74}, {0x4c6634, 0xc0}};
    SourceLensDeviceDomains domains;
    for (auto r : devices) domains.emplace(r.address, r.bytes);
    unsigned count = 0;
    auto check = [&](Word start, std::size_t size) {
        const auto intersects = [&](auto region) {
            return std::uint64_t(start) + size > region.address &&
                std::uint64_t(region.address) + region.bytes > start;
        };
        const bool ordinary = drawing.draw && size && size <= (std::uint64_t{1} << 32) - start &&
            std::none_of(std::begin(devices), std::end(devices), intersects) &&
            std::none_of(std::begin(camera), std::end(camera), intersects);
        const auto before = drawing.source.attempts;
        const auto range = drawing.try_read_view(start, size);
        if (drawing.source.attempts != before + ordinary || bool(range) != (ordinary && drawing.source.committed) ||
            (range && (range->size() != size || range->data() != drawing.source.resident.data())))
            throw std::runtime_error("draw overlay mismatch");
        ++count;
    };
    for (unsigned map = 0; map < 2; ++map) {
        drawing.regions = devices;
        drawing.domains = map ? &domains : nullptr;
        for (bool enabled : {false, true}) for (bool accepted : {false, true}) {
            drawing.draw = enabled;
            drawing.source.committed = accepted;
            for (auto regions : {std::span(devices, 3), std::span(camera, 4)}) for (auto region : regions) {
                for (auto edge : {region.address, region.address + region.bytes})
                    for (Word size : {1, 2, 4, 8, 12, 16, 36, 52, 128})
                        for (Word start = edge - size - 1; start <= edge + 1; ++start) check(start, size);
            }
            check(0, 0);
            check(0, 4);
            check(0xfffffffc, 4);
            check(0xfffffffd, 4);
            check(1, ~std::size_t{});
        }
    }
    return count;
}

struct Statistics {
    unsigned cases{}, faults{}, rejected{}, interrupted{}, views{}, camera{}, resumed{};
};
Statistics stats;
bool reference{};
[[noreturn]] void mismatch(const char *reason, const Bank &a, const Bank &b) {
    std::fprintf(stderr, "lens mismatch %s case %u, entry %x, mode %u, stop %u, PC %x/%x, flags %x/%x, "
                "fault %u/%u, MXCSR %x/%x, x87 %x/%x, hardware %x/%x\n", reason, stats.cases,
        a.test.entry, a.test.mode, a.test.fail, a.cursor, b.cursor, a.final.flags.bits(), b.final.flags.bits(),
        a.failed, b.failed, a.final.mxcsr, b.final.mxcsr, a.final.fp.status, b.final.fp.status, a.hardware, b.hardware);
    for (unsigned i = 0; i != 8; ++i) if (a.final.gp[i] != b.final.gp[i])
        std::fprintf(stderr, "GP %u %x/%x\n", i, a.final.gp[i], b.final.gp[i]);
    for (unsigned i = 0; i != 32; ++i) if (a.final.xmm[i] != b.final.xmm[i])
        std::fprintf(stderr, "XMM %u.%u %x/%x\n", i / 4, i % 4, a.final.xmm[i], b.final.xmm[i]);
    std::exit(1);
}
struct Size { unsigned accesses, stores; };
Size check(const Case &test) {
    Bank a{test}, b{test};
    a.run(false);
    b.run(true);
    ++stats.cases;
    if (a.cursor != b.cursor || a.failed != b.failed || a.exception != b.exception) mismatch("fault/PC", a, b);
    if (!a.final.same(b.final) || ((a.hardware ^ b.hardware) & 63)) mismatch("ABI", a, b);
    if (a.children != b.children) mismatch("child ABI", a, b);
    if (a.trace != b.trace) mismatch("callbacks", a, b);
    if (a.data != b.data || a.writes != b.writes) mismatch("ordered writes", a, b);
    for (unsigned i = 0; i < a.at_store.size(); ++i)
        if (!a.at_store[i].same(b.at_store[i])) mismatch("store observer ABI", a, b);
    if (a.graphics != b.graphics) mismatch("graphics reads", a, b);
    if (!b.views && a.accesses != b.accesses) mismatch("access order", a, b);
    if (b.views && (reference || (test.observe != Observe::live && test.observe != Observe::silent)))
        mismatch("unsupported route", a, b);
    if (test.reject || test.fail || test.stop_after || test.bad_jump || test.depth > 3 ||
        (test.entry == 0x14540 && test.sequence == 0xffff)) {
        if (!a.failed) mismatch("requested fault missing", a, b);
    } else if (a.failed) mismatch("unexpected fault", a, b);
    if (test.trace_after || test.replace_after) {
        if (b.trace.empty() || b.trace.front() != (test.trace_after | test.replace_after))
            mismatch("resume PC", a, b);
        ++stats.resumed;
    }
    stats.views += b.views;
    stats.faults += a.failed != 0;
    stats.rejected += a.failed == 4;
    stats.interrupted += a.failed == 3;
    stats.camera += b.graphics.size();
    return {unsigned(a.accesses.size()), unsigned(a.writes.size())};
}
void directed() {
    std::vector<Case> paths;
    for (Word flags = 0; flags < 4; ++flags) {
        paths.push_back({.entry = 0x47e90, .options = flags});
        for (Word stage : {0, 1, 3, 31, 32, 0xffff})
            check({.entry = 0x47e90, .stage = stage, .options = flags | 0xff00});
    }
    for (Word entry : {0x12310, 0x12360}) {
        paths.push_back({.entry = entry});
        paths.push_back({.entry = entry, .expiry = 73});
        paths.push_back({.entry = entry, .texture = 0, .lookup = 3});
        check({.entry = entry, .current = 0x80000000u});
        check({.entry = entry, .expiry = 0x80000000u});
    }
    paths.push_back({.entry = 0x14370, .stage = 0xffff});
    paths.push_back({.entry = 0x14370, .no_bitmap = true});
    paths.push_back({.entry = 0x14540});
    paths.push_back({.entry = 0x14540, .type = 1});
    paths.push_back({.entry = 0x14540, .expiry = 0, .request = 0});
    paths.push_back({.entry = 0x14540, .tag = ~0u, .missing_default = true});
    paths.push_back({.entry = 0x14540, .no_sequence = true});
    check({.entry = 0x14540, .sequence = 0xffff});
    paths.push_back({.entry = 0x47fc0});
    paths.push_back({.entry = 0x47fc0, .tag = ~0u});
    paths.push_back({.entry = 0x47fc0, .expiry = 0, .request = 0});
    for (bool global : {false, true}) {
        paths.push_back({.entry = 0x2e3d0, .global = global});
        paths.push_back({.entry = 0x2e3d0, .alias = true, .global = global});
        for (unsigned mask = 0; mask != 128; ++mask)
            check({.entry = 0x2e3d0, .pointer_mask = mask, .global = global});
    }
    paths.push_back({.entry = 0x134a50});
    paths.push_back({.entry = 0x134a50, .alias = true});
    check({.entry = 0x134a50, .depth = 6});
    for (unsigned i = 0; i != 6; ++i) {
        paths.push_back({.entry = 0x2f2b0, .mode = i});
        check({.entry = 0x2f2b0, .mode = i, .alias = true});
        check({.entry = 0x2f2b0, .mode = i, .axis = {}});
    }
    check({.entry = 0x2f2b0, .bad_jump = true});
    for (auto c : paths) {
        for (auto policy : {Observe::live, Observe::plain, Observe::trace, Observe::observer,
                            Observe::silent, Observe::stale, Observe::mmx}) {
            if (policy == Observe::mmx && (c.entry == 0x134a50 || c.entry == 0x2f2b0 ||
                c.entry == 0x2e3d0 || c.expiry <= c.current || !c.texture)) continue;
            c.observe = policy;
            check(c);
        }
        c.observe = Observe::live;
        c.disable_views = true;
        const auto size = check(c);
        for (unsigned i = 1; i <= size.accesses; ++i) {
            c.fail = i;
            check(c);
        }
        c.fail = 0;
        for (unsigned i = 1; i <= size.stores; ++i) {
            c.reject = i;
            check(c);
        }
    }
    auto child = [](Case c, Word next) {
        c.stop_after = next;
        check(c);
        c.stop_after = 0;
        c.trace_after = next;
        check(c);
        c.trace_after = 0;
        c.replace_after = next;
        check(c);
    };
    for (Word entry : {0x12310, 0x12360}) {
        child({.entry = entry, .expiry = 0}, entry + 0x3c);
        child({.entry = entry, .expiry = 0}, entry + 0x4b);
    }
    child({.entry = 0x14370}, 0x1437e);
    for (auto next : {0x1457d, 0x14587, 0x145b9}) child({.entry = 0x14540}, next);
    child({.entry = 0x14540, .type = 1}, 0x145ab);
    child({.entry = 0x47fc0}, 0x47fd2);
    child({.entry = 0x47fc0, .tag = ~0u}, 0x47fe2);
    child({.entry = 0x47fc0}, 0x47ff4);
    child({.entry = 0x2e3d0}, 0x2e4cb);
}

void randomized(unsigned count) {
    std::mt19937 random(0x2f2b0);
    constexpr Word special[]{0, 0x80000000, one, 0xbf800000, half, 0x3fffffff, 1, 0x80000001,
        0x007fffff, 0x00800000, 0x7f7fffff, 0xff800000, 0x7f800000, 0x7f800001, 0x7fc12345, 0xffcabcde};
    const auto word = [&]() -> Word { return random() & 1 ? random() : special[random() & 15]; };
    const auto vector = [&]() -> Triple { return {word(), word(), word()}; };
    for (unsigned i = 0; i != count; ++i) {
        constexpr Word entries[]{0x2f2b0, 0x134a50, 0x2f2b0, 0x2e3d0, 0x47fc0, 0x14540, 0x2f2b0, 0x47e90};
        Case test{entries[i % 8]};
        test.mode = 1 + random() % 4;
        test.salt = random();
        test.stage = random() % 4;
        test.options = random();
        test.type = random() % 2;
        test.expiry = random();
        test.current = random();
        test.sequence = random() & 0x7fff;
        test.alpha = word();
        test.packed = random();
        test.pointer_mask = random() & 127;
        test.global = random() & 1;
        test.alias = (random() & 15) == 0;
        test.d = vector();
        test.point = vector();
        test.origin = vector();
        test.forward = vector();
        test.axis = vector();
        test.other = vector();
        test.csr = 0x1f80 | (random() & 0xe07f);
        test.control = std::uint16_t(0x27f | ((random() % 4) << 10));
        check(test);
    }
}
} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    reference = std::string_view(argv[2]) == "reference";
    const auto bounds = view_tests();
    directed();
    randomized(std::stoul(argv[1]));
    if (!reference && !stats.views) throw std::runtime_error("no checked native views");
    std::printf("{\"cases\":%u,\"faults\":%u,\"child_stops\":%u,\"store_rejections\":%u,"
                "\"views\":%u,\"camera_reads\":%u,\"overlay_cases\":%u,\"trace_changes\":%u}\n",
                stats.cases, stats.faults, stats.interrupted, stats.rejected, stats.views,
                stats.camera, bounds, stats.resumed);
}
