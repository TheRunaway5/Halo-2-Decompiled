// Built by tools/validate_native_frame_player_commands.py. Each side uses
// the same scripted child outcomes, including caller register clobbers.
// The campaign trigger dispatch and queue service are the installed owners.
#include "physics/runtime/physics_world_runtime_internal.hpp"
#include "physics/runtime/native_tu15_frame_player_vehicle.hpp"
#include "physics/runtime/native_tu15_frame_player_phase.hpp"
#include "physics/runtime/native_tu15_frame_player_commands.hpp"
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
using Snapshot = native_object_tick_detail::Registers<WorldState>;
using Vec = std::array<Word, 4>;
constexpr Word base = 0x64000000, list = base + 0x1200, headers = base + 0x1300, bits = base + 0x1400;
constexpr Word players = base + 0x1500, objects = base + 0x1c00, unit = base + 0x2000, vehicle = base + 0x2500;
constexpr Word first = base + 0x2900, second_item = base + 0x2a00, tags = base + 0x2b00, definition = base + 0x2c00;
constexpr Word item_def = base + 0x2e00, seats = base + 0x3000, game = base + 0x3100, command = base + 0x3200;
constexpr Word globals = base + 0x3300, parameters = base + 0x3500, controls = base + 0x3600;
constexpr Word timers = base + 0x3700, context = base + 0x3800, clock_data = base + 0x3900, engine = base + 0x3a00;
constexpr Word scenario = base + 0x4700, triggers = base + 0x4a00, messages = base + 0x4b00, stack = base + 0x6a00;
constexpr Word none = ~0u, player_id = 0xf0010000, unit_id = 0xa0010001, vehicle_id = 0xb0020002;
constexpr Word primary = 0x90030003, secondary = 0x90040004, one = 0x3f800000, half = 0x3f000000;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};
enum class Observe { live, plain, first_trace, second_trace, arbitrary_store, stale, silent, other_image, mmx };
enum class Views { all, none, short_read, stack, ordinary_page, no_unit };

struct Case {
    Word entry = 0x1522e0, salt = 0x54c3a19f, csr = 0x1f80, cw = 0x27f, depth = 1;
    Word buttons{}, requests{}, left{}, right = 1, current{}, item_flags{}, action_target = secondary;
    Word local{}, player_flags{}, options{}, timer_a{}, timer_b{}, counter{}, timeout{}, grace{};
    Word mode = 2, role{}, slot_mask = 1, active = 1, age{}, clock_ticks = 0, tick_rate = 30;
    Word frames = 2, idle = 1, amount = half, period = 0x3d088889, angle = 0x42b40000;
    Word seat_flags = 0x800, target = primary, saved_target = secondary, target_age = 130, target_flags{};
    Word seat_result = 2, rows = 2, movement = one, lateral{}, speed = one, action_bias = one;
    Word vehicle_flags{}, object_state{}, unit_flags{}, selected = 1, old_selection = 1;
    Vec position{0, 0, 0, one}, other{one, 0, 0, one};
    Observe observe = Observe::live;
    Views views = Views::all;
    Word trace_after{}, replace_after{}, stop_child{}, reject_store{}, fail_access{};
    bool riding{}, missing{}, occupied{}, overwrite{}, clobber{}, far{}, replace_unit{}, change_list{};
    std::uint64_t answers{};
    bool yes(Word next) const { return answers & (std::uint64_t{1} << ((next >> 1) & 63)); }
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
    std::array<std::byte, 0x7000> data;
    std::unique_ptr<SourceDirectPageIndex> direct;
    mutable std::vector<Access> accesses;
    std::vector<SourcePhysicsContactRecordStore> writes;
    std::vector<Snapshot> observed;
    std::vector<Child> children;
    std::vector<Word> trace;
    SourcePhysicsWorldRuntimeServices services;
    bool tracing{}, second{};
    Word pc{}, failed{}, hardware{};
    mutable unsigned views{};
    Snapshot final{};

