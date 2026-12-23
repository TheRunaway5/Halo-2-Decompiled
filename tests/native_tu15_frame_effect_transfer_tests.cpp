// Compare the instruction bodies, routed kernels and bound World transfers.
// The fixture owns the particle receiver so it can interrupt at the exact
// 1778D0 entry, including before its first instruction.
#include "physics/runtime/native_tu15_frame_effect_transfer_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include <algorithm>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace halo2 {
// This standalone fixture does not link the World.
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &services) {
        services.immutable_instruction_cursor.services_ = &services;
    }
};
}

namespace {
using namespace halo2;
using namespace native_frame_effect_transfer;
using Serial = SourceRuntimeWriteSerial;
using Store = SourcePhysicsContactRecordStore;
using Call = SourcePhysicsContactRuntimeCall;
constexpr Word none = ~Word{}, stack = 0x600f0020, base = stack - 0x1020, length = 0x3000;
constexpr Word pool = 0x12500000, slots = pool + 0x1000, effects = pool + 0x2000;
constexpr Word objects = pool + 0x3000, table = objects + 0x100, object = table + 0x100;
constexpr Word effect = effects + 0x100, matrices = object + 0x400, unmapped = 0x70000000;
constexpr Word step = 0x3d088889, changed_step = 0x3c888889;
// 17BA72 gets the matrix destination after pushing the node argument.
constexpr Word selected = stack - 0x48u, matrix = selected + 0x14u;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};

void check(bool condition, const char *reason) {
    if (!condition) throw std::runtime_error(reason);
}

bool same(const Abi &a, const Abi &b) {
    return a.gp == b.gp && a.eflags == b.eflags && a.fs_base == b.fs_base && a.xmm == b.xmm &&
           a.x87 == b.x87 && a.x87_depth == b.x87_depth && a.x87_status == b.x87_status &&
           bool(a.active_mmx) == bool(b.active_mmx) &&
           (!a.active_mmx || (a.active_mmx->physical == b.active_mmx->physical &&
                              a.active_mmx->known_mask == b.active_mmx->known_mask)) &&
           a.floating_point->x87_control_word == b.floating_point->x87_control_word &&
           a.floating_point->mxcsr == b.floating_point->mxcsr;
}

struct Result {
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Abi> boundaries;
    std::vector<Store> stores;
    std::vector<Word> routed, calls, writes, pages, steps, trace;
    Abi abi{};
    std::string failure;
    Word pc{}, other{};
    std::uint64_t serial{}, tails{}, updates{}, locations{}, frame_returns{}, matrix_returns{};
};

enum class Case {
    normal, remount, changed_saves, changed_return, changed_policy, changed_trace, child_stop,
    observed, watched, every_store, guard, anchored, split, short_stack, invalid_return,
    wrong_world, wrong_memory, wrong_thread, wrong_cursor, custom, nested, unsealed, trace, mmx, x87, direction,
    // Particle walk
    empty, attached, release, free_only, next_step, next_mask, next_owner, next_watch, next_x87,
    bad_pool, bad_row, bad_step, bad_pop, release_stop, free_stop, fail_ebx, fail_ebp, fail_esi, fail_edi,
    fail_pool_save, fail_step, fail_update, fail_clear,
    // Selected matrix
    no_node, first_person, unbound, alternate, full_scope, wrong_output, overlap, bad_effect, bad_object,
    bad_source, fail_call, fail_save, fail_save_edi, fail_copy, copy_trace, changed_node, count
};
bool player(Case test) {
    return test <= Case::child_stop || test == Case::first_person || test == Case::alternate;
}
Word fault(Case test, bool location) {
    switch (test) {
    case Case::child_stop: return location ? 0x17dd73 : 0x1778a1;
    case Case::bad_pool: return 0x17784b;
    case Case::bad_row: return 0x17788a;
    case Case::bad_step: return 0x17789a;
    case Case::bad_pop: return 0x177870;
    case Case::release_stop: return 0x1778b2;
    case Case::free_stop: return 0x1778bf;
    case Case::fail_ebx: return 0x177833;
    case Case::fail_ebp: return 0x177834;
    case Case::fail_esi: return 0x177835;
    case Case::fail_edi: return 0x177836;
    case Case::fail_pool_save: return 0x17783d;
    case Case::fail_step: return 0x17789e;
    case Case::fail_update: return 0x1778a1;
    case Case::fail_clear: return 0x1778b7;
    case Case::bad_effect: return 0x17dd87;
    case Case::bad_object: return 0x17dd9a;
    case Case::bad_source: case Case::fail_copy: return 0x17ddb4;
    case Case::fail_call: return 0x17de06;
    case Case::fail_save: return 0x17dd54;
    case Case::fail_save_edi: return 0x17dd55;
    default: return 0;
    }
}

