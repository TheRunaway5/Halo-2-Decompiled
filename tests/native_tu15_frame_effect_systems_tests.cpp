// Drive 179DF0, 179ED0, 17DCE0 and its recursive filter as real chained
// owners. Supply the downstream particle and definition services locally.
#include "physics/runtime/native_tu15_frame_effect_systems_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include <algorithm>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace halo2 {
// Standalone service table fixture. This binary does not link the World.
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &services) {
        services.immutable_instruction_cursor.services_ = &services;
    }
};
}

namespace {
using namespace halo2;
namespace transfer = native_frame_effect_systems;
using namespace transfer;
using Serial = SourceRuntimeWriteSerial;
using Store = SourcePhysicsContactRecordStore;
using Call = SourcePhysicsContactRuntimeCall;
constexpr Word none = ~Word{}, stack = 0x600f0020, base = stack - 0x1020, length = 0x3000;
constexpr Word top = stack - 0x7c, cursor = top + 0x14, handle = 0xaf230007;
constexpr Word pool = 0x12500000, components = pool + 0x100, locations = pool + 0x200;
constexpr Word effects = pool + 0x1000, effect = effects + 7 * 0x190, slots = pool + 0x2000;
constexpr Word nodes = pool + 0x3000, desc = pool + 0x4000, object = desc + 0x100, table = object + 0x80;
constexpr Word particle = desc + 0x200, list = desc + 0x300;
constexpr Word first = 0x8aff0001, second = 0x90200002, component = 0xe9150004, extra = 0x83100005;
constexpr Word a_node = nodes + 60u, b_node = nodes + 120u, unmapped = 0x70000000;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
enum class Case {
    no_effect, no_component, inactive, simple, multiple, chain, empty, accept_fp, reject_fp, reject_all,
    unbound, signed_mode, next_mode, next_cursor, next_component, remount, alias_node, particle_step,
    changed_owner, changed_policy, changed_trace, changed_observer, changed_state, changed_after,
    bad_pool, bad_component, bad_location, bad_record, bad_node, throw_lookup, throw_virtual, throw_particle,
    guard, mutate_handle, mutate_mode, reopen, fail_handle, fail_systems, fail_save, fail_mode, fail_cursor,
    fail_effect, fail_first, fail_publish, fail_recurse, fail_following,
    observed, watched, split, anchored, short_stack, every_store, wrong_world, wrong_memory,
    wrong_cursor, wrong_thread, unsealed, custom, nested, trace, direction, occupied, count
};
void check(bool condition, const char *why) {
    if (!condition) throw std::runtime_error(why);
}
bool guarded_cursor(Case test) {
    return test == Case::mutate_mode || test == Case::fail_publish || test == Case::reopen;
}
Word fault(Case test) {
    switch (test) {
    case Case::bad_pool: return 0x179ee0;
    case Case::bad_component: return 0x179efd;
    case Case::bad_location: return 0x17dcfe;
    case Case::bad_record: return 0x17dd03;
    case Case::bad_node: return 0x17dd08;
    case Case::throw_lookup: return 0x179f12;
    case Case::throw_virtual: return 0x179f5d;
    case Case::throw_particle: return 0x179f9b;
    case Case::fail_handle: return 0x179e50;
    case Case::fail_systems: return 0x179e51;
    case Case::fail_save: return 0x179ee3;
    case Case::fail_mode: return 0x179f81;
    case Case::fail_cursor: return 0x179f86;
    case Case::fail_effect: return 0x179f87;
    case Case::fail_first: return 0x179f88;
    case Case::fail_publish: return 0x17dd06;
    case Case::fail_recurse: return 0x17dd3c;
    case Case::fail_following: return 0x179ffc;
    default: return 0;
    }
}
bool same(const Abi &a, const Abi &b) {
    return a.gp == b.gp && a.eflags == b.eflags && a.fs_base == b.fs_base && a.xmm == b.xmm &&
           a.x87 == b.x87 && a.x87_depth == b.x87_depth && a.x87_status == b.x87_status &&
           !a.active_mmx && !b.active_mmx &&
           a.floating_point->x87_control_word == b.floating_point->x87_control_word &&
           a.floating_point->mxcsr == b.floating_point->mxcsr;
}
struct Result {
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Abi> boundaries;
    std::vector<Store> stores;
    std::vector<Word> sites, calls, writes, pages, particles;
    Abi abi{};
    std::string failure;
    Word pc{}, other{};
    std::uint64_t serial{}, direct{}, systems{}, first{}, following{}, handles{}, cursors{}, modes{}, effects{};
};

struct Fixture {
    Case test;
    SourceRuntimeMemory bank;
    Services services;
    Observer observe;
    Word pc{}, other{};
    bool trace{}, trace2{}, watching{}, guarding{}, inside{};
    Result out;
    explicit Fixture(Case test) : test(test) {}
    ~Fixture() {
        if (watching) source_runtime_unregister_write_observer(bank, this);
        if (guarding) source_runtime_unregister_write_guard(bank, this);
    }
    void put(Word at, Word value, unsigned size = 4) {
        bank.write(at, std::as_bytes(std::span(&value, 1)).first(size));
    }
    Word get(Word at) const {
        Word value{};
        bank.read(at, std::as_writable_bytes(std::span(&value, 1)));
        return value;
    }
    void mount(Word at, Word bytes) {
        bank.mount(at, std::vector<std::byte>(bytes), SourceRuntimeMemory::Access::ReadWrite, "effect systems");
    }
    void seed() {
        if (test == Case::split) {
            mount(base, stack - 20u - base);
            mount(stack - 20u, base + length - stack + 20u);
        } else mount(base, length);
        for (Word address : {0x4f7000u, 0x51d000u, 0x52d000u}) mount(address, 4096);
        mount(pool, 0x5000);
        put(stack, 0x60300000);
        put(0x4f720c, pool);
        put(pool + 0x24, 0x190);
        put(pool + 0x38, 8);
        put(pool + 0x44, effects);
        put(pool + 0x48, pool + 0x80);
        put(pool + 0x80, test == Case::no_effect ? 0 : 0x80);
        put(effect, handle >> 16u);
        put(effect + 0xfc, test == Case::no_component ? none : component);
        put(effect + 0x7c, test == Case::empty ? none : first);
        put(effect + 0x190 + 0x7c, none);
        put(0x51df74, test == Case::bad_component ? unmapped : components);
        put(components + 0x44, slots);
        for (Word n : {4u, 5u}) {
            put(slots + n * 0x54 + 0x38, test == Case::chain && n == 4 ? extra : none);
            put(slots + n * 0x54 + 0x30, test == Case::particle_step ? 0 : none);
        }
        put(0x52d71c, particle);
        put(particle + 0x44, list);
        put(list + 0xc, none);
        put(desc + 0xc, test == Case::inactive ? 0 : 1);
        const bool skip = test == Case::accept_fp || test == Case::reject_all || test == Case::fail_recurse;
        put(desc + 0x12, skip ? 1u : test == Case::signed_mode ? 0x8001u :
            test == Case::reject_fp || test == Case::unbound || test == Case::mutate_mode ||
            test == Case::alias_node ? 0u : 3u, 2);
        put(object, table);
        put(table + 0x48, 0x190010);
        put(table + 0x44, 0x190020);
        put(0x4f7208, test == Case::bad_location ? unmapped : locations);
        put(locations + 0x44, nodes);
        const bool two = test == Case::multiple || test == Case::accept_fp ||
            test == Case::next_mode || test == Case::next_cursor || test == Case::reject_fp;
        const bool fp = test == Case::reject_fp || test == Case::mutate_mode;
        put(a_node + 2, test == Case::unbound ? 0xffff : fp ? 0x8032 : 0x21, 2);
        put(a_node + 4, two ? second : none);
        put(b_node + 2, test == Case::reject_fp ? 0x22 : 0x8010, 2);
        put(b_node + 4, none);
        if (test == Case::alias_node) {
            put(locations + 0x44, cursor - 60u);
            put(cursor + 4, none);
        }
        if (test == Case::bad_record || test == Case::bad_node) {
            put(locations + 0x44, unmapped - 60u);
            if (test == Case::bad_node) { mount(unmapped + 4u, 4u); put(unmapped + 4u, none); }
        }
    }
    void watch() {
        source_runtime_register_write_observer(bank, this, [this](Word at, std::size_t n) {
            out.writes.insert(out.writes.end(), {pc, at, Word(n)});
        });
        watching = true;
    }
    void guard() {
        // For the cursor-only cases all four argument stores and the
        // iterator saves are ordinary. A callback at 17DD06 can still
        // rewrite the mode, throw, or request a trace of the suffix.
        source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t n) {
            out.writes.insert(out.writes.end(), {pc, at, Word(n)});
            if (pc && pc == fault(test)) throw std::runtime_error("write stopped");
            if (inside) return;
            inside = true;
            if (test == Case::mutate_handle && pc == 0x179ee3) put(stack - 20u, handle + 1);
            if (test == Case::mutate_mode && pc == 0x17dd06) put(top - 4u, 3u);
            if (test == Case::reopen && pc == 0x17dd06) trace2 = true;
            inside = false;
        }, guarded_cursor(test) ? cursor : 0u);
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
    void dispatch(Memory &memory, const Call &call, Abi &a, const Observer &o) {
        const Word site = call.instruction;
        const Word ret = call.tail ? 0x60300000u :
            site + (site == 0x179f5d || site == 0x179f68 ? 3u : 5u);
        check(&memory == &bank && get(a.gp[4]) == ret, "incorrect caller frame");
        check(out.boundaries.size() < 48 && out.sites.size() < 20, "unterminated effect list");
        if (call.target == 0x179ed0 || call.target == 0x17dce0) {
            out.sites.push_back(site);
            native_weapon_effect_dispatch_tu15_run(memory, call.target, a, services, o);
            return;
        }
        out.boundaries.push_back(a);
        out.calls.insert(out.calls.end(), {site, call.target, Word(call.tail)});
        for (Word at = stack - 0x100; at <= stack; at += 4) out.calls.push_back(get(at));
        if (fault(test) == site && test >= Case::throw_lookup && test <= Case::throw_particle) {
            a.gp[1] = 0xe5bb3221;
            a.eflags = 0xa53;
            a.xmm[7][1] = 0x7fc10011;
            a.x87_status ^= 0x4200;
            throw std::runtime_error("child stopped");
        }
        if (call.target == 0x16ea60) {
            native_weapon_effect_dispatch_tu15_run(memory, call.target, a, services, o);
            if (test == Case::bad_pool) put(0x4f720c, unmapped);
            return;
        }
        Word pop = 4;
        switch (call.target) {
        case 0x178070: a.gp[0] = desc; break;
        case 0x13a6b0: a.gp[0] = object; break;
        case 0x190010: a.gp[0] = 0x4ba2ac43; break;
        case 0x190020: a.gp[0] = 0x38f41256; break;
        case 0x178920:
            check(get(a.gp[4] + 4) == 0x38f41256, "lost virtual return");
            if (test == Case::changed_owner) services.required_owner = Required{this, true};
            if (test == Case::changed_policy) services.required_owner_policy.owner = nullptr;
            if (test == Case::changed_trace) trace2 = true;
            if (test == Case::changed_observer) watch();
            if (test == Case::changed_state) { a.x87_depth = 1; a.x87[0] = 0.625L; }
            if (test == Case::remount) {
                const auto data = bank.view(base, length);
                std::vector<std::byte> copy(data.begin(), data.end());
                bank.release(base);
                bank.mount(base, copy, SourceRuntimeMemory::Access::ReadWrite, "replaced effect stack");
            }
            pop = 8;
            break;
        case 0x17ba50:
            check(get(a.gp[4] + 4) == 1, "lost particle selection");
            out.particles.push_back(a.gp[3]);
            if (test == Case::next_mode) put(desc + 0x12, 0u, 2);
            if (test == Case::next_cursor) put(cursor, none);
            if (test == Case::next_component && out.particles.size() == 1) put(cursor + 4u, extra);
            if (test == Case::changed_after) services.required_owner_policy.owner = nullptr;
            pop = 8;
            break;
        case 0x251f70:
            check(a.gp[0] == list, "particle list argument changed");
            pop = 12;
            break;
        case 0x177830:
            check(call.tail && a.gp[4] == stack, "tail lost original stack");
            pop = 8;
            break;
        default: throw std::runtime_error("unexpected child");
        }
        a.gp[4] += pop;
        a.xmm[1][1] ^= site;
        a.floating_point->mxcsr |= 8u;
        a.fs_base ^= 0x11000u;
    }
    static bool valid(const void *ctx, const Owner &owner, const Services &services) noexcept {
        const auto &f = *static_cast<const Fixture *>(ctx);
        return f.test != Case::wrong_world && owner.receipts == ctx && &services == &f.services &&
               &owner.bank == &f.bank && &owner.cursor == &f.pc;
    }
    Result run(bool typed, bool original = false) {
        seed();
        services.instruction = [this](Word at) { (test == Case::wrong_cursor ? other : pc) = at; };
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
        if (test >= Case::guard && test <= Case::fail_following) guard();
        if (test != Case::unsealed) PhysicsLiveWorldTu15::seal(services);
        auto &a = out.abi;
        a.gp = {0x157f10, 0x17394, 0x2a11b, 0x83def0, stack, 0x2acfa, 0xe8110042, 0xabcde0};
        a.eflags = test == Case::direction ? 0x602u : 0x202u;
        a.fs_base = 0x60310200;
        a.floating_point = SourcePhysicsFactoryFloatingPoint{0x37f, 0x1f81};
        a.x87_status = 0x4101;
        a.x87_depth = test == Case::occupied ? 1 : 0;
        a.x87[0] = 0.125L;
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
        const auto calls = stats->calls, declined = stats->declined, direct = stats->direct, stores = stats->stores;
        const auto systems = stats->systems, first_count = stats->first, following = stats->following;
        const auto handles = stats->handles, cursors = stats->cursors, modes = stats->modes, effects = stats->effects;
        const auto writes = serial.load();
        {
            std::optional<Scope> scope, nested;
            if (typed) {
                scope.emplace(owner, services, this, valid, stack);
                if (test == Case::nested) nested.emplace(owner, services, this, valid, stack);
            }
            try { native_weapon_effect_dispatch_tu15_run(bank, 0x179df0, a, services, observe); }
            catch (const std::exception &e) { out.failure = e.what(); }
        }
        check(!Provider::current, "scope escaped");
        out.serial = serial.load() - writes;
        out.direct = stats->direct - direct;
        out.systems = stats->systems - systems;
        out.first = stats->first - first_count;
        out.following = stats->following - following;
        out.handles = stats->handles - handles;
        out.cursors = stats->cursors - cursors;
        out.modes = stats->modes - modes;
        out.effects = stats->effects - effects;
        check(out.direct == out.systems + out.first + out.following &&
              stats->calls - calls == out.direct + stats->declined - declined, "call accounting");
        check(2 * out.systems + 4 * (out.first + out.following) == stats->stores - stores, "store accounting");
        check(out.handles <= out.systems && out.effects <= out.modes && out.modes <= out.cursors &&
              out.cursors <= out.first + out.following, "argument accounting");
        out.pc = pc;
        out.other = other;
        out.memory = bank.checkpoint();
        pages.drain([&](Word page) { out.pages.push_back(page); });
        return std::move(out);
    }
};