    static Word position(Word address, std::size_t size) {
        const auto end = std::uint64_t(address) + size;
        if (address >= base && end <= base + 0x7000) return address - base;
        if (address >= 0x46a000 && end <= 0x46b000) return address - 0x46a000;
        constexpr Word external[]{0x4f54f4, 0x4ecbd0, 0x4f3218, 0x51df54, 0x4ecc1c, 0x4f54f0, 0x4f63b8,
            0x4ecc20, 0x56dfa0, 0x50ebf8, 0x474c24, 0x4f9b54, 0x4f0414, 0x556e03, 0x556e08, 0x50eecc, 0x51df94};
        if (size <= 4)
            for (Word i = 0; i < std::size(external); ++i)
                if (address == external[i]) return 0x1000 + i * 4;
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
        if (test.overwrite && pc == 0x152a82) put(command + 12, test.salt);
    }
    std::optional<std::span<const std::byte>> try_read_view(Word a, std::size_t n) const noexcept override {
        if (test.views == Views::none || (test.views == Views::stack && a >= stack - 512) ||
            (test.views == Views::no_unit && a >= unit && a < first)) return {};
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

// The same direct and dispatched ABI is used for both entry routines.
// Include state-changing children to catch prefetching across a call.
void service(WorldState &s, Word target, Word site, Word cleanup) {
    auto &bank = static_cast<Bank &>(s.memory);
    const auto next = bank.peek(s.gp[4]);
    if (site && next != site + 5) throw std::logic_error("wrong dispatched return");
    bank.children.push_back({target, next - 5, next, Snapshot::capture(s)});
    const auto &test = bank.test;
    if (next == test.stop_child) throw Fault{3};
    if (target == 0xcb3d0) {
        bank.put(bank.peek(s.gp[4] + 12), vehicle_id);
        bank.put(bank.peek(s.gp[4] + 16), std::uint16_t(test.salt));
    } else if (target == 0x153e10) {
        const auto context = s.gp[7];
        bank.put(context, bank.peek(s.gp[3]));
        bank.put(context + 4, bank.peek(s.gp[3] + 4));
    } else if (target == 0xbbe00) {
        const auto &vector = next == 0x1526fa ? test.position : test.other;
        for (Word i = 0; i < 3; ++i)
            bank.put(s.gp[6] + 4 * i, i == 0 && test.far && next == 0x1526fa ? 0x41000000u : vector[i]);
    } else if (target == 0x154d00 && test.replace_unit) {
        bank.put(s.gp[6] + 0x2c, none);
    } else if (target == 0x153360 && test.change_list) {
        bank.put(list + 0x38, 1u);
        bank.put(bits, 0u);
    } else if (target == 0x111f70 && test.overwrite) {
        bank.put(command, ~test.buttons);
    } else if (target == 0x154740 && test.overwrite) {
        bank.put(command + 0x1c, std::uint16_t(test.salt));
    }
    const Word answer = target == 0xcb3d0 ? test.seat_result : Word(test.yes(next));
    s.gp[0] = target == 0xbce50 ? answer : (test.salt & 0xffff0000) | answer;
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
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    if (tail) throw std::logic_error("unexpected player tail call");
    switch (target) {
    case 0xf8320: case 0xb9390: case 0xb1e80: case 0x1a8740: case 0x11eba0: return service(s, target, site, 0);
    case 0xd8bb0: return service(s, target, site, 4);
    case 0xd8c20: case 0xb7e50: return service(s, target, site, 8);
    case 0xcb3d0: case 0x179610: return service(s, target, site, 16);
    case 0xda0d0: return service(s, target, site, 24);
    default: throw std::logic_error("unexpected player dispatch");
    }
}

#include "player_fixture.inc"

Bank::Bank(const Case &input) : test(input) {
    data.fill(std::byte{});
    if (test.views == Views::ordinary_page) {
        direct = std::make_unique<SourceDirectPageIndex>();
        auto &block = direct->blocks[base >> 22];
        block = std::make_unique<SourceDirectPageIndex::Block>();
        for (Word i = 0; i < data.size() / 4096; ++i)
            (*block)[i] = {data.data() + i * 4096, true};
        direct_pages_ = direct.get();
    }
    for (auto [at, word] : constants) put(at, word);
    put(0x4f54f4, list);
    put(0x4ecbd0, headers);
    put(0x4f3218, game);
    put(0x51df54, clock_data);
    put(0x4ecc1c, globals);
    put(0x4f54f0, context);
    put(0x4f63b8, engine);
    put(0x4ecc20, scenario);
    put(0x56dfa0, 0x1000u);
    put(0x50ebf8, timers);
    put(0x4f9b54, controls);
    put(0x4f0414, tags);
    put(0x50eecc, messages);

    put(game + 8, test.mode);
    put(game + 12, test.role);
    put(clock_data + 2, std::uint16_t(test.tick_rate));
    put(clock_data + 4, test.period);
    put(clock_data + 8, test.clock_ticks);
    put(globals + 0xf4, parameters);
    put(globals + 0x134, parameters);
    put(globals + 0x144, parameters);
    put(parameters + 0xb4, 0xf0000021u);
    put(parameters + 0x20, test.amount);
    put(parameters + 0x24, test.amount);
    put(parameters + 0x28, test.speed);
    put(parameters + 0x30, half);
    put(parameters + 0x34, test.angle);
    put(controls + 0xa2, 1u);
    put(context + 0xa6, std::uint16_t(test.age));
    put(context + 0xa8, test.saved_target);
    put(scenario + 0x130, test.rows);
    put(scenario + 0x134, triggers);
    put(scenario + 0x210, 4u);
    put(triggers + 2, std::uint16_t(3));
    put(triggers + 14, std::uint16_t(2));
    put(triggers + 18, std::uint16_t(1));

    put(list + 0x24, 0x21cu);
    put(list + 0x38, test.active);
    put(list + 0x44, players);
    put(list + 0x48, bits);
    put(bits, test.slot_mask);
    for (Word i = 0; i < 3; ++i) {
        const auto player = players + i * 0x21c;
        put(engine + 0x2c + 4 * i, unit_id);
        put(player, std::uint16_t(0xf001 + i));
        put(player + 2, std::uint8_t(test.player_flags));
        put(player + 3, std::uint8_t(test.options));
        put(player + 0x28, std::uint16_t(test.local));
        put(player + 0x2c, test.missing ? none : unit_id);
        put(player + 0x3e, std::uint8_t(test.counter));
        put(player + 0x3f, std::uint8_t(test.timer_a));
        put(player + 0x40, std::uint8_t(test.timer_b));
        put(player + 0x16c, test.timeout);
        put(player + 0x17c, std::uint16_t(test.frames));
        put(player + 0x17e, std::uint16_t(test.idle));
        put(player + 0x180, std::uint16_t(test.grace));
        put(player + 0x184, test.saved_target);
        put(player + 0x18c, test.target_age);
    }
    put(headers + 0x44, objects);
    put(objects + 12 + 8, unit);
    put(objects + 24 + 8, vehicle);
    put(objects + 36 + 8, first);
    put(objects + 48 + 8, second_item);
    put(tags + 16 + 8, definition);
    put(tags + 32 + 8, item_def);
    put(vehicle, 0xd0000001u);
    put(first, 0xd0000002u);
    put(second_item, 0xd0000002u);
    put(definition + 0x1cc, seats);
    put(seats, test.seat_flags);
    put(item_def + 0x12c, test.item_flags);
    put(unit + 4, test.unit_flags);
    put(unit + 20, test.riding ? vehicle_id : none);
    put(vehicle + 20, none);
    put(vehicle + 0x30, test.position);
    put(unit + 0x30, test.other);
    put(vehicle + 0x10a, std::uint8_t(test.vehicle_flags));
    put(vehicle + 0x348, std::uint8_t(test.vehicle_flags));
    put(vehicle + 0x248, test.occupied ? unit_id : none);
    put(unit + 0x10a, std::uint8_t(test.object_state));
    put(unit + 0x12a, std::uint16_t(0x350));
    put(unit + 0x350 + 0x1c, test.action_bias);
    put(unit + 0x1e4, test.action_bias);
    put(unit + 0x1c8, secondary);
    put(unit + 0x1fc, std::uint16_t(0));
    put(unit + 0x212, std::uint8_t(test.left));
    put(unit + 0x213, std::uint8_t(test.right));
    put(unit + 0x214, std::uint16_t(0x0100));
    put(unit + 0x216, std::uint16_t(test.current));
    put(unit + 0x218, primary);
    put(unit + 0x21c, secondary);
    put(unit + 0x238, primary);
    put(unit + 0x240, std::uint8_t(test.old_selection));
    put(command, test.buttons);
    put(command + 12, test.movement);
    put(command + 16, test.lateral);
    put(command + 28, std::uint16_t(test.requests));
    put(command + 36, std::uint16_t(test.selected));
    put(command + 48, test.action_target);
    put(command + 52, test.target);
    put(command + 56, std::uint16_t(test.salt));
    put(command + 76, std::uint8_t(test.target_flags));
    put(stack, 0x1502fcu);
    put(stack + 4, player_id);
    put(stack + 8, test.entry == 0x153f20 ? command + 40 : unit_id);
    put(stack + 12, command);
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
    s.gp = {vehicle_id, ~test.salt, test.salt, 0x6432011, stack, 0xdd58c9e7, 0x887db120, 0xd01caa72};
    s.fs_base = 0x71fef010;
    s.other_flags = 0x402;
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
        if (std::string_view(error.what()) != "Required original solver x87 stack-fault owner unavailable") throw;
        failed = 5;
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
    unsigned actions{}, seats{}, timers{}, updates{}, campaign{}, transition{}, distance{};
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
    std::fprintf(stderr, "player command mismatch %s, entry %x, case %u, flags %x, salt %x, stop %u, "
        "cursor %x/%x, faults %u/%u\n", reason, a.test.entry, counts.total, a.test.buttons, a.test.salt,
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
    if (a.trace != b.trace) mismatch("trace", a, b);
    if (!b.views && a.accesses != b.accesses) mismatch("access order", a, b);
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
    if (!expected && a.final.gp[4] != stack + (test.entry == 0x1503d0 ? 4 : test.entry == 0x153f20 ? 12 : 16))
        mismatch("caller stack", a, b);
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
        if (test.entry == 0x1503d0) ++counts.timers;
        if (test.entry == 0x153f20) ++counts.seats;
        if (test.entry == 0x1522e0) ++counts.updates;
        for (const auto &child : a.children) {
            if (test.observe == Observe::live && !test.trace_after && !test.replace_after)
                reached.try_emplace(child.next, test);
            counts.distance += child.next == 0x15270a;
            counts.actions += child.next == 0x152821;
            counts.transition += child.next == 0x15080f;
        }
        if (test.entry == 0x1503d0 && test.mode == 1 && a.peek(0x556e03)) ++counts.campaign;
    }
    return {unsigned(a.accesses.size()), unsigned(a.writes.size())};
}

void exercise(Case test, bool faults = true) {
    for (auto views : {Views::all, Views::none, Views::short_read, Views::ordinary_page, Views::stack, Views::no_unit}) {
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
    Case vehicle{.entry = 0x153f20};
    exercise(vehicle);
    vehicle.answers = ~std::uint64_t{};
    exercise(vehicle);
    Case phase{.entry = 0x1503d0};
    exercise(phase);
    phase.player_flags = 4;
    phase.options = 32;
    phase.grace = 1;
    phase.answers = ~std::uint64_t{};
    exercise(phase);
    phase.timeout = 119;
    exercise(phase);
    phase.mode = 1;
    exercise(phase);
    Case command{.buttons = 0x04000070, .requests = 0xa6, .mode = 0};
    exercise(command);
    command.answers = ~std::uint64_t{};
    exercise(command);
    command.mode = 2;
    command.riding = true;
    exercise(command);
    command.target = none;
    command.target_age = 200;
    exercise(command);
    phase = Case{.entry = 0x1503d0, .counter = 254, .timeout = 1, .grace = 1};
    phase.answers = ~std::uint64_t{};
    exercise(phase);
    phase.active = 3;
    phase.slot_mask = 5;
    phase.age = 12;
    phase.clock_ticks = 0xfffffff0;
    phase.counter = 0;
    phase.replace_unit = true;
    phase.clobber = true;
    exercise(phase);
    phase.change_list = true;
    exercise(phase);
    exercise(Case{.entry = 0x1503d0, .active = 0, .age = 12});
    exercise(Case{.entry = 0x1503d0, .local = none, .timeout = 1, .missing = true});
    check(Case{.entry = 0x1503d0, .depth = 8}, 5);
    for (Word depth = 0; depth <= 8; ++depth)
        check(Case{.entry = 0x1522e0, .depth = depth, .mode = 0}, depth > 4 ? 5 : 0);
    command = Case{.buttons = 0x04000020, .requests = 2, .riding = true};
    exercise(command);
    command.role = 4;
    exercise(command);
    command = Case{.buttons = 0x10000, .right = none, .item_flags = 8, .mode = 0};
    command.clobber = true;
    command.overwrite = true;
    command.answers = ~std::uint64_t{};
    exercise(command);
    for (Word n = 0; n < 6; ++n) check(Case{.entry = 0x153f20, .seat_result = n});
    for (Word sample : {0u, 1u, 0x80000000u, 0x7f800000u, 0x7f800001u, 0x7fc12345u, 0x7f7fffffu}) {
        command.movement = sample;
        command.lateral = sample;
        command.angle = sample;
        command.speed = sample;
        command.amount = sample;
        command.overwrite = false;
        check(command);
        vehicle.position.fill(sample);
        vehicle.other.fill(0x7fc33333u);
        check(vehicle);
    }
}

void callbacks() {
    for (auto next : continuations) {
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
    }
}

void randomized(unsigned cases) {
    std::mt19937 source{0x4ab8e531};
    const auto random = [&] { return Word(source()); };
    constexpr Word floating[]{0, 0x80000000, 1, 0x7fffff, 0x7f800000, 0x7fffffff, 0x7fc12345, 0x7f800123,
                              0xffc12345, 0xff802244, 0x40000000, 0xbf800000, one, half};
    const auto value = [&] { return (random() & 1) ? random() : floating[random() % std::size(floating)]; };
    for (unsigned i = 0; i < cases; ++i) {
        Case test{};
        switch (i % 4) {
        case 0: test.entry = 0x153f20; break;
        case 1: test.entry = 0x1503d0; break;
        default: test.entry = 0x1522e0;
        }
        test.salt = random();
        test.csr = 0x1f80 | (random() & 0xe07f);
        test.cw = 0x27f | (random() & 0xc00);
        test.buttons = random();
        test.requests = random();
        test.left = (random() & 7) == 0 ? none : 0;
        test.right = (random() & 3) ? none : 1;
        test.current = random() & 1;
        test.item_flags = random();
        test.action_target = (random() & 1) ? none : secondary;
        test.local = (random() & 7) ? random() & 1 : none;
        test.player_flags = random();
        test.options = random();
        test.timer_a = random();
        test.timer_b = random();
        test.counter = random();
        test.timeout = (random() & 1) ? random() : 1;
        test.grace = (random() & 1) ? random() : 1;
        test.mode = random() % 3;
        test.role = (random() & 7) ? 0 : 4;
        test.slot_mask = random() & 7;
        test.active = random() & 3;
        test.age = random();
        test.clock_ticks = random();
        test.tick_rate = (random() & 1) ? random() : 30;
        test.frames = random();
        test.idle = random();
        test.amount = value();
        test.period = (random() & 1) ? value() : 0x3d088889;
        test.angle = value();
        test.speed = value();
        test.seat_flags = random();
        test.target = (random() & 1) ? primary : none;
        test.saved_target = (random() & 7) ? secondary : none;
        test.target_age = random();
        test.target_flags = random();
        test.seat_result = (random() & 1) ? random() : random() & 3;
        test.rows = random() & 3;
        test.movement = value();
        test.lateral = value();
        test.action_bias = (random() & 1) ? one : value();
        test.vehicle_flags = (random() & 1) ? random() : 0;
        test.object_state = random();
        test.unit_flags = random();
        test.selected = random();
        test.old_selection = random();
        for (auto &element : test.position) element = value();
        for (auto &element : test.other) element = value();
        test.riding = (random() & 3) == 0;
        test.missing = (random() & 7) == 0;
        test.occupied = (random() & 7) == 0;
        test.overwrite = (random() & 7) == 0;
        test.clobber = (random() & 3) == 0;
        test.far = random() & 1;
        test.replace_unit = (random() & 3) == 0;
        test.change_list = (random() & 7) == 0;
        test.answers = (std::uint64_t(random()) << 32) | random();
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
    if (!counts.actions || !counts.campaign || !counts.distance || !counts.transition ||
        counts.activated != 2 * std::size(continuations) || counts.stops != std::size(continuations) ||
        !counts.rejected || (std::string_view(argv[2]) == "native" && !counts.views)) return 3;
    std::printf("{\"cases\":%u,\"faults\":%u,\"stops\":%u,\"rejected\":%u,\"views\":%u,"
                "\"activated\":%u,\"observed\":%u,\"commands\":%u,\"timers\":%u,\"vehicle\":%u,"
                "\"actions\":%u,\"distance_checks\":%u,\"transitions\":%u,\"campaign\":%u,\"returns\":%zu}\n",
                counts.total, counts.faults, counts.stops, counts.rejected, counts.views, counts.activated,
                counts.observed, counts.updates, counts.timers, counts.seats, counts.actions, counts.distance,
                counts.transition, counts.campaign, reached.size());
}