struct Fixture {
    Case test;
    bool location;
    SourceRuntimeMemory bank;
    Services services;
    Observer observe;
    FloatingPoint fp{0x27f, 0x1f80};
    Word pc{}, other{};
    bool trace{}, trace2{}, watching{}, guarding{};
    Result out;
    Fixture(Case test, bool location) : test(test), location(location) {}
    ~Fixture() {
        if (watching) source_runtime_unregister_write_observer(bank, this);
        if (guarding) source_runtime_unregister_write_guard(bank, this);
    }
    void put(Word at, Word value, unsigned bytes = 4) {
        bank.write(at, std::as_bytes(std::span(&value, 1)).first(bytes));
    }
    Word get(Word at) const {
        Word value{};
        bank.read(at, std::as_writable_bytes(std::span(&value, 1)));
        return value;
    }
    void mount(Word at, Word bytes) {
        bank.mount(at, std::vector<std::byte>(bytes), SourceRuntimeMemory::Access::ReadWrite, "effect transfer");
    }
    void seed() {
        if (test == Case::split) {
            const Word cut = location ? selected - 12u : stack - 24u;
            mount(base, cut - base);
            mount(cut, base + length - cut);
        } else mount(base, length);
        mount(pool, 0x5000);
        auto &a = out.abi;
        a.gp = {0x157f10, 0x17394, 0x2a11b, 0x83def0, stack, 0x2acfa, 0xe8110042, 0xabcde0};
        a.eflags = test == Case::direction ? 0x602u : 0x202u;
        a.fs_base = 0x60310200;
        a.xmm[2] = {0xffc12345, 0x3f000000, 0x80000000, 0x00000001};
        a.floating_point = FloatingPoint{0x37f, 0x1f81};
        a.x87_status = 0x4101;
        a.x87_depth = test == Case::x87 ? 1 : 0;
        a.x87[0] = 0.125L;
        if (test == Case::mmx) a.active_mmx.emplace();
        if (location) seed_location();
        else seed_particles();
    }
    void seed_particles() {
        mount(0x4f7000, 4096);
        mount(0x51d000, 4096);
        put(stack, test == Case::invalid_return ? 0x60300004 : 0x60300000);
        put(stack + 4, step);
        put(0x4f720c, effects);
        put(effects + 0x38, 0);
        put(0x51df74, test == Case::bad_pool ? unmapped : pool);
        put(pool + 0x24, 0x54);
        put(pool + 0x38, test == Case::empty ? 0 : 35);
        put(pool + 0x44, test == Case::bad_row ? unmapped : slots);
        put(pool + 0x48, pool + 0x80);
        put(pool + 0x80, 2);
        put(pool + 0x84, 4);
        for (Word n : {1u, 34u}) {
            const Word row = slots + n * 0x54;
            put(row, 0xe5ab - n, 2);
            put(row + 0x18, test == Case::free_only ? none : 0x8efe0002);
            put(row + 0x4c, test == Case::attached ? 0x12340001 : none);
        }
    }
    void seed_location() {
        mount(0x4ec000, 4096);
        auto &gp = out.abi.gp;
        gp[0] = test == Case::alternate ? 1 : 0;
        gp[1] = test == Case::wrong_output ? matrix + 4 : matrix;
        gp[2] = test == Case::bad_effect ? unmapped : effect;
        gp[4] = selected;
        put(selected, test == Case::invalid_return ? 0x17ba7e : 0x17ba7d);
        put(selected + 4, test == Case::no_node ? 0xffffu :
            player(test) || test == Case::unbound ? 0x8001u : 1u);
        put(effect + 0x48, 0xbabe0003);
        put(effect + 0x58, test == Case::unbound ? none : 0xdead0010);
        put(0x4ecbd0, objects);
        put(objects + 0x44, test == Case::bad_object ? unmapped : table);
        const auto target = test == Case::overlap ? matrix - 4u - 52u - 0x400u : object;
        put(table + 3 * 12 + 8, target);
        put(target + 0x116, test == Case::bad_source ? 0x6000 : 0x400, 2);
        for (Word n = 0; n < 26; ++n) put(matrices - 52 + n * 4, 0x7fc10000u + n);
        for (Word n = 0; n < 13; ++n) put(matrices + 52 + n * 4, 0x4a170000u + n);
        if (test == Case::overlap) put(matrix - 4, 0x3fa55aa5);
    }
    void watch() {
        source_runtime_register_write_observer(bank, this, [this](Word at, std::size_t n) {
            out.writes.insert(out.writes.end(), {pc, at, Word(n)});
        });
        watching = true;
    }
    void guard() {
        const bool copying = test == Case::fail_copy || test == Case::copy_trace;
        source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t n) {
            out.writes.insert(out.writes.end(), {pc, at, Word(n)});
            if (pc == fault(test, location) && pc && (test != Case::fail_copy || at == matrix + 20))
                throw std::runtime_error("write stopped");
            if (test == Case::copy_trace && at == matrix + 20) trace2 = true;
            if (test == Case::changed_node && at == selected - 8) put(selected + 4, 0x49);
        }, copying ? matrix : 0u);
        guarding = true;
    }
    struct Required {
        Fixture *self;
        bool custom{};
        static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
            const auto *value = fn.target<Required>();
            return value && value->self == ctx && !value->custom;
        }
        void operator()(Memory &memory, const Call &call, Abi &a, const Observer &o) const {
            self->dispatch(memory, call, a, o);
        }
    };
    static bool valid(const void *ctx, const Owner &owner, const Services &services) noexcept {
        const auto &f = *static_cast<const Fixture *>(ctx);
        return f.test != Case::wrong_world && owner.receipts == ctx && &services == &f.services &&
               &owner.bank == &f.bank && &owner.cursor == &f.pc;
    }
    static void particle(Memory &memory, Word target, Abi &a, FloatingPoint controls,
                         const Services &services, const Observer &o) {
        const auto *required = services.required_owner.target<Required>();
        check(required && !required->custom && &memory == &required->self->bank && !o, "wrong receiver");
        auto &f = *required->self;
        check(target == 0x1778d0 && &services == &f.services && controls.mxcsr == f.fp.mxcsr &&
              controls.x87_control_word == f.fp.x87_control_word, "wrong update controls");
        f.child({0x1778a1, target, false}, a);
    }
    void dispatch(Memory &memory, const Call &call, Abi &a, const Observer &o) {
        check(&memory == &bank, "foreign bank");
        if (call.target == 0x16ea60 || call.target == 0x177830 || call.target == 0x17dd50) {
            if (call.target == 0x177830)
                check(call.tail && call.instruction == 0x179ec8 && a.gp[4] == stack, "bad tail");
            if (call.target == 0x17dd50)
                check(!call.tail && call.instruction == 0x17de06 && get(a.gp[4]) == 0x17de0b, "bad matrix call");
            if (call.target != 0x16ea60) out.routed.push_back(call.instruction);
            native_weapon_effect_dispatch_tu15_run(memory, call.target, a, services, o);
            return;
        }
        if (call.target == 0x1778d0) out.routed.push_back(call.instruction);
        child(call, a);
    }
    void child(const Call &call, Abi &a) {
        auto &gp = a.gp;
        const Word site = call.instruction;
        check(!call.tail && get(gp[4]) == site + 5 && out.boundaries.size() < 12, "bad child frame");
        out.boundaries.push_back(a);
        out.calls.insert(out.calls.end(), {site, call.target, pc, other});
        for (Word at = stack - 0x80; at <= stack + 4; at += 4) out.calls.push_back(get(at));
        const bool update = call.target == 0x1778d0;
        const bool copy = call.target == 0x1693ab;
        Word pop = 4;
        if (update) {
            const Word delta = get(gp[4] + 4);
            check(site == 0x1778a1 && gp[4] == stack - 40 && gp[2] == delta && gp[1] == gp[3] &&
                  gp[3] == slots + gp[5] * 0x54, "update arguments");
            out.steps.push_back(delta);
            gp[0] = test == Case::release || test == Case::free_only || test == Case::release_stop ||
                    test == Case::free_stop || test == Case::fail_clear ? 0x100u : 0x80000081u;
            pop += 4;
        } else if (copy) {
            check(site == 0x17dd73 && get(gp[4] + 4) == 0xbabe0003 && get(gp[4] + 8) == 1 &&
                  get(gp[4] + 12) == matrix, "first-person arguments");
            pop += 12;
        } else if (call.target == 0x169376) {
            check(site == 0x17ddef, "alternate selection");
            gp[0] = matrices;
            pop += 8;
        } else if (call.target == 0x17de10) {
            check(site == 0x1778b2 && gp[7] == 0x8efe0002, "release argument");
        } else if (call.target == 0x177020) {
            check(site == 0x1778bf && get(gp[4] + 4) == gp[6] && get(gp[3] + 0x18) == none,
                  "free before release");
            pop += 4;
        } else throw std::runtime_error("unexpected child");

        gp[1] = 0xdeadbeef;
        a.eflags = 0xa53;
        a.xmm[7][1] ^= site;
        a.x87_status ^= 0x4200;
        a.fs_base ^= 0x11000u;
        a.floating_point->mxcsr |= 8;
        if (site == fault(test, location) && (test == Case::child_stop || test == Case::release_stop ||
                                               test == Case::free_stop))
            throw std::runtime_error("child stopped");
        gp[4] += pop;
        if (copy) for (Word n = 0; n < 13; ++n) put(matrix + n * 4, 0x5ea00000 + n);
        if (!copy && (!update || out.steps.size() != 1)) return;

        // Revoke or remount the exact state the next instruction will read.
        if (test == Case::bad_step || test == Case::remount) {
            const auto data = bank.view(base, test == Case::bad_step ? stack + 4 - base : length);
            std::vector<std::byte> copy(data.begin(), data.end());
            bank.release(base);
            bank.mount(base, copy, SourceRuntimeMemory::Access::ReadWrite, "remounted stack");
            if (test == Case::remount && update) put(stack + 4, changed_step);
        }
        if (test == Case::bad_pop) {
            put(pool + 0x38, 0);
            bank.release(base);
        }
        if (test == Case::next_step) put(stack + 4, changed_step);
        if (test == Case::next_mask) put(pool + 0x84, 0);
        if (test == Case::next_owner) services.required_owner.target<Required>()->custom = true;
        if (test == Case::next_watch) watch();
        if (test == Case::next_x87) a.x87_depth = 1;
        if (test == Case::changed_saves) {
            put(copy ? selected - 20 : stack - 32, 0xf0112345);
            put(copy ? selected - 16 : stack - 28, 0xadd00bad);
        }
        if (test == Case::changed_return) put(copy ? selected - 12 : stack, 0xf0101010);
        if (test == Case::changed_policy) services.required_owner_policy.owner = nullptr;
        if (test == Case::changed_trace) trace2 = true;
    }
    Result run(bool bound, bool original = false) {
        seed();
        services.instruction = [this](Word at) {
            (test == Case::wrong_cursor ? other : pc) = at;
            if (trace || trace2) out.trace.push_back(at);
        };
        services.instruction_cursor = {&pc, &trace, &trace2, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), !original, true};
        services.required_owner = Required{this, test == Case::custom};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, Required::matches};
        if (test == Case::wrong_cursor) services.instruction_cursor.position = &other;
        if (test == Case::wrong_thread) services.instruction_cursor.executor = {};
        if (test == Case::trace) trace = true;
        if (test == Case::observed) observe = [this](const Store &store) { out.stores.push_back(store); };
        if (test == Case::watched) watch();
        if (test == Case::guard || (test >= Case::fail_ebx && test <= Case::fail_clear) ||
            test >= Case::fail_call) guard();
        if (test != Case::unsealed) PhysicsLiveWorldTu15::seal(services);
        Serial serial(bank, Serial::Visibility::CallBoundary);
        std::optional<Serial> every;
        if (test == Case::every_store) every.emplace(bank);
        detail::SourceRuntimeDirtyPages pages(bank);
        SourceRuntimeMemory foreign;
        const Owner owner{test == Case::wrong_memory ? foreign : bank, serial, this, pc,
            test == Case::short_stack ? stack - 24u : base, base + length,
            [](const void *ctx, Word, std::size_t) noexcept {
                return static_cast<const Fixture *>(ctx)->test != Case::anchored;
            }};
        const auto *stats = metrics();
        check(stats, "metrics absent");
        const auto calls = stats->calls, direct = stats->direct, declined = stats->declined;
        const auto tails = stats->tails, updates = stats->updates, locations = stats->locations;
        const auto steps = stats->steps, stores = stats->stores;
        const auto frame_returns = stats->frame_returns, matrix_returns = stats->matrix_returns;
        const auto writes = serial.load();
        {
            std::optional<Scope> scope, nested;
            if (bound) {
                if (location && test != Case::full_scope) scope.emplace(owner, services, this, valid);
                else scope.emplace(owner, services, this, valid, stack, &fp, particle);
                if (test == Case::nested) nested.emplace(owner, services, this, valid);
            }
            try {
                native_weapon_effect_dispatch_tu15_run(bank, location ? 0x17ddc0 : 0x179df0,
                                                       out.abi, services, observe);
            } catch (const std::exception &e) { out.failure = e.what(); }
        }
        check(!Provider::current, "scope escaped");
        out.serial = serial.load() - writes;
        out.tails = stats->tails - tails;
        out.updates = stats->updates - updates;
        out.locations = stats->locations - locations;
        out.frame_returns = stats->frame_returns - frame_returns;
        out.matrix_returns = stats->matrix_returns - matrix_returns;
        check(stats->calls - calls == stats->direct - direct + stats->declined - declined &&
              stats->direct - direct == out.tails + out.updates + out.locations, "call accounting");
        check(stats->steps - steps == out.updates && stats->stores - stores ==
              4 * out.tails + 2 * (out.updates + out.locations), "store accounting");
        check(out.frame_returns <= out.tails && out.matrix_returns <= out.locations, "return accounting");
        out.pc = pc;
        out.other = other;
        out.memory = bank.checkpoint();
        pages.drain([&](Word page) { out.pages.push_back(page); });
        return std::move(out);
    }
};