bool disabled() {
    for (const auto *key : {"HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_WARM_SCALAR_STORE",
                            "HALO2_REFERENCE_DIRECT_WRITE_FUSION", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                            "HALO2_REFERENCE_SCALAR_VECTOR_READS"})
        if (const auto *value = std::getenv(key); value && *value) return true;
    return reference();
}

void compare_results(const Result &routed, const Result &direct) {
    if (!same(routed.abi, direct.abi) || routed.failure != direct.failure ||
        routed.memory != direct.memory || routed.serial != direct.serial || routed.pages != direct.pages ||
        routed.calls != direct.calls || routed.stores != direct.stores || routed.writes != direct.writes ||
        routed.particles != direct.particles || routed.pc != direct.pc || routed.other != direct.other ||
        !std::equal(routed.boundaries.begin(), routed.boundaries.end(), direct.boundaries.begin(),
                    direct.boundaries.end(), same)) {
        std::cerr << std::hex << "PC " << routed.pc << "/" << direct.pc << " flags " << routed.abi.eflags
                  << "/" << direct.abi.eflags << " stores " << routed.serial << "/" << direct.serial
                  << " stops " << routed.failure << "/" << direct.failure << "\n";
        throw std::runtime_error("different effect systems exit");
    }
    for (const auto site : {0x179e51u, 0x179f88u, 0x179ffcu}) {
        const auto direct_count = site == 0x179e51 ? direct.systems : site == 0x179f88 ? direct.first : direct.following;
        check(std::uint64_t(std::count(routed.sites.begin(), routed.sites.end(), site)) ==
              direct_count + std::count(direct.sites.begin(), direct.sites.end(), site), "site dispatch count");
    }
}

