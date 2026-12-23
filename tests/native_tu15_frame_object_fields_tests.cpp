// Compiled with tools/validate_native_frame_object_fields.py. The two
// child bodies C7C20 and B7E50 are executed on both sides of the comparison.
#include "native_tu15_frame_misc_harness.hpp"
#include "gameplay/units/native_tu15_frame_object_fields.hpp"
#include "physics/runtime/native_tu15_object_tick.hpp"
#include <string_view>

namespace {
using namespace halo2;
using namespace physics_world_runtime_detail;
using frame_misc_harness::sign_extend;
using Word = std::uint32_t;
void enter(WorldState &, Word);
void leave(WorldState &);
void dispatch(WorldState &, Word, Word, bool);
#include "object_fields_fixture.inc"

using State = damage::ObservedDamageState;
using Snapshot = native_object_tick_detail::Registers<WorldState>;
constexpr Word sites[]{0x38846e, 0x21f590, 0x33b595};
constexpr Word stack = 0x60601800u, objects = 0x60603000, rows = 0x60603f00, body = 0x60605000,
               game = 0x60606000, manager = 0x60607000, active = 0x60607080, time_state = 0x60607100,
               actors = 0x60607200, records = 0x60607300;
constexpr Word none = 0xffffffffu;
enum class Policy { live, no_cursor, traced, traced2, arbitrary, stale, silent, disc, mmx };
enum class Handoff { normal, interrupt, trace, stale };
enum class Views { ordinary, none, short_view };
struct Case {
    Word seed;
    bool node, selected;
    Policy policy = Policy::live;
    Handoff handoff = Handoff::normal;
    Views views = Views::ordinary;
    Word rejected{}, fault{};
};
struct Stop { Word reason; };
struct Access {
    Word pc, address, size;
    bool write;
    bool operator==(const Access &) const = default;
};
struct Child {
    Word target, site, cursor;
    Snapshot snapshot;
    bool operator==(const Child &b) const {
        return target == b.target && site == b.site && cursor == b.cursor && snapshot.same(b.snapshot);
    }
};

struct Bank : frame_misc_harness::Memory {
    const Case &test;
    frame_misc_harness::Case initial;
    SourcePhysicsWorldRuntimeServices services;
    Word pc{}, fault{}, hardware{};
    mutable Word views{};
    bool trace{}, trace2{};
    std::vector<Word> instructions;
    mutable std::vector<Access> transfers;
    std::vector<Child> children;
    std::vector<Snapshot> snapshots;
    std::vector<SourcePhysicsContactRecordStore> stores;
    Snapshot final{};
    explicit Bank(const Case &fixture);
    void execute(bool native);
    void replace() {
        services.instruction = [this](Word address) { instructions.push_back(pc = address); };
    }
    void access(Word address, std::size_t size, bool write) const {
        transfers.push_back({pc, address, Word(size), write});
        if (transfers.size() == test.fault) throw Stop{1};
    }
    void read(Word address, std::span<std::byte> out) const override {
        access(address, out.size(), false);
        Memory::read(address, out);
    }
    void write(Word address, std::span<const std::byte> in) override {
        access(address, in.size(), true);
        Memory::write(address, in);
        // A store can change table ownership before the second lookup.
        if ((test.seed & 0x1000u) && (pc == 0xd3420 || pc == 0xd2390))
            put(rows + 3 * 12 + 8, body + 0x400);
    }
    std::optional<std::span<const std::byte>> try_read_view(Word at, std::size_t size) const noexcept override {
        if (test.views == Views::none || size > 4096 - (at & 4095u)) return {};
        const auto page = pages.find(at >> 12);
        if (page == pages.end()) return {};
        if (test.views == Views::short_view)
            return std::span(*page->second).subspan(at & 4095u, size - 1);
        ++views;
        return std::span(*page->second).subspan(at & 4095u, size);
    }
};
void enter(WorldState &s, Word target) {
    auto &bank = static_cast<Bank &>(s.memory);
    bank.children.push_back({target, 0, bank.pc, Snapshot::capture(s)});
    if (bank.test.handoff == Handoff::interrupt) throw Stop{3};
}
void leave(WorldState &s) {
    auto &bank = static_cast<Bank &>(s.memory);
    if (bank.test.handoff == Handoff::trace) bank.trace = true;
    if (bank.test.handoff == Handoff::stale) bank.replace();
}
void dispatch(WorldState &s, Word target, Word site, bool tail) {
    auto &bank = static_cast<Bank &>(s.memory);
    if (tail || site != 0xc6bda) throw std::runtime_error("unexpected timer callback");
    bank.children.push_back({target, site, bank.pc, Snapshot::capture(s)});
    throw Stop{4}; // compare the complete timer service handoff
}

Bank::Bank(const Case &fixture) : test(fixture) {
    std::mt19937 random(test.seed);
    std::mt19937_64 fp(test.seed);
    frame_misc_harness::random_abi(random, initial, stack);
    const auto bits = [&] { return Word(random()); };
    const auto number = [&] {
        return (bits() & 3u) ? frame_misc_harness::special_float(fp) : bits();
    };
    const Word mode = test.seed % 12;
    const bool disc = test.policy == Policy::disc;
    put(stack, 0x171234u);
    put(stack + 4, mode <= 4 ? 0x3f000000u : number());
    put(stack + 8, mode == 0 ? 0u : mode == 1 ? 0x80000000u : number());
    if (test.node) {
        const Word source = (test.seed & 0x100u) ? body - 0x77 :
                            (test.seed & 0x200u) ? stack - 0x78 : body;
        initial.abi.gp[1] = source;
        put(source + 0x18, test.seed & 255u, 1);
        constexpr Word lengths[]{0, 1, 127, 128, 0x7fffffffu, 0x80000000u, none};
        put(source + 0x74, (test.seed & 8u) ? bits() : lengths[test.seed % std::size(lengths)]);
        return;
    }
    const Word unit = (test.seed & 0x200u) ? stack + 4 - 0x2b8 :
                      (test.seed & 0x100u) ? body - 0x2b9 : body;
    initial.abi.gp[0] = (bits() & 0xffff0000u) | 3u;
    put(disc ? 0x4e78d0 : 0x4ecbd0, objects);
    put(objects + 0x44, rows);
    put(rows + 3 * 12 + 8, unit);
    put(unit + 0xd4, mode % 3 == 0 ? none : 0x79400002);
    put(body + 0x400 + 0xd4, 0x79400003);
    put(unit + 0x134, mode <= 2 ? 8 : bits());
    put(unit + 0x2b0, mode <= 2 ? 0x3e000000 : number());
    put(unit + 0x2b8, mode <= 2 ? 0x3f800000 : number());
    put(unit + 0x2bc, mode == 3 ? 2 : mode == 4 ? 1 : 0, 1);
    put(unit + 0x13c, mode == 4 ? 0 : none);
    put(disc ? 0x465048 : 0x46a0e8, 0);
    put(disc ? 0x465090 : 0x46a130, 0x3e800000);
    put(disc ? 0x46508c : 0x46a12c, 0x3d4ccccd);
    put(disc ? 0x465070 : 0x46a110, 0x41200000);
    put(disc ? 0x4650d8 : 0x46a178, 0x3dcccccd);
    put(disc ? 0x4f01f4 : 0x4f54f4, actors);
    put(actors + 0x44, records);
    put(records + 0x88, 1, 1);
    put(disc ? 0x518444 : 0x51df54, time_state);
    put(time_state + 2, 30, 2);
    put(disc ? 0x4d6d44 : 0x4dc04c, game);
    put(game + 8, mode < 6 ? 4 : bits() % 6u);
    put(game + 4, manager);
    put(manager + 0x20a4, active);
    for (Word index : {2u, 3u}) {
        put(active + 0x44 + index * 8, 4, 1);
        put(manager + 0x2098 + 0x14 + 36 * index + 12, bits() & ~0x800000u);
    }
}

void Bank::execute(bool native) {
    const bool plain = test.policy == Policy::no_cursor;
    trace = test.policy == Policy::traced;
    trace2 = test.policy == Policy::traced2;
    services.instruction = [this, plain](Word site) {
        pc = site;
        if (trace || trace2 || plain) instructions.push_back(pc);
    };
    if (!plain) services.instruction_cursor = {&pc, &trace, &trace2, sites, std::this_thread::get_id(),
                                              &services.instruction.target_type(), true, test.policy != Policy::arbitrary};
    State *live{};
    SourcePhysicsContactRecordObserver observe = [&](const SourcePhysicsContactRecordStore &record) {
        stores.push_back(record);
        snapshots.push_back(Snapshot::capture(*live));
        if (stores.size() == test.rejected) throw Stop{2};
    };
    if (test.policy == Policy::silent) {
        services.instruction = {};
        observe = {};
    }
    const auto image = test.policy == Policy::disc ? SourcePhysicsContactImage::MapPack11 :
                                                     SourcePhysicsContactImage::TitleUpdate15;
    State s{*this, observe, services, image};
    s.selected_observation_pcs = test.selected;
    s.load(initial.abi);
    live = &s;
    if (test.policy == Policy::stale) replace();
    if (test.policy == Policy::mmx) s.begin_mmx();
    const auto previous = _mm_getcsr();
    std::uint16_t control;
    asm volatile("fnstcw %0" : "=m"(control));
    const auto requested = initial.abi.floating_point->x87_control_word;
    asm volatile("fnclex\n\tfldcw %0" :: "m"(requested));
    _mm_setcsr(initial.mxcsr);
    try {
        if (test.node) (native ? combat::native : combat::original)(s);
        else (native ? damage::native : damage::original)(s);
    } catch (const Stop &stop) {
        fault = stop.reason;
    }
    final = Snapshot::capture(s);
    hardware = source_x87_exception_flags();
    asm volatile("fnclex\n\tfldcw %0" :: "m"(control));
    _mm_setcsr(previous);
}

struct Totals {
    Word compared{}, interrupted{}, rejected{}, callbacks{}, resumes{}, tails{}, transitions{},
         timer_services{}, snapshots{}, views{}, stores{}, fallback{};
} total;
struct Size { Word accesses, stores; };

Size compare(const Case &test) {
    Bank a(test), b(test);
    a.execute(false);
    b.execute(true);
    const auto mismatch = [&](const char *what) {
        std::fprintf(stderr, "mismatch %s seed=%u node=%d selected=%d mode=%d views=%d reject=%u fault=%u "
                     "pc=%x/%x stores=%zu/%zu outcome=%u/%u flags=%x/%x mxcsr=%x/%x\n",
                     what, test.seed, test.node, test.selected, int(test.policy), int(test.views), test.rejected,
                     test.fault, a.pc, b.pc, a.stores.size(), b.stores.size(), a.fault, b.fault,
                     a.final.flags.bits(), b.final.flags.bits(), a.final.mxcsr, b.final.mxcsr);
        std::exit(1);
    };
    if (a.stores != b.stores) mismatch("stores");
    if (a.instructions != b.instructions) mismatch("trace");
    if (a.children != b.children) mismatch("child");
    if (a.pc != b.pc || a.fault != b.fault ||
        (test.fault && a.fault != 1) || (test.rejected && a.fault != 2)) mismatch("cursor");
    if (test.views != Views::ordinary && a.transfers != b.transfers) mismatch("access order");
    if (!a.same(b)) mismatch("memory");
    if (!a.final.same(b.final) || a.hardware != b.hardware) mismatch("registers");
    if (a.snapshots.size() != b.snapshots.size()) mismatch("observer count");
    for (std::size_t i = 0; i != a.snapshots.size(); ++i)
        if (!a.snapshots[i].same(b.snapshots[i])) mismatch("observer registers");
    const bool allowed = !native_frame_object_fields::disabled() &&
                         (test.policy == Policy::live || test.policy == Policy::silent);
    if (test.views == Views::ordinary && (b.views != 0) != allowed) mismatch("admission");
    ++total.compared;
    total.snapshots += b.snapshots.size();
    total.stores += b.stores.size();
    total.views += b.views;
    total.fallback += !allowed;
    total.interrupted += b.fault == 1;
    total.rejected += b.fault == 2;
    total.callbacks += b.fault == 3;
    total.timer_services += b.fault == 4;
    if (test.handoff == Handoff::trace || test.handoff == Handoff::stale) {
        if (b.instructions.empty()) mismatch("resume");
        ++total.resumes;
    }
    for (const auto &child : b.children) {
        total.tails += child.target == 0xb6760;
        total.transitions += child.target == 0xc6aa0;
    }
    return {Word(b.transfers.size()), Word(b.stores.size())};
}
}