bool disabled(bool location) {
    for (const auto *key : {"HALO2_REFERENCE_FRAME_EFFECT_TRANSFER", "HALO2_REFERENCE_WRITE_DISPATCH",
                            "HALO2_REFERENCE_WARM_SCALAR_STORE", "HALO2_REFERENCE_DIRECT_WRITE_FUSION",
                            "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS", "HALO2_REFERENCE_SCALAR_VECTOR_READS"})
        if (reference(key)) return true;
    return location ? reference_location() : reference_particles();
}

void compare_results(const Result &routed, const Result &direct) {
    if (!same(routed.abi, direct.abi) || routed.failure != direct.failure ||
        routed.memory != direct.memory || routed.serial != direct.serial || routed.pages != direct.pages ||
        routed.calls != direct.calls || routed.stores != direct.stores || routed.writes != direct.writes ||
        routed.steps != direct.steps || routed.pc != direct.pc || routed.other != direct.other ||
        routed.trace != direct.trace ||
        !std::equal(routed.boundaries.begin(), routed.boundaries.end(), direct.boundaries.begin(),
                    direct.boundaries.end(), same)) {
        std::cerr << std::hex << "PC " << routed.pc << "/" << direct.pc << " flags " << routed.abi.eflags
                  << "/" << direct.abi.eflags << " writes " << routed.serial << "/" << direct.serial
                  << " stops " << routed.failure << "/" << direct.failure << "\n";
        throw std::runtime_error("different transfer result");
    }
    for (const Word site : {0x179ec8u, 0x1778a1u, 0x17de06u}) {
        const auto count = site == 0x179ec8 ? direct.tails : site == 0x1778a1 ? direct.updates : direct.locations;
        check(std::uint64_t(std::count(routed.routed.begin(), routed.routed.end(), site)) ==
              count + std::count(direct.routed.begin(), direct.routed.end(), site), "site dispatch count");
    }
}