void compare(Case test) {
    const auto original = Fixture(test).run(false, true);
    const auto routed = Fixture(test).run(false);
    const auto direct = Fixture(test).run(true);
    compare_results(original, routed);
    compare_results(routed, direct);
    check(original.sites == routed.sites, "owner order");
    if (bool(fault(test)) != !direct.failure.empty() || (fault(test) && direct.pc != fault(test))) {
        std::cerr << "unexpected stop at " << std::hex << direct.pc << " " << direct.failure << "\n";
        throw std::runtime_error("wrong fault site");
    }
    if (test == Case::simple || test == Case::next_mode || test == Case::next_cursor ||
        test == Case::unbound || test == Case::mutate_mode || test == Case::signed_mode)
        check(direct.particles == std::vector<Word>{a_node}, "mode or cursor reload");
    if (test == Case::accept_fp || test == Case::reject_fp)
        check(direct.particles == std::vector<Word>{b_node}, "recursive node filter");
    if (test == Case::multiple)
        check(direct.particles == std::vector<Word>{a_node, b_node}, "location order");
    if (test == Case::chain || test == Case::next_component)
        check(direct.particles == std::vector<Word>{a_node, a_node}, "component reload");
    if (test == Case::inactive || test == Case::empty || test == Case::reject_all || test == Case::mutate_handle)
        check(direct.particles.empty(), "unexpected particle");
    if (test == Case::alias_node)
        check(direct.particles == std::vector<Word>{cursor}, "cursor must publish before node load");
    if (test >= Case::throw_lookup && test <= Case::throw_particle)
        check(direct.abi.gp[1] == 0xe5bb3221 && direct.abi.eflags == 0xa53 &&
              direct.abi.xmm[7][1] == 0x7fc10011, "lost child fault ABI");
    if (disabled() || test >= Case::guard || test == Case::no_effect || test == Case::no_component) {
        if (guarded_cursor(test) && !disabled() && !reference_iterator()) {
            check(!direct.systems && direct.first == 1 && direct.cursors == 1 + direct.following &&
                  !direct.modes && !direct.effects, "stale arguments after cursor callback");
            check(direct.following == (test == Case::mutate_mode ? 1u : 0u), "wrong cursor continuation");
        } else if (test == Case::split && !disabled()) check(!direct.systems, "split stack admitted");
        else check(!direct.direct, "unguarded transfer");
        return;
    }
    const bool twice = test == Case::chain || test == Case::next_component;
    check(direct.systems == (twice ? 2u : 1u), "systems transfer missing");
    if (test != Case::bad_pool) check(direct.handles == direct.systems, "handle not consumed");
    if (reference_iterator() || test == Case::inactive || (test >= Case::changed_owner && test <= Case::changed_state))
        check(!direct.first && !direct.following, "stale iterator permission");
    else if (test < Case::bad_pool || test == Case::throw_particle) {
        check(direct.first == direct.systems && direct.cursors == direct.first + direct.following, "cursor not consumed");
        const auto expected = test == Case::changed_after || test == Case::throw_particle ? 0u : direct.particles.size();
        check(direct.following == expected, "following location transfer");
        if (test == Case::accept_fp || test == Case::reject_all || test == Case::reject_fp)
            check(direct.effects == 1u && direct.modes == 1u, "recursive arguments missing");
        if (test == Case::multiple) check(direct.modes == 2, "second mode missing");
    }
}
} // namespace

int main() try {
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    unsigned failures{}, faults{};
    for (unsigned n = 0; n < unsigned(Case::count); ++n) {
        try {
            compare(Case(n));
            faults += fault(Case(n)) != 0;
        } catch (const std::exception &e) {
            std::cerr << std::dec << "effect systems case " << n << " failed: " << e.what() << "\n";
            ++failures;
        }
    }
    if (failures) return 1;
    std::cout << unsigned(Case::count) << " effect systems cases passed across all three routes, including "
              << faults << " fault sites\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
}
