// Built by tools/validate_native_frame_world_queries.py. Each side runs
// the same child scripts against the installed ABI, including direct and
// virtual calls, mutation, visible faults and mid-call service changes.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include "physics/runtime/native_tu15_frame_world_queries.hpp"
#include "physics/runtime/native_tu15_frame_world_update.hpp"
#include <array>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string_view>
#include <thread>

namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using Word = std::uint32_t;
#include "world_queries_fixture.inc"
using Registers = native_object_tick_detail::Registers<ObservedWorldState>;
struct Snapshot : Registers {
    Word x87;
    static Snapshot capture(const ObservedWorldState &s) {
        return {Registers::capture(s), source_x87_exception_flags()};
    }
    bool same(const Snapshot &other) const { return x87 == other.x87 && Registers::same(other); }
};
constexpr Word base = 0x64000000, list = base + 0x100, clock_data = base + 0x300;
constexpr Word owner = base + 0x501, first = base + 0x700, second_body = base + 0x860;
constexpr Word methods = base + 0x1000, event = base + 0x1200, result = base + 0x1510;
constexpr Word item = base + 0x17fe, array = base + 0x1ffd, world = base + 0x2304;
constexpr Word left = base + 0x2700, right = base + 0x2900, listeners = base + 0x2abc;
constexpr Word receiver = base + 0x2c00, collection = base + 0x3000;
constexpr Word records = collection + 48, locked = base + 0x3800, reserved = base + 0x3a00;
constexpr Word lookup = base + 0x4c00, headers = base + 0x4d00;
constexpr Word object = base + 0x4e00, tag = base + 0x5400, tag_data = base + 0x5500;
constexpr Word bodies = base + 0x5800, body_rows = base + 0x5900, parts = base + 0x5b00;
constexpr Word source = base + 0x5e00, wrapper = base + 0x5f00, stack = base + 0x6a00;
constexpr Word extra_base = 0x63000000, pair_addresses = extra_base + 0x100;
constexpr Word old_pairs = extra_base + 0x1f8, handles = extra_base + 0x300;
constexpr Word handlers = extra_base + 0x800, islands = extra_base + 0x1200, island = extra_base + 0x1350;
constexpr Word body_list = extra_base + 0x1480, body_data = extra_base + 0x1580;
constexpr Word properties = extra_base + 0x1b00, components = extra_base + 0x2000;
constexpr Word objects = extra_base + 0x2800, counter = extra_base + 0x3600;
constexpr Word none = ~0u, one = 0x3f800000, half = 0x3f000000;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};

Word arguments(Word entry) {
    switch (entry) {
    case 0x18c130: return 24;
    case 0x378eb0: return 20;
    case 0x2e5f50: case 0x27da90: return 12;
    case 0x18c090: case 0x311810: case 0x311490: return 8;
    case 0x311f80: case 0x31c430: case 0x31c4b0: return 4;
    case 0x1d3700: case 0x31c570: case 0x312f20: return 8;
    case 0x312a00: case 0x31d2b0: case 0x31f4d0: case 0x31f4b0: case 0x322320:
    case 0x313800: case 0x31c620: case 0x2f3700: return 4;
    default: return 0;
    }
}
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_records };
enum class Birth { none, active, nested, expired, copied, wrapped, wrong_thread, outer, obsolete_sites, executor };
enum class Change { first, second, replacement, executor, sites, outer };

struct Case {
    Word entry = 0x1d3700, salt = 0xf04a9b12, csr = 0x1f80, cw = 0x27f, depth = 1;
    Word shape_depth = 3, marker = 1, kind = 1, header_flags = 0x80000, occupied = 1, body_flags = 2;
    Word factor_a = one, factor_b = one, velocity = half, threshold = one;
    Word rate = 30, clock = 100, stamp = 99;
    Word count = 3, found = 1, mask = 5, rows = 3, refs = 1, mode{}, location = 1;
    Word previous = 2, dirty = 1, enabled = 1, busy{}, skip{}, missing{}, component_flag = 0x41;
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool selected = true, nested{}, overwrite{}, clobber{}, alias{}, invalid{}, extra{}, retain{};
    Birth birth{};
    Word change_after{};
    Change change{};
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
    std::array<std::byte, 0xc000> data;
    std::unique_ptr<SourceDirectPageIndex> direct;
    mutable std::vector<Access> accesses;
    std::vector<SourcePhysicsContactRecordStore> writes;
    std::vector<SourcePhysicsContactRecordStore> forwarded;
    std::array<Word, 6> colors{};
    SourcePhysicsContactRecordObserver *outer{};
    ObservedWorldState *state{};
    std::vector<Snapshot> observed;
    std::vector<Child> children;
    std::vector<Word> trace;
    SourcePhysicsWorldRuntimeServices services;
    bool tracing{}, second{}, native_run{};
    Word pc{}, failed{}, hardware{}, current{}, nested{};
    mutable unsigned views{};
    unsigned views_at_change{};
    bool switched{};
    Snapshot final{};