int main(int argc, char **argv) {
    if (argc != 3) return 2;
    const Word cases = std::stoul(argv[1]);
    const bool reference = std::string_view(argv[2]) == "reference";
    if (native_frame_object_fields::disabled() != reference) return 2;
    for (bool selected : {false, true}) {
        for (bool node : {false, true}) {
            for (Word seed = 0; seed < cases; ++seed)
                compare({seed + (selected ? 4096u : 0u), node, selected});
            for (Word seed = 0; seed < 24; ++seed) {
                Case test{seed, node, selected};
                test.views = Views::none;
                const auto sizes = compare(test);
                for (Word n = 1; n <= sizes.accesses; ++n) {
                    test.fault = n;
                    compare(test);
                }
                test.fault = 0;
                test.views = Views::short_view;
                for (Word n = 1; n <= sizes.stores; ++n) {
                    test.rejected = n;
                    compare(test);
                }
                for (auto policy : {Policy::no_cursor, Policy::traced, Policy::traced2, Policy::arbitrary,
                                    Policy::stale, Policy::silent, Policy::disc, Policy::mmx}) {
                    if ((policy == Policy::disc && node) || (policy == Policy::mmx && seed % 12 == 4)) continue;
                    compare({seed, node, selected, policy});
                }
            }
        }
        for (auto handoff : {Handoff::trace, Handoff::stale})
            compare({3, false, selected, Policy::live, handoff});
        for (Word seed : {1u, 3u})
            compare({seed, false, selected, Policy::live, Handoff::interrupt});
    }
    if (!total.timer_services || !total.tails || !total.transitions || total.resumes != 4 || total.callbacks != 4 ||
        (!reference && !total.views)) return 1;
    std::printf("{\"compared\":%u,\"interrupted\":%u,\"rejected_stores\":%u,\"child_stops\":%u,"
                "\"resumes\":%u,\"attachment_tails\":%u,\"timer_transitions\":%u,\"timer_services\":%u,"
                "\"snapshots\":%u,\"views\":%u,\"stores\":%u,\"fallback\":%u}\n",
                total.compared, total.interrupted, total.rejected, total.callbacks, total.resumes, total.tails,
                total.transitions, total.timer_services, total.snapshots, total.views, total.stores, total.fallback);
}