void compare(Case test, bool location) {
    const auto original = Fixture(test, location).run(false, true);
    const auto routed = Fixture(test, location).run(false);
    const auto direct = Fixture(test, location).run(true);
    compare_results(original, routed);
    compare_results(routed, direct);
    check(original.routed == routed.routed, "owner order");
    const Word stop = fault(test, location);
    if (bool(stop) != !direct.failure.empty() || (stop && direct.pc != stop)) {
        std::cerr << "unexpected stop at " << std::hex << direct.pc << " " << direct.failure << "\n";
        throw std::runtime_error("wrong fault site");
    }
    if (!stop) check(direct.abi.gp[4] == (location ? selected : stack) + 8, "stack not restored");
    if (test == Case::child_stop || test == Case::release_stop || test == Case::free_stop)
        check(direct.abi.gp[1] == 0xdeadbeef && direct.abi.eflags == 0xa53 &&
              direct.abi.xmm[7][1] != 0, "child fault state lost");
    if (!location && (test == Case::next_step || test == Case::remount))
        check(direct.steps == std::vector<Word>{step, changed_step}, "step not reloaded");
    if (!location && test == Case::changed_saves)
        check(direct.abi.gp[7] == 0xf0112345 && direct.abi.gp[6] == 0xadd00bad, "stale saves");
    if (test == Case::changed_trace || test == Case::copy_trace)
        check(!direct.trace.empty() && direct.trace.front() == (!location ? 0x1778a6u :
            test == Case::copy_trace ? 0x17ddb4u : 0x17dd78u), "lost continuation");
    const bool refuse = disabled(location) || (test >= Case::observed && test <= Case::direction) ||
        (test >= Case::fail_ebx && test <= Case::fail_clear) || (test >= Case::fail_call &&
         test != Case::copy_trace && test != Case::fail_copy) || test == Case::wrong_output ||
        test == Case::alternate;
    if (refuse) {
        check(!direct.tails && !direct.updates && !direct.locations, "unqualified transfer");
        return;
    }
    const bool invalidated = test == Case::changed_return || test == Case::changed_policy ||
                             test == Case::changed_trace;
    if (location) {
        check(direct.locations == 1 && !direct.tails && !direct.updates, "matrix transfer missing");
        check(direct.matrix_returns == (!stop && !invalidated && test != Case::copy_trace),
              "matrix return admission");
    } else {
        check(direct.tails == 1 && !direct.locations, "particle tail missing");
        const bool revoked = invalidated || test == Case::next_owner || test == Case::next_x87;
        const bool one = revoked || test == Case::next_watch || test == Case::next_mask || stop;
        const bool none = test == Case::empty || test == Case::attached || test == Case::bad_pool ||
                          test == Case::bad_row;
        check(direct.updates == (none ? 0u : one ? 1u : 2u), "update transfer count");
        check(direct.frame_returns == (!stop && !revoked), "particle return admission");
    }
}
} // namespace

int main() try {
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    unsigned failures{}, cases{}, faults{};
    for (unsigned n = 0; n < unsigned(Case::count); ++n) {
        const auto test = Case(n);
        for (const bool location : {false, true}) {
            if (test >= Case::empty && location != (test >= Case::no_node)) continue;
            try {
                compare(test, location);
                ++cases;
                faults += fault(test, location) != 0;
            } catch (const std::exception &e) {
                std::cerr << (location ? "matrix" : "particle") << " case " << std::dec << n
                          << " failed: " << e.what() << "\n";
                ++failures;
            }
        }
    }
    if (failures) return 1;
    std::cout << cases << " effect transfer cases matched across three routes, including "
              << faults << " interrupted exits\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
}