    static Word position(Word address, std::size_t size) {
        const auto end = std::uint64_t(address) + size;
        if (address >= base && end <= base + 0x7000) return address - base;
        if (address >= extra_base && end <= extra_base + 0x4000) return 0x8000 + address - extra_base;
        if (end <= 0x40) return 0x7800 + address;
        constexpr Word external[]{0x474c24, 0x56dfcc, 0x48b873, 0x52be48, 0x52be44, 0x4f3218,
                                  0x5660b0, 0x486563, 0x526234, 0x526230, 0x4edf18, 0x52be5c, 0x4ecbd0, 0x4f0414, 0x51df54, 0x46a238, 0x48c938,
                                  0x526248, 0x4e78d0, 0x4eb114, 0x518444, 0x465198, 0x487638};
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
        if (test.birth != Birth::none) {
            // A wrapper would disqualify the collector. Record at the actual
            // memory boundary, before the caller invokes the observer.
            const auto before = std::span(data).subspan(offset, bytes.size());
            writes.push_back({pc, address, {before.begin(), before.end()}, {bytes.begin(), bytes.end()}});
            observed.push_back(Snapshot::capture(*state));
        }
        std::memcpy(data.data() + offset, bytes.data(), bytes.size());
        if (test.overwrite && (pc == 0x1d7beb || pc == 0x1d7bda)) put(source + 0x40, test.salt);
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
    void update_data();
    void install_replacement() {
        services.instruction = [this](Word site) { trace.push_back(pc = site); };
    }
    void install_outer() {
        *outer = [this](const auto &event) {
            forwarded.push_back(event);
            if (forwarded.size() == test.reject_store) throw Fault{4};
        };
    }
    void change_policy() {
        switched = true;
        views_at_change = views;
        auto &cursor = services.instruction_cursor;
        switch (test.change) {
        case Change::first: tracing = true; break;
        case Change::second: second = true; break;
        case Change::replacement: install_replacement(); break;
        case Change::executor: cursor.executor = {}; break;
        case Change::sites: cursor.service_sites = {&test.change_after, 1}; break;
        case Change::outer: install_outer(); break;
        }
    }
    void execute(bool native, const SourcePhysicsContactRecordObserver &observer);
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
    if (test.birth != Birth::none) {
        // Script both synchronous color events using the real observer. A
        // failure on either write leaves its exact prefix in the receipt.
        s.instruction(0x17b0a3);
        physics_step_detail::w(s.memory, s.observe, 0x17b0a3, reserved, 4, next);
        s.instruction(0x17b0a9);
        physics_step_detail::w(s.memory, s.observe, 0x17b0a9, reserved + 4, 4, target);
    }
    if (test.nested) {
        Word local = route->direct;
        if (site == 0x2f488d && target == selected(0x2f3700, s.image)) local = 0x2f3700;
        if (local == 0x27f190 || local == 0x311490 || local == 0x31d2b0 || local == 0x31e840 || local == 0x308f70 ||
            local == 0x2e00f0 || local == 0x2f3700) {
            ++bank.nested;
            (bank.native_run ? native::run : original::run)(s, local);
            return;
        }
    }
    Word answer = test.salt;
    if (site == 0x378f77 || site == 0x378fcf) {
        answer = bank.peek(s.gp[4] + 4);
        bank.put(answer, std::uint8_t(test.occupied));
    } else if (site == 0x3114d1 && test.overwrite) {
        bank.put(bank.peek(s.gp[4] + 4) + 12, test.salt);
    } else if (target == 0x311490) {
        answer = test.mode;
    } else if (target == 0x3114f0 && test.overwrite) {
        bank.put(owner + 0xc0, reserved);
    } else if (target == 0x1902e0 && test.overwrite) {
        bank.put(bank.peek(s.gp[4] + 8), std::uint8_t(test.salt));
    } else if (target == 0x18be00 || site == 0x18c1ac) {
        answer = (test.salt & 0xffffff00u) | test.occupied;
    } else if ((site == 0x31c462 || site == 0x31c4dc) && test.overwrite) {
        bank.put(pair_addresses + 4, handles + 0x90);
    } else if (target == 0x148360 && test.overwrite) {
        bank.put(s.gp[4] + 4 + 19, std::uint8_t(0));
    } else if (target == 0x184600) {
        bank.put(s.gp[3], bank.current++ ? test.factor_b : test.factor_a);
        if (test.overwrite) bank.put(bank.peek(s.gp[4] + 8), test.salt);
    } else if (target == 0x2df780) {
        const auto array_field = bank.peek(s.gp[4] + 4);
        bank.put(array_field, reserved);
        bank.put(array_field + 8, test.count + 8);
    } else if (site == 0x31e85e && test.overwrite) {
        bank.put(listeners + s.gp[7] * 4u, 0u);
    } else if ((site == 0x31d2f1 || site == 0x31c671) && test.overwrite) {
        bank.put(bank.peek(s.gp[4] + 4), test.salt);
        bank.put(item + 6, std::uint16_t(test.refs + 1u));
    } else if (site == 0x308f9d && test.overwrite && bank.current++ == 0) {
        bank.put(collection + 24, 0u);
    }
    s.gp[0] = target == 0x27f9f0 ? (test.salt & 0xffffff00u) | Word(test.retain) : answer;
    if (test.clobber) {
        s.gp[1] = test.salt;
        s.gp[2] = ~test.salt;
        s.flags.load(test.salt);
        std::memset(s.xmm, int(test.salt >> 24), sizeof s.xmm);
    }
    s.pop();
    s.gp[4] += cleanup;
    if (next == test.trace_after) bank.tracing = true;
    if (next == test.replace_after) bank.install_replacement();
    if (next == test.change_after) bank.change_policy();
}

void dispatch(ObservedWorldState &s, Word target, Word site, bool tail) {
    if (tail) {
        if (site != 0x31c50a) throw std::logic_error("unexpected World tail call");
        auto &bank = static_cast<Bank &>(s.memory);
        bank.children.push_back({target, site, bank.peek(s.gp[4]), Snapshot::capture(s)});
        if (bank.test.stop_child == 0x182f22) throw Fault{3};
        s.pop();
        s.gp[4] += 4;
        return;
    }
    switch (site) {
    case 0x18c1ac: return service(s, target, site, 16);
    case 0x378f77: case 0x378fcf: return service(s, target, site, 12);
    case 0x31c462: case 0x31c48e: case 0x31c4a3: case 0x27f3a4: return service(s, target, site, 8);
    case 0x378f48: case 0x378f92: case 0x378fea: case 0x379014: case 0x31c4dc:
    case 0x3114d1: case 0x311fd2: case 0x27f491: case 0x27f4fd: return service(s, target, site, 4);
    case 0x27f406: case 0x27f413: case 0x27f4f0: return service(s, target, site, 0);
    case 0x2f371f: return service(s, target, site, 12);
    case 0x27da9f: case 0x31d2fe: case 0x31c67e: return service(s, target, site, 8);
    case 0x31d2f1: case 0x31c671: case 0x31c6b9: case 0x2f488d: case 0x312f91:
    case 0x31e85e: case 0x308f9d: return service(s, target, site, 4);
    default: throw std::logic_error("unexpected World dispatch");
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
    put(disc ? 0x518444 : 0x51df54, clock_data);
    put(disc ? 0x465198 : 0x46a238, 0x3eb33333u);
    put(disc ? 0x4e78d0 : 0x4ecbd0, lookup);
    put(disc ? 0x4eb114 : 0x4f0414, tag);
    put(disc ? 0x526248 : 0x52be5c, bodies);
    put(disc ? 0x487638 : 0x48c938, receiver);
    put(clock_data + 2, std::uint16_t(test.rate));
    put(clock_data + 8, test.clock);
    put(lookup + 0x44, headers);
    put(bodies + 0x44, body_rows);
    put(body_rows + 160 + 8, 0xcabc0003u);
    put(headers + 36 + 3, std::uint8_t(test.kind));
    put(headers + 36 + 8, object);
    put(object, 0x401c0002u);
    put(object + 0x248, test.occupied ? test.salt : none);
    put(object + 0x134, test.body_flags);
    put(tag + 32 + 8, tag_data);
    put(tag_data + 0x1ec, test.header_flags);
    put(source + 0x3c, test.factor_a);
    put(source + 0x40, test.factor_b);
    put(event + 16, test.stamp);
    put(event + 20, test.threshold);
    for (Word i = 0; i < 12; ++i) put(methods + i * 4, 0x114f80u + i * 32u);
    put(methods, disc ? 0x2f3700u : 0x2fc540u);
    put(owner, methods);
    put(owner + 8, first);
    put(owner + 12, second_body);
    put(owner + 0x30, parts);
    put(owner + 0x44, test.salt);
    put(owner + 0xa0, ~test.salt);
    put(parts + (test.salt & 63u), std::uint8_t(test.salt >> 16));
    put(owner + 0x94, test.rows);
    put(first, methods);
    put(first + 4, 0xb0000001u);
    put(first + 12, test.shape_depth ? wrapper : 0u);
    put(second_body, methods);
    put(second_body + 12, test.extra ? wrapper : 0u);
    put(second_body + 24, test.kind);
    put(second_body + 32, test.salt);
    for (Word i = 0; i < test.shape_depth; ++i) {
        const Word current_wrapper = wrapper + i * 40;
        const Word type = wrapper + 0x200 + i * 12;
        put(current_wrapper, type);
        put(type + 8, i == test.marker ? 0xcabcabb0u : 0x11112222u);
        put(current_wrapper + 4, test.salt + i);
        put(current_wrapper + 12, i + 1 == test.shape_depth ? 0u : current_wrapper + 40);
        put(current_wrapper + 24, test.kind);
        put(current_wrapper + 32, ~test.salt);
    }
    put(world + 0x2c, test.location == 0 ? left : test.location == 1 ? right : 0u);
    put(world + 0x60, listeners);
    put(world + 0x64, test.count);
    put(world + 0x12c, std::uint8_t(test.mode));
    put(world + 0xfc, locked);
    put(world + 0x100, test.count);
    put(world + 0x104, 0x80000000u | (test.count + test.extra));
    put(item, methods);
    put(item + 4, std::uint16_t(test.salt));
    put(item + 6, std::uint16_t(test.refs));
    put(item + 12, first);
    put(item + 16, second_body);
    put(first + 0x44, left);
    put(second_body + 0x44, test.location == 3 ? left : right);
    for (Word island : {left, right}) {
        put(island, methods);
        put(island + 36, test.extra ? none : test.count);
        put(island + 0x29, std::uint8_t(test.mode));
        put(island + 0x58, array);
        put(island + 0x5c, test.count);
        put(island + 0x60, 0x80000000u | (test.count + test.extra));
    }
    put(receiver, methods);
    put(collection, methods);
    put(collection + 4, std::uint16_t(test.salt));
    put(collection + 8, receiver);
    put(collection + 24, test.count);
    for (Word i = 0; i < test.count; ++i) {
        put(records + i * 48 + 28, std::uint16_t(test.salt + i));
        put(array + i * 4, i == test.found ? item : test.salt + i);
        put(listeners + i * 4, test.mask & (1u << i) ? receiver : 0u);
    }
    put(stack, 0x182f22u);
    put(stack + 4, test.alias ? stack + 8 : result);
    put(stack + 8, test.salt);
    put(stack + 12, ~test.salt);
    switch (test.entry) {
    case 0x1d3700:
        put(stack + 4, event);
        put(stack + 8, test.velocity);
        break;
    case 0x31c570:
        put(stack + 8, test.alias ? owner + 8 : item);
        break;
    case 0x312a00:
        put(stack + 4, item);
        put(item + 20, event);
        put(event + 12, test.factor_a);
        put(owner + 8, test.factor_b);
        break;
    case 0x31d2b0: case 0x31c620: case 0x313800:
        put(stack + 4, item);
        break;
    case 0x31f4b0: case 0x31f4d0:
        put(stack + 4, 0xf3510000u | (test.salt & 63u));
        break;
    case 0x322320:
        put(stack + 4, test.alias ? owner + 0x94 : result);
        break;
    case 0x2f3700:
        put(stack + 4, test.salt | 1u);
        if (test.extra) put(stack + 4, 2u);
        break;
    case 0x312f20:
        put(stack + 8, item);
        break;
    case 0x31e840:
        put(stack + 4, world);
        put(stack + 8, item);
        break;
    case 0x308f70:
        put(stack + 4, records);
        put(stack + 8, collection + 24);
        put(stack + 12, receiver);
        break;
    }
    update_data();
}

void Bank::update_data() {
    const bool disc = test.observe == Observe::other_image;
    switch (test.entry) {
    case 0x18c090:
        put(0x4ecbd0, lookup);
        put(stack + 4, test.salt);
        put(stack + 8, test.extra ? none : 0x40210003u);
        put(object + 0x12c, std::uint8_t(test.body_flags));
        put(object + 0x154, test.missing ? none : test.salt);
        break;
    case 0x18c130:
        put(0x474c24, std::uint16_t(0xffffu));
        put(stack + 4, test.salt);
        put(stack + 8, test.kind);
        put(stack + 12, item);
        put(stack + 16, test.factor_a);
        put(stack + 20, receiver);
        put(stack + 24, test.factor_b);
        break;
    case 0x311490: case 0x311810: case 0x311f80:
        put(owner + 0x3c, listeners);
        put(owner + 0x40, test.count);
        put(owner + 0x80, array);
        put(owner + 0x84, test.count);
        put(owner + 0x88, 0x80000000u | (test.count + test.extra));
        put(owner + 0xc0, array);
        put(owner + 0xc4, test.count);
        if (test.missing) put(item, 0u);
        put(stack + 4, item);
        put(stack + 8, test.mode);
        break;
    case 0x31c430: case 0x31c4b0:
        put(stack + 4, pair_addresses);
        put(pair_addresses, test.location == 3 ? 0u : handles + 16);
        put(pair_addresses + 4, test.location ? handles + 0x50 : 0u);
        put(8, 2u);
        put(32, receiver);
        put(handles + 24, test.location == 2 ? 1u : 2u);
        put(handles + 0x58, test.extra ? 1u : 2u);
        put(handles + 0x98, 1u);
        put(handles + 32, receiver);
        put(handles + 0x60, receiver);
        put(handles + 0xa0, receiver);
        break;
    case 0x2e5f50:
        put(stack + 4, result);
        put(stack + 8, first);
        put(stack + 12, second_body);
        put(first + 28, test.salt);
        put(second_body + 28, test.extra ? test.salt : test.header_flags);
        for (Word i = 0; i != 32; ++i) put(owner + 20 + i * 4, test.mask);
        break;
    case 0x378eb0: case 0x379140:
        put(stack + 4, pair_addresses);
        put(stack + 8, test.count);
        put(stack + 12, old_pairs);
        put(stack + 16, test.previous);
        put(stack + 20, owner);
        for (Word i = 0; i != 64; ++i) put(handlers + i * 4, receiver);
        for (Word i = 0; i != 8; ++i) {
            const Word a = handles + i * 128 + 16;
            const Word b = a + 32, c = a + 64, d = a + 96;
            for (auto at : {a, b, c, d}) put(at + 8, test.extra ? 2u : 1u);
            put(a + 4, 4u * i + 1u);
            put(b + 4, 4u * i + 3u);
            put(c + 4, 4u * i + (test.mode ? 1u : test.extra ? 0u : 2u));
            put(d + 4, 4u * i + (test.mode ? test.location + 1u : 3u));
            const bool swap = test.entry == 0x379140 && (test.mask & (1u << i));
            put(pair_addresses + i * 8, swap ? b : a);
            put(pair_addresses + i * 8 + 4, swap ? a : b);
            put(old_pairs + i * 8, c);
            put(old_pairs + i * 8 + 4, d);
        }
        break;
    case 0x27f190:
        put(disc ? 0x5660b0 : 0x56dfcc, std::uint8_t(test.enabled));
        put(disc ? 0x486563 : 0x48b873, std::uint8_t(test.busy));
        put(disc ? 0x526234 : 0x52be48, islands);
        put(disc ? 0x526230 : 0x52be44, counter);
        put(disc ? 0x4edf18 : 0x4f3218, owner);
        put(owner + 12, std::uint8_t(test.mode));
        put(counter, test.count);
        put(islands + 8, islands + 0x40);
        put(islands + 12, test.extra ? 0u : 1u);
        put(islands + 20, islands + 0x40);
        put(islands + 24, test.extra ? 1u : 0u);
        put(islands + 0x40, island);
        put(island + 0xae, std::uint8_t(test.dirty));
        put(island + 60, body_list);
        put(island + 64, test.count);
        put(bodies + 0x44, components);
        for (Word i = 0; i != 8; ++i) {
            const Word body = body_data + i * 128;
            const Word property = properties + i * 32;
            const Word object = objects + i * 256;
            put(body_list + i * 4, body);
            put(body + 64, std::uint8_t((test.skip >> i) & 1u));
            put(body + 48, property);
            put(body + 52, (test.missing >> i) & 1u ? 0u : 2u);
            put(property, 0x2222u);
            put(property + 8, (test.skip >> (i + 8)) & 1u ? 0u : 0x2001u);
            put(property + 12, test.alias ? 0u : i);
            put(components + 160 * i + 8, 0x11500000u | i);
            put(headers + i * 12 + 3, std::uint8_t(i == 0 ? test.kind : i & 1u));
            put(headers + i * 12 + 8, object);
            put(object + 0xb4, (test.mask >> i) & 1u ? (i + test.location) % 8 : none);
            put(object + 0xc0, std::uint8_t(test.component_flag));
            put(object + 0xd4, (test.skip >> (i + 16)) & 1u ? none : test.salt);
        }
        break;
    }
}

void Bank::run(bool use_native) {
    if (test.birth == Birth::none) {
        SourcePhysicsContactRecordObserver observer = [this](const SourcePhysicsContactRecordStore &event) {
            writes.push_back(event);
            observed.push_back(Snapshot::capture(*state));
            if (writes.size() == test.reject_store) throw Fault{4};
        };
        if (test.observe == Observe::silent) observer = {};
        return execute(use_native, observer);
    }
    SourcePhysicsContactRecordObserver upstream;
    outer = &upstream;
    if (test.birth == Birth::outer) install_outer();
    SourceWeaponEffectPresentation a{}, b{};
    NativeWeaponEffectBirthColorCollector parent(a, upstream);
    if (test.birth == Birth::expired) {
        { auto expired = parent.borrow(); }
        execute(use_native, parent.observer());
    } else {
        auto first = parent.borrow();
        if (test.birth == Birth::nested) {
            NativeWeaponEffectBirthColorCollector leaf(b, parent.observer());
            auto second = leaf.borrow();
            execute(use_native, leaf.observer());
        } else if (test.birth == Birth::copied) {
            const auto copy = parent.observer();
            execute(use_native, copy);
        } else if (test.birth == Birth::wrapped) {
            execute(use_native, [&](const auto &event) { parent.observer()(event); });
        } else if (test.birth == Birth::wrong_thread) {
            // Rebuild a valid cursor on the worker. Only the borrow belongs
            // to another thread, isolating its executor check.
            std::thread worker([&] { execute(use_native, parent.observer()); });
            worker.join();
        } else execute(use_native, parent.observer());
    }
    colors = {a.colors_observed, a.colors.a, a.colors.b, b.colors_observed, b.colors.a, b.colors.b};
    outer = nullptr;
}

void Bank::execute(bool use_native, const SourcePhysicsContactRecordObserver &observer) {
    tracing = test.observe == Observe::first_trace;
    second = test.observe == Observe::second_trace;
    const bool plain = test.observe == Observe::plain;
    services.instruction = [this, plain](Word site) {
        pc = site;
        if (tracing || second || plain || (switched && (test.change == Change::executor ||
            (test.change == Change::sites && site == test.change_after)))) trace.push_back(site);
    };
    if (!plain) {
        services.instruction_cursor = {&pc, &tracing, &second, sites, std::this_thread::get_id(),
            &services.instruction.target_type(), true, test.birth == Birth::none && test.observe != Observe::arbitrary_store};
    }
    if (test.observe == Observe::silent) services.instruction = {};
    if (test.birth == Birth::obsolete_sites) services.instruction_cursor.service_sites = {sites, 2};
    if (test.birth == Birth::executor) services.instruction_cursor.executor = {};
    const auto image = test.observe == Observe::other_image ? SourcePhysicsContactImage::MapPack11 :
        SourcePhysicsContactImage::TitleUpdate15;
    ObservedWorldState s{*this, observer, services, image};
    state = &s;
    if (test.observe == Observe::stale) install_replacement();
    native_run = use_native;
    s.selected_observation_pcs = test.selected;
    s.gp = {0x41ac0001, test.invalid ? 0xfffffffdu : owner, first, ~test.salt, stack,
            0xdd58c9e7, test.alias ? source + 0x38 : result, source};
    switch (test.entry) {
    case 0x1d3700: s.gp[7] = owner; break;
    case 0x18c090:
        s.gp[0] = first;
        s.gp[1] = second_body;
        s.gp[2] = test.salt;
        s.gp[6] = test.alias ? second_body : result;
        break;
    case 0x18c130: s.gp[6] = item; s.gp[7] = methods; break;
    case 0x378eb0: s.gp[1] = handlers; break;
    case 0x31d2b0: case 0x31c620: s.gp[1] = left; break;
    case 0x313800: case 0x312f20: s.gp[1] = world; break;
    case 0x2f4870: case 0x2f3700: case 0x2e00f0: s.gp[1] = collection; break;
    }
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
        if (std::string_view(error.what()) == "Required original mixed MMX/x87 operation owner unavailable") failed = 6;
        else if (std::string_view(error.what()) != "Required original solver x87 stack-fault owner unavailable") throw;
        else failed = 5;
    }
    final = Snapshot::capture(s);
    if (s.active_mmx.has_value() != (test.observe == Observe::mmx))
        throw std::logic_error("Unexpected MMX state");
    hardware = source_x87_exception_flags();
    state = nullptr;
    _mm_setcsr(0x1f80);
    asm volatile("fnclex\n\tfldcw %0"::"m"(previous):"memory");
}

struct Counts {
    unsigned total{}, faults{}, stops{}, rejected{}, views{}, activated{}, observed{};
    unsigned islands{}, bodies{}, pairs{}, map_events{}, tails{}, nested{}, removed{}, suppressed{}, replaced{}, shifted{}, children{};
};
std::map<Word, Case> reached;
Counts counts;
bool reference{}, birth_reference{};
struct BirthCounts {
    unsigned pairs{}, accepted{}, refused{}, switches{}, faults{}, colors{}, forwarded{}, stores{}, stopped{};
} birth_counts;
void diff(const Snapshot &a, const Snapshot &b) {
    for (unsigned i = 0; i != 8; ++i) if (a.gp[i] != b.gp[i])
        std::fprintf(stderr, "GP %u %x/%x\n", i, a.gp[i], b.gp[i]);
    for (unsigned i = 0; i != 32; ++i) if (a.xmm[i] != b.xmm[i])
        std::fprintf(stderr, "XMM %u.%u %x/%x\n", i / 4, i % 4, a.xmm[i], b.xmm[i]);
    std::fprintf(stderr, "flags %x/%x, MXCSR %x/%x\n", a.flags.bits(), b.flags.bits(), a.mxcsr, b.mxcsr);
}
[[noreturn]] void mismatch(const char *reason, const Bank &a, const Bank &b) {
    std::fprintf(stderr, "World query mismatch %s, entry %x, case %u, flags %x, salt %x, stop %u, "
        "cursor %x/%x, faults %u/%u\n", reason, a.test.entry, counts.total, a.test.header_flags, a.test.salt,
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
    if (a.data != b.data || a.writes != b.writes || a.observed.size() != b.observed.size())
        mismatch("stores", a, b);
    if (a.colors != b.colors || a.forwarded != b.forwarded || a.switched != b.switched)
        mismatch("birth observer", a, b);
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
    if ((test.observe != Observe::live && test.observe != Observe::silent && b.views) ||
        (reference && b.views)) mismatch("unsupported admission", a, b);
}

unsigned birth_check(const Case &test, Word expected = 0) {
    Bank a{test}, b{test};
    a.run(false);
    b.run(true);
    ++birth_counts.pairs;
    compare(a, b);
    if (a.failed != expected) mismatch("birth fault", a, b);
    const bool eligible = !reference && !birth_reference && test.observe == Observe::live &&
        (test.birth == Birth::active || test.birth == Birth::nested) &&
        (test.entry == 0x18c090 || test.entry == 0x18c130);
    if (!eligible && b.views) mismatch("birth refusal", a, b);
    if (!expected) {
        if (a.final.gp[4] != stack + 4 + arguments(test.entry)) mismatch("birth stack", a, b);
        if (test.views == Views::all) {
            if (eligible && !b.views) mismatch("birth admission", a, b);
            if (eligible) ++birth_counts.accepted;
            else ++birth_counts.refused;
        }
        if (!a.children.empty()) {
            const auto &end = a.children.back();
            if (!a.colors[0] || a.colors[1] != end.next || a.colors[2] != end.target ||
                (test.birth == Birth::nested && (!a.colors[3] || a.colors[4] != end.next ||
                    a.colors[5] != end.target))) mismatch("birth colors", a, b);
            ++birth_counts.colors;
        }
        if (test.change_after) {
            if (!a.switched || (test.change != Change::outer &&
                (a.trace.empty() || a.trace.front() != test.change_after)))
                mismatch("birth continuation", a, b);
            ++birth_counts.switches;
        }
    }
    if (b.switched && b.views != b.views_at_change) mismatch("birth revalidation", a, b);
    birth_counts.stores += b.writes.size();
    birth_counts.forwarded += b.forwarded.size();
    birth_counts.faults += bool(a.failed);
    birth_counts.stopped += a.failed == 3;
    return unsigned(a.accesses.size());
}

void birth_prefixes(Case test) {
    birth_check(test);
    test.views = Views::none;
    const auto accesses = birth_check(test);
    for (Word i = 1; i <= accesses; ++i) {
        test.fail_access = i;
        birth_check(test, 1);
    }
}

void births() {
    for (Word entry : {0x18c090u, 0x18c130u}) {
        Case test{.entry = entry, .kind = 2, .body_flags = 1, .overwrite = true, .clobber = true,
            .alias = true, .birth = Birth::active};
        for (auto birth : {Birth::active, Birth::nested}) {
            test.birth = birth;
            birth_prefixes(test);
            auto failed = test;
            failed.occupied = 0;
            birth_prefixes(failed);
            for (const auto &route : routes) {
                if (route.next < entry || route.next > (entry == 0x18c090 ? 0x18c125u : 0x18c1e0u)) continue;
                auto stopped = test;
                stopped.stop_child = route.next;
                birth_check(stopped, 3);
                for (auto change : {Change::first, Change::second, Change::replacement,
                                    Change::executor, Change::sites, Change::outer}) {
                    auto changed = test;
                    changed.change_after = route.next;
                    changed.change = change;
                    birth_prefixes(changed);
                    // The final service only restores registers. All other
                    // success paths still publish stores after returning.
                    if (change == Change::outer && route.next != 0x18c1d0) {
                        changed.reject_store = 1;
                        birth_check(changed, 4);
                    }
                }
            }
        }
        for (auto birth : {Birth::expired, Birth::copied, Birth::wrapped, Birth::wrong_thread,
                           Birth::outer, Birth::obsolete_sites, Birth::executor}) {
            test.birth = birth;
            birth_check(test);
        }
        test.birth = Birth::active;
        for (auto policy : {Observe::plain, Observe::stale, Observe::first_trace, Observe::second_trace,
                            Observe::other_image, Observe::mmx}) {
            test.observe = policy;
            birth_check(test);
        }
    }
    // The borrow belongs only to the two map-event owners.
    birth_check({.entry = 0x1d32a0, .birth = Birth::active});
    birth_check({.entry = 0x311490, .birth = Birth::nested});
}

struct Size { unsigned accesses, stores; };
Size check(const Case &test, Word expected = 0) {
    Bank a{test}, b{test};
    a.run(false);
    b.run(true);
    ++counts.total;
    compare(a, b);
    if (a.failed != expected) mismatch("fixture outcome", a, b);
    if (!expected && a.final.gp[4] != stack + 4 + arguments(test.entry))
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
            if (child.pc != 0x31c50a && test.observe == Observe::live && !test.trace_after && !test.replace_after && !test.nested)
                reached.try_emplace(child.next, test);
            ++counts.children;
            counts.tails += child.pc == 0x31c50a;
        }
        counts.nested += a.nested;
        for (const auto &event : a.writes) {
            counts.islands += event.instruction == 0x282c91;
            counts.bodies += event.instruction == 0x282d8a;
            counts.pairs += event.instruction == 0x37cc14;
            counts.map_events += event.instruction == 0x18c1c7;
            counts.removed += event.instruction == 0x32021e;
            counts.suppressed += event.instruction == 0x1d7bda;
            counts.replaced += event.instruction == 0x1d8070;
            counts.shifted += event.instruction == 0x32242a;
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
        const bool mmx_required = observe == Observe::mmx &&
            (test.entry == 0x312a00 || test.entry == 0x1d3700);
        check(test, mmx_required ? 6 : 0);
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
        Case test{.entry = entry};
        exercise(test);
        test.selected = false;
        test.clobber = true;
        test.overwrite = true;
        test.extra = true;
        test.alias = true;
        exercise(test);
    }
    exercise({.entry = 0x1d32a0, .kind = 0});
    exercise({.entry = 0x1d32a0, .kind = 33, .header_flags = 0});
    exercise({.entry = 0x1d32a0, .occupied = 0, .body_flags = 0});
    exercise({.entry = 0x1d32a0, .occupied = 0, .body_flags = 2});
    exercise({.entry = 0x1c8f10, .shape_depth = 0});
    exercise({.entry = 0x1c8f10, .shape_depth = 5, .marker = 8});
    exercise({.entry = 0x1d3700, .velocity = one, .threshold = half});
    exercise({.entry = 0x1d3700, .velocity = half, .stamp = 22});
    exercise({.entry = 0x1d3700, .factor_a = 0x7faabcde, .factor_b = 0xfffa1234});
    exercise({.entry = 0x1d3700, .factor_a = 1, .velocity = 0x80000000});
    exercise({.entry = 0x31d2b0, .refs = 0xffff, .extra = true});
    exercise({.entry = 0x312a00, .factor_a = half, .factor_b = one});
    exercise({.entry = 0x312a00, .factor_a = one, .factor_b = half});
    exercise({.entry = 0x312a00, .factor_a = 0x7fa00001, .factor_b = 0xfffa0000});
    exercise({.entry = 0x322320, .rows = 1});
    exercise({.entry = 0x322320, .rows = 2});
    exercise({.entry = 0x322320, .rows = 0x80000000});
    exercise({.entry = 0x313800, .location = 0});
    exercise({.entry = 0x313800, .location = 2});
    exercise({.entry = 0x313800, .location = 3});
    exercise({.entry = 0x313800, .mode = 1, .location = 0, .nested = true});
    exercise({.entry = 0x313800, .location = 2, .nested = true, .clobber = true});
    exercise({.entry = 0x31c620, .count = 0});
    exercise({.entry = 0x31c620, .count = 4, .found = 5});
    exercise({.entry = 0x31c620, .count = 5, .found = 0, .retain = true});
    exercise({.entry = 0x31c620, .count = 5, .found = 4, .refs = 3});
    exercise({.entry = 0x2f4870, .nested = true});
    exercise({.entry = 0x2f3700, .nested = true});
    exercise({.entry = 0x312f20, .mode = 1});
    exercise({.entry = 0x312f20, .mode = 1, .extra = true});
    exercise({.entry = 0x312f20, .nested = true, .overwrite = true});
    exercise({.entry = 0x31e840, .count = 0});
    exercise({.entry = 0x31e840, .count = 4, .mask = 0});
    exercise({.entry = 0x308f70, .count = 0});
    exercise({.entry = 0x18c090, .kind = 2, .body_flags = 1});
    exercise({.entry = 0x18c090, .kind = 2, .body_flags = 1, .missing = 1});
    exercise({.entry = 0x18c090, .salt = none, .occupied = 0});
    exercise({.entry = 0x18c130, .occupied = 0});
    exercise({.entry = 0x31c430, .location = 0});
    exercise({.entry = 0x31c430, .location = 3});
    exercise({.entry = 0x31c4b0, .location = 0});
    exercise({.entry = 0x31c4b0, .location = 3});
    exercise({.entry = 0x31c4b0, .extra = true});
    check({.entry = 0x31c4b0, .stop_child = 0x182f22}, 3);
    exercise({.entry = 0x311490, .count = 0});
    exercise({.entry = 0x311810, .count = 0});
    exercise({.entry = 0x311810, .mode = 1, .nested = true});
    exercise({.entry = 0x311810, .mode = 1, .nested = true, .overwrite = true});
    exercise({.entry = 0x311f80, .found = 7});
    exercise({.entry = 0x311f80, .missing = 1});
    exercise({.entry = 0x379140, .count = 0});
    exercise({.entry = 0x379140, .count = 1});
    exercise({.entry = 0x378eb0, .count = 0});
    exercise({.entry = 0x378eb0, .occupied = 0});
    exercise({.entry = 0x378eb0, .mode = 1, .location = 2});
    exercise({.entry = 0x378eb0, .mode = 1, .location = 3});
    exercise({.entry = 0x378eb0, .previous = 0});
    exercise({.entry = 0x378eb0, .previous = 5});
    exercise({.entry = 0x27f190, .enabled = 0});
    exercise({.entry = 0x27f190, .busy = 1});
    exercise({.entry = 0x27f190, .dirty = 0});
    exercise({.entry = 0x27f190, .count = 0});
    exercise({.entry = 0x27f190, .kind = 7, .count = 1});
    exercise({.entry = 0x27f190, .mode = 4});
    exercise({.entry = 0x27f190, .count = 4, .mask = 15});
    exercise({.entry = 0x27f190, .count = 4, .mask = 15, .nested = true, .clobber = true});
    exercise({.entry = 0x27f190, .count = 3, .mask = 0, .component_flag = 1});
    exercise({.entry = 0x27f190, .skip = 0xffff});
    exercise({.entry = 0x27f190, .skip = 0x100, .missing = 5, .alias = true});
    check({.entry = 0x322320, .invalid = true}, 2);
    check({.entry = 0x312a00, .depth = 8}, 5);
    check({.entry = 0x1d3700, .depth = 7}, 5);
    check({.entry = 0x1d3700, .depth = 8}, 5);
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
    std::mt19937 source{0x1142ba32};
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
        test.shape_depth = random() % 6;
        test.marker = random() % 7;
        test.kind = random() & 1 ? random() : 1;
        test.header_flags = random();
        test.occupied = random() & 1;
        test.body_flags = random();
        test.factor_a = value();
        test.factor_b = value();
        test.velocity = value();
        test.threshold = value();
        test.rate = random();
        test.clock = random();
        test.stamp = random();
        test.count = random() & 7;
        test.found = random() & 7;
        test.mask = random();
        test.rows = random() & 1 ? random() & 3 : random();
        test.refs = random() & 1 ? 1 : random();
        test.mode = random() & 1;
        test.location = random() & 3;
        test.previous = random() & 7;
        test.dirty = random() & 7;
        test.enabled = random() & 15;
        test.busy = !bool(random() & 7);
        test.skip = random();
        test.missing = random();
        test.component_flag = random();
        if (test.entry == 0x27f190 && (random() & 1)) test.mode = 4;
        test.selected = random() & 1;
        test.nested = random() & 1;
        test.overwrite = random() & 1;
        test.clobber = random() & 1;
        test.extra = random() & 1;
        test.alias = random() & 1;
        test.retain = random() & 1;
        test.views = Views(random() % 6);
        check(test);
    }
}

} // namespace

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    reference = std::string_view(argv[2]) == "reference";
    birth_reference = std::string_view(argv[2]) == "birth_reference";
    directed();
    callbacks();
    births();
    randomized(std::stoul(argv[1]));
    if (!counts.islands || !counts.bodies || !counts.pairs || !counts.map_events || !counts.tails ||
        !counts.suppressed || !counts.replaced || !counts.removed || !counts.shifted || !counts.nested ||
        counts.activated != 4 * std::size(routes) || counts.stops != 2 * std::size(routes) + 1 ||
        !counts.rejected || !counts.children || (!reference && !counts.views) ||
        !birth_counts.faults || !birth_counts.forwarded || !birth_counts.colors ||
        birth_counts.stopped != 8 || birth_counts.switches != 96 ||
        !birth_counts.refused || (!reference && !birth_reference && !birth_counts.accepted)) return 3;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"suppressed\":%u,\"replaced\":%u,\"removed\":%u,"
                "\"islands\":%u,\"bodies\":%u,\"pairs\":%u,\"events\":%u,\"tails\":%u,"
                "\"shifted\":%u,\"nested\":%u,\"children\":%u,\"returns\":%zu,"
                "\"birth\":{\"pairs\":%u,\"active_view_cases\":%u,\"refusals\":%u,\"changes\":%u,"
                "\"faults\":%u,\"colors\":%u,\"forwarded\":%u,\"stores\":%u,\"stops\":%u}}\n",
                counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
                counts.observed, counts.suppressed, counts.replaced, counts.removed,
                counts.islands, counts.bodies, counts.pairs, counts.map_events, counts.tails, counts.shifted,
                counts.nested, counts.children, reached.size(), birth_counts.pairs,
                birth_counts.accepted, birth_counts.refused, birth_counts.switches, birth_counts.faults,
                birth_counts.colors, birth_counts.forwarded, birth_counts.stores, birth_counts.stopped);
}
