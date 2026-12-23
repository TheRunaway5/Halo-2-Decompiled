// Exercise the prepared CombatAction and DeathCycle owners and the native
// weapon event entry through the retained instruction, routed and typed paths.
#include "physics/runtime/native_tu15_frame_effect_update_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/death_cycle_runtime_tu15.hpp"
#include "halo2/source_combat_action_tu15.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include "halo2/source_first_person_action_tu15.hpp"
#include "halo2/source_projectile_effect_observer.hpp"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

// Standalone test binary. The real World is not linked. This is the same
// immutable table fixture as the portal and contrail owner comparisons.
namespace halo2 {
class PhysicsLiveWorldTu15 {
public:
    static void seal(SourcePhysicsContactRuntimeServices &services) {
        services.immutable_instruction_cursor.services_ = &services;
    }
};

// The two prepared dispatchers also own unrelated projectile and first-person
// entries. Fail outside the exception comparisons if the effect walk reaches
// one. Linking their observers would bring in the production World.
[[noreturn]] static void unexpected_observer(const char *name) {
    std::cerr << "179CD0 entered unrelated observer " << name << '\n';
    std::abort();
}
SourceProjectileUpdateScope::SourceProjectileUpdateScope(SourcePhysicsContactMemory &, std::uint32_t) {
    unexpected_observer("projectile update");
}
SourceProjectileUpdateScope::~SourceProjectileUpdateScope() = default;
std::optional<SourceProjectileContactCapture> source_begin_projectile_contact_effect_tu15(
        SourcePhysicsContactMemory &, std::uint32_t, std::uint32_t, std::uint32_t) {
    unexpected_observer("projectile contact");
}
void source_complete_projectile_contact_effect_tu15(
        SourcePhysicsContactMemory &, const SourceProjectileContactCapture &, std::uint32_t) {
    unexpected_observer("projectile completion");
}
void SourceFirstPersonActionObserverTu15::entry(
        const SourcePhysicsContactMemory &, const SourcePhysicsWorldRuntimeAbi &,
        const SourcePhysicsWorldRuntimeServices &) {
    unexpected_observer("first-person action");
}
}

namespace {
using namespace halo2;
namespace transfer = native_frame_effect_update;
using Word = transfer::Word;
using Services = transfer::Services;
using Observer = SourcePhysicsContactRecordObserver;
using Store = SourcePhysicsContactRecordStore;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Serial = SourceRuntimeWriteSerial;
constexpr Word stack = 0x600f0020, base = 0x600ef000, length = 0x3000;
constexpr Word pool = 0x10000000, records = pool + 0x1000, tags = pool + 0x3000;
constexpr Word row = records + 7 * 0x190, next = row + 0x190;
constexpr Word time_globals = pool + 0x80, bits = pool + 0x100, definition = tags + 0x100;
constexpr Word none = 0xffffffffu, handle = 0xa7230007u, replacement = 0xb3190008u;
constexpr Word step = 0x3e000000u, new_step = 0xbf800000u;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
void check(bool ok, const char *why) {
    if (!ok) throw std::runtime_error(why);
}
enum class Case {
    plain, paused, two, empty, live, negative, s_nan, nested, remap, late_fault, throw_event,
    follow, throw_follow, rebound, relocated, changed_owner, changed_policy, changed_trace,
    occupied_after, observe_after, changed_time, throw_gate, gate, throw_position, bad_position,
    retire, bad_tag, bad_interval, redirected, shifted_return, shifted_stack, reset_index, other_array,
    observer, watched, guard, alter_arguments, fail_handle, fail_follow, fail_activity,
    fail_time, fail_event_arg, fail_event, fail_save, split, missing_save,
    short_stack, alternate, direction, occupied_x87, every_store, anchored, wrong_executor,
    wrong_world, wrong_memory, first_trace, second_trace, fake_cursor, unsealed, detached, count
};
constexpr bool redirected(Case test) {
    return test >= Case::redirected && test <= Case::other_array;
}
// Pin each rejected prefix to the TU1.5 memory instruction or CALL. Two
// equal failures at an earlier access would otherwise pass the comparison.
constexpr Word fault_site(Case test) {
    switch (test) {
    case Case::fail_handle: return 0x179d17;
    case Case::fail_follow: return 0x179d18;
    case Case::fail_activity: return 0x179d21;
    case Case::fail_time: return 0x179d6d;
    case Case::fail_event_arg: return 0x179d6e;
    case Case::fail_event: return 0x179d6f;
    case Case::fail_save: return 0x17c152;
    case Case::missing_save: return 0x17c376;
    case Case::bad_tag: return 0x17c3a4;
    case Case::bad_interval: return 0x17c29c;
    case Case::late_fault: return 0x17c265;
    case Case::throw_follow: return 0x17c3b7;
    case Case::throw_event: return 0x17c239;
    case Case::throw_position: return 0x17c637;
    case Case::throw_gate: return 0x17c5ff;
    case Case::bad_position: return 0x17c61e;
    default: return 0;
    }
}

struct Result {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> calls, writes, pages, outer, arguments, children;
    std::vector<Store> stores;
    Word pc{}, other{};
    std::uint64_t serial{}, direct{}, declined{}, follow{}, activity{}, advance{}, handles{}, steps{};
    std::string failure;
};
bool same(const Abi &a, const Abi &b) {
    return a.gp == b.gp && a.xmm == b.xmm && a.eflags == b.eflags && a.fs_base == b.fs_base &&
           a.x87 == b.x87 && a.x87_depth == b.x87_depth && a.x87_status == b.x87_status &&
           !a.active_mmx && !b.active_mmx &&
           a.floating_point->x87_control_word == b.floating_point->x87_control_word &&
           a.floating_point->mxcsr == b.floating_point->mxcsr;
}

struct Fixture {
    Case test;
    SourceRuntimeMemory bank;
    Services services;
    Observer observe;
    Word pc{}, other{};
    bool trace{}, trace2{}, guarded{}, watched{}, inside{};
    Result out;
    explicit Fixture(Case test) : test(test) {}
    ~Fixture() {
        if (guarded) source_runtime_unregister_write_guard(bank, this);
        if (watched) source_runtime_unregister_write_observer(bank, &out);
    }
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    Word get(Word at) const { return physics_step_detail::r(bank, at, 4); }
    void mount(Word at, Word bytes) {
        bank.mount(at, std::vector<std::byte>(bytes), SourceRuntimeMemory::Access::ReadWrite, "effect update");
    }
    void seed() {
        if (test == Case::split || test == Case::missing_save) {
            const Word at = test == Case::split ? stack - 24 : stack - 36;
            mount(base, at - base);
            const Word after = at + (test == Case::missing_save ? 4u : 0u);
            mount(after, base + length - after);
        } else mount(base, length);
        for (Word addr : {0x46a000u, 0x4f0000u, 0x4f7000u, 0x51d000u}) mount(addr, 4096);
        mount(pool, 0x5000u);
        put(stack, 0x60300000u);
        put(0x46a0dc, new_step);
        put(0x51df54, time_globals);
        put(time_globals + 4, test == Case::negative ? new_step : test == Case::s_nan ? 0x7fa00031u : step);
        put(0x4f720c, pool);
        put(pool + 0x24, 0x190);
        put(pool + 0x38, 9);
        put(pool + 0x44, records);
        put(pool + 0x48, bits);
        put(bits, test == Case::empty ? 0 : test == Case::two || test == Case::other_array ? 0x180 : 0x80);
        put(0x4f0414, test == Case::bad_tag ? 0x70000000u : tags);
        put(tags + 0x18, definition);
        put(definition + 0x14, 1);
        put(stack + 28, new_step);
        const bool components = test >= Case::nested && test <= Case::throw_event;
        const bool position = components || (test >= Case::throw_gate && test <= Case::bad_position);
        const bool following = test >= Case::follow && test <= Case::changed_time;
        const bool retiring = test == Case::retire || test == Case::other_array;
        for (Word record : {row, next}) {
            const Word flags = test == Case::paused || retiring ? 0x48 : components ? 1 :
                test == Case::live || test == Case::bad_interval ? 8 : position ? 4 : 12;
            put(record, (record == row ? handle : replacement) >> 16u | (flags << 16u));
            put(record + 4, 0x35200001u);
            put(record + 0x20, position ? 13 : none);
            put(record + 0x48, following && record == row ? 0xdbd00020u : none);
            put(record + 0x60, 0);
            put(record + 0x64, components || test == Case::bad_interval ? step : 0x3f800000u);
            put(record + 0xfc, retiring ? none : 0);
        }
    }
    void watch() {
        source_runtime_register_write_observer(bank, &out, [this](Word at, std::size_t bytes) {
            out.writes.insert(out.writes.end(), {pc, at, Word(bytes)});
        });
        watched = true;
    }
    void guard() {
        source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t bytes) {
            out.writes.insert(out.writes.end(), {pc, at, Word(bytes)});
            if (test == Case::alter_arguments && !inside) {
                inside = true;
                if (pc == 0x17c37a) put(stack - 24, replacement);
                if (pc == 0x17c152) { put(stack - 28, replacement); put(stack - 24, new_step); }
                inside = false;
            }
            if (test >= Case::fail_handle && test <= Case::fail_save && pc == fault_site(test))
                throw std::runtime_error("injected write fault");
        });
        guarded = true;
    }
    void remount(bool missing) {
        const auto old = bank.view(base, length);
        std::vector<std::byte> copy(old.begin(), old.end());
        bank.release(base);
        if (!missing) {
            bank.mount(base, copy, SourceRuntimeMemory::Access::ReadWrite, "replaced stack");
            return;
        }
        constexpr Word offset = stack - 28 - base;
        bank.mount(base, std::span(copy).first(offset), SourceRuntimeMemory::Access::ReadWrite, "low");
        bank.mount(base + offset + 4, std::span(copy).subspan(offset + 4),
                   SourceRuntimeMemory::Access::ReadWrite, "high");
    }
    struct Required {
        Fixture *self;
        bool changed{};
        static bool matches(const Services::RequiredOwner &fn, const void *owner) noexcept {
            const auto *p = fn.target<Required>();
            return p && p->self == owner && !p->changed;
        }
        void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &observer) const {
            auto &f = *self;
            check(!call.tail && &memory == &f.bank, "wrong live service");
            const Word sp = abi.gp[4];
            check(f.get(sp) == call.instruction + 5, "wrong return word");
            if (call.target == 0x17c370 || call.target == 0x17c5c0 || call.target == 0x17c140) {
                f.out.outer.push_back(call.target);
                if (redirected(f.test)) {
                    f.redirect(call.target, abi);
                } else if (call.target == 0x17c140) {
                    native_weapon_effect_dispatch_tu15_run(memory, call.target, abi, f.services, observer);
                } else {
                    source_run_death_cycle_runtime_tu15(memory, call.target, abi, *abi.floating_point,
                                                        f.services, observer);
                }
                return;
            }
            f.out.children.push_back(call.target);
            f.out.calls.insert(f.out.calls.end(), {call.target, call.instruction, sp, f.get(sp),
                abi.eflags, abi.fs_base, abi.floating_point->mxcsr, abi.x87_status, abi.x87_depth});
            f.out.calls.insert(f.out.calls.end(), abi.gp.begin(), abi.gp.end());
            for (const auto &x : abi.xmm) f.out.calls.insert(f.out.calls.end(), x.begin(), x.end());
            f.child(call.target, abi);
        }
    };
    void redirect(Word target, Abi &a) {
        const Word at = a.gp[4];
        if (target == 0x17c370) {
            check(get(at + 4) == handle, "redirected follow");
            a.gp[4] += 8;
            if (test == Case::redirected) a.gp[3] = replacement;
        } else if (target == 0x17c5c0) {
            check(a.gp[3] == (test == Case::redirected ? replacement : handle), "redirected activity");
            a.gp[4] += test == Case::shifted_stack ? 36 : 4;
            if (test == Case::shifted_return) a.gp[3] = replacement;
        } else {
            out.arguments.insert(out.arguments.end(), {get(at + 4), get(at + 8)});
            a.gp[4] += 12;
            if (test == Case::reset_index) {
                a.gp[3] = none;
                put(pool + 0x38, 3);
                put(bits, 0);
            }
        }
        a.gp[0] = 0x8a314100u; // AL clear, preserve distinctive high bytes.
        a.eflags = 0x292;
        a.xmm[2][1] ^= 0x80000132u;
    }
    static void stop(Abi &a) {
        a.gp[0] = 0xf1703456u;
        a.gp[1] ^= 0xa2113319u;
        a.gp[4] -= 4;
        a.eflags = 0xa53;
        a.floating_point->mxcsr |= 0x8;
        a.x87_status = 0x6223;
        a.xmm[7][2] = 0x7fc00001;
        throw std::runtime_error("interrupted child");
    }
    void child(Word target, Abi &a) {
        if (target == 0xbcdf0u) {
            if (test == Case::throw_follow) stop(a);
            a.gp[0] = 0xadc12301u;
            a.gp[4] += 8u;
            a.xmm[3][3] = 0x7fcabe11;
            a.x87_status = 0x2125;
            a.floating_point->mxcsr |= 0x8;
            a.fs_base ^= 0x110000;
            put(row + 0x48, none);
            if (test == Case::rebound) put(stack - 36, replacement); // saved EBX of 17C370
            if (test == Case::relocated) remount(false);
            if (test == Case::changed_owner) services.required_owner = Required{this, true};
            if (test == Case::changed_policy) services.required_owner_policy.owner = nullptr;
            if (test == Case::changed_trace) trace2 = true;
            if (test == Case::changed_time) put(stack - 4, new_step);
            if (test == Case::occupied_after) { a.x87_depth = 1; a.x87[0] = 0.625L; }
            if (test == Case::observe_after) watch();
        } else if (target == 0x3eb10 || target == 0x11e780) {
            if ((test == Case::throw_gate && target == 0x3eb10) ||
                (test == Case::throw_position && target == 0x11e780)) stop(a);
            if (target == 0x3eb10) {
                if (test == Case::gate) put(row + 0x48, 0xdbd00020u);
                if (test == Case::bad_position) a.gp[7] = 0x70000000u;
            }
            a.gp[0] = 0xbccaa501u;
            a.gp[4] += 4;
            a.xmm[4][2] ^= 0x685fe304;
        } else if (target == 0x17beb0) {
            if (test == Case::throw_event) stop(a);
            check(get(a.gp[4] + 4u) == handle, "component lost current handle");
            a.gp[4] += 16;
        } else if (target == 0x17ce40) {
            a.gp[4] += 4;
        } else if (target == 0x17c020) {
            if (test == Case::remap || test == Case::late_fault) remount(test == Case::late_fault);
            if (test != Case::late_fault) put(stack - 28u, replacement);
            a.gp[4] += 8;
            a.gp[0] = 0;
        } else if (target == 0x17b130) {
            check(a.gp[2] == replacement, "17C265 must reload after the previous child");
            put(stack - 28u, 0xcb21880cu);
            put(stack - 24u, new_step);
            a.gp[4] += 4;
        } else if (target == 0x17a380) {
            if (test == Case::other_array) a.gp[5] = pool + 0x600;
            a.gp[4] += 4;
        } else throw std::logic_error("unexpected required child " + std::to_string(target));
    }
    static bool valid(const void *ctx, const transfer::Owner &owner, const Services &s) noexcept {
        const auto &f = *static_cast<const Fixture *>(ctx);
        return f.test != Case::wrong_world && &s == &f.services && owner.receipts == ctx &&
               &owner.bank == &f.bank && &owner.cursor == &f.pc;
    }
    void configure(bool original) {
        services.instruction = [this](Word at) { (test == Case::fake_cursor ? other : pc) = at; };
        services.instruction_cursor = {&pc, &trace, &trace2, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        // Require the retained instruction bodies for the caller and both
        // DeathCycle owners, plus the ordered 17C140 implementation.
        if (original) services.instruction_cursor.literal_service_sites = false;
        services.required_owner = Required{this, test == Case::alternate || redirected(test)};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, Required::matches};
        if (test == Case::wrong_executor) services.instruction_cursor.executor = {};
        if (test == Case::fake_cursor) services.instruction_cursor.position = &other;
        if (test == Case::first_trace) trace = true;
        if (test == Case::second_trace) trace2 = true;
        if (test == Case::observer) observe = [this](const Store &event) { out.stores.push_back(event); };
        if (test == Case::watched) watch();
        if (test >= Case::guard && test <= Case::fail_save) guard();
        if (test != Case::unsealed) PhysicsLiveWorldTu15::seal(services);
    }
    Abi initial() const {
        Abi a{};
        a.gp = {0x12442413, 0x33212, 0x1abcd, 0xdeadbeef, stack, 0x34322, 0xc0009462, 0xb1c332d4};
        a.fs_base = 0x60310200u;
        a.eflags = 0x202u | (test == Case::direction ? 0x400u : 0u);
        a.x87_status = 0x4101;
        a.x87_depth = test == Case::occupied_x87 ? 1 : 0;
        a.x87[0] = 0.125L;
        a.floating_point = SourcePhysicsFactoryFloatingPoint{0x37f, 0x1fa1};
        for (unsigned i = 0; i < a.xmm.size(); ++i)
            a.xmm[i] = {0x3f800000u, 0x7fc0fa00u + i, 0x80000000u, 0x40a01000u + i};
        return a;
    }
    Result run(bool typed, bool original = false) {
        seed();
        configure(original);
        auto a = initial();
        Serial serial(bank, Serial::Visibility::CallBoundary);
        std::optional<Serial> every;
        if (test == Case::every_store) every.emplace(bank);
        detail::SourceRuntimeDirtyPages pages(bank);
        SourceRuntimeMemory foreign;
        const transfer::Owner owner{test == Case::wrong_memory ? foreign : bank, serial, this, pc,
            test == Case::short_stack ? stack - 28u : base, base + length,
            [](const void *ctx, Word, std::size_t) noexcept {
                return static_cast<const Fixture *>(ctx)->test != Case::anchored;
            }};
        const auto *stats = transfer::metrics();
        check(stats, "missing metrics");
        const auto direct = stats->direct, declined = stats->declined, calls = stats->calls;
        const auto follows = stats->follow, activities = stats->activity, events = stats->advance;
        const auto handles = stats->handles, steps = stats->steps;
        const auto stores = stats->stores, arguments = stats->arguments;
        const auto writes = serial.load();
        {
            std::optional<transfer::Scope> scope, nested;
            if (typed) {
                scope.emplace(owner, services, this, valid, stack, transfer::follow, transfer::activity, transfer::advance);
                if (test == Case::detached)
                    nested.emplace(owner, services, this, valid, stack, transfer::Binding{},
                                   transfer::Binding{}, transfer::Binding{});
            }
            try {
                source_run_combat_action_tu15(bank, 0x179cd0u, a, *a.floating_point, services, observe);
            } catch (const std::exception &e) {
                out.failure = e.what();
            }
        }
        check(!transfer::Provider::current && !native_indexed_gate_transfer::Provider::current &&
              !native_object_scalar_transfer::Provider::current, "scope escaped");
        out.direct = stats->direct - direct;
        out.declined = stats->declined - declined;
        out.follow = stats->follow - follows;
        out.activity = stats->activity - activities;
        out.advance = stats->advance - events;
        out.handles = stats->handles - handles;
        out.steps = stats->steps - steps;
        check(out.direct + out.declined == stats->calls - calls, "invalid total");
        check(out.direct == out.follow + out.activity + out.advance, "incorrect direct count");
        check(2 * out.follow + out.activity + 3 * out.advance == stats->stores - stores, "incorrect pushed words");
        check(out.direct + out.advance == stats->arguments - arguments, "incorrect parameter count");
        check(out.handles == out.follow + out.advance && out.steps <= out.advance, "incorrect typed reads");
        if (test == Case::rebound) check(get(stack - 28) == replacement, "saved EBX change was lost");
        if (test == Case::changed_time) check(get(stack - 24) == new_step, "time-step slot change was lost");
        out.pc = pc;
        out.other = other;
        out.serial = serial.load() - writes;
        out.abi = a;
        out.memory = bank.checkpoint();
        pages.drain([&](Word page) { out.pages.push_back(page); });
        return std::move(out);
    }
};
bool disabled() {
    for (const char *name : {"HALO2_REFERENCE_MATRIX_LEAVES", "HALO2_VERIFY_MATRIX_LEAVES",
                             "HALO2_REFERENCE_WRITE_DISPATCH", "HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS",
                             "HALO2_REFERENCE_SCALAR_VECTOR_READS"})
        if (const char *value = std::getenv(name); value && *value) return true;
    return false;
}

void compare_results(Case test, const Result &routed, const Result &direct, const char *route) {
    if (!same(routed.abi, direct.abi) || routed.memory != direct.memory ||
        routed.pages != direct.pages || routed.serial != direct.serial || routed.stores != direct.stores ||
        routed.calls != direct.calls || routed.writes != direct.writes || routed.arguments != direct.arguments ||
        routed.pc != direct.pc || routed.other != direct.other || routed.failure != direct.failure ||
        (routed.outer.empty() && test != Case::empty && test != Case::fail_handle && test != Case::fail_follow) ||
        routed.outer.size() != direct.outer.size() + direct.direct) {
        std::cerr << route << " case " << unsigned(test) << " mismatches, required " << routed.outer.size()
                  << " direct " << direct.direct << " residual " << direct.outer.size()
                  << " PC " << std::hex << routed.pc << "/" << direct.pc << " serial "
                  << routed.serial << "/" << direct.serial << " failures "
                  << routed.failure << "/" << direct.failure << "\n";
        for (unsigned i = 0; i < 8; ++i)
            if (routed.abi.gp[i] != direct.abi.gp[i])
                std::cerr << "gp[" << i << "] " << routed.abi.gp[i] << "/" << direct.abi.gp[i] << "\n";
        throw std::runtime_error("effect transfer differed");
    }
}

void compare(Case test) {
    const auto original = Fixture(test).run(false, true);
    const auto routed = Fixture(test).run(false);
    const auto direct = Fixture(test).run(true);
    compare_results(test, routed, direct, "typed");
    compare_results(test, original, routed, "routed");
    check(original.outer == routed.outer, "effect owner order differed");
    const Word fault = fault_site(test);
    if (bool(fault) != !direct.failure.empty() || (fault && direct.pc != fault)) {
        std::cerr << "case " << unsigned(test) << " PC " << std::hex << direct.pc << " " << direct.failure << "\n";
        throw std::runtime_error("unexpected exit");
    }
    if (test >= Case::nested && test <= Case::throw_event) {
        constexpr std::array<Word, 6> expected{0x3eb10, 0x11e780, 0x17beb0, 0x17ce40, 0x17c020, 0x17b130};
        const auto count = test == Case::throw_event ? 3u : test == Case::late_fault ? 5u : 6u;
        check(std::equal(direct.children.begin(), direct.children.end(), expected.begin(),
                         expected.begin() + count), "incorrect event child sequence");
    }
    if (test == Case::gate || test == Case::bad_position)
        check(direct.children == std::vector<Word>{0x3eb10}, "visibility ignored the gate's return state");
    const bool active = !disabled() && !transfer::reference();
    if (active && test < Case::redirected && test != Case::empty) {
        check(direct.follow == (transfer::follow.enabled() ? (test == Case::two ? 2u : 1u) : 0u), "follow admission");
        if (test == Case::plain || test == Case::paused || test == Case::two) {
            const Word count = test == Case::two ? 2 : 1;
            check(direct.activity == (transfer::activity.enabled() ? count : 0u), "activity admission");
            check(direct.advance == (transfer::advance.enabled() ? count : 0u), "advance admission");
            check(direct.steps == (test == Case::paused ? 0u : direct.advance), "step read on paused event");
        }
        if (test >= Case::changed_owner && test <= Case::observe_after)
            check(!direct.activity && !direct.advance, "stale policy after callback");
        if (test == Case::retire) check(!direct.advance, "retired effect advanced");
    } else check(!direct.direct, "invalid direct admission");
    if (test == Case::shifted_return || test == Case::redirected || test == Case::shifted_stack) {
        const bool moved = test == Case::shifted_stack;
        check(direct.arguments == std::vector<Word>{moved ? handle : replacement, moved ? new_step : step},
              "179D69 or 179D6E lost post-child state");
    }
    if (test == Case::reset_index) check(direct.abi.gp[0] == 3, "NONE did not restart at index zero");
    if (test == Case::other_array) check(direct.outer.size() == 2, "destroy did not retain the new table");
    if (test == Case::rebound) check(direct.abi.gp[0] == 9, "replacement index ignored");
    if (test == Case::throw_event || test == Case::throw_follow ||
        test == Case::throw_gate || test == Case::throw_position)
        check(direct.abi.gp[0] == 0xf1703456u && direct.abi.eflags == 0xa53 &&
              direct.abi.x87_status == 0x6223 && direct.abi.xmm[7][2] == 0x7fc00001, "lost throwing child ABI");
    if (test == Case::follow)
        check(direct.abi.fs_base == (0x60310200u ^ 0x110000u) && direct.abi.xmm[3][3] == 0x7fcabe11 &&
              direct.abi.x87_status == 0x2125 && (direct.abi.floating_point->mxcsr & 8), "lost returning child ABI");
}
} // namespace

int main() try {
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    unsigned failures{}, faults{};
    for (unsigned i = 0; i < unsigned(Case::count); ++i) {
        try {
            compare(Case(i));
            faults += fault_site(Case(i)) != 0;
        } catch (const std::exception &e) {
            std::cerr << std::dec << "effect update case " << i << " failed: " << e.what() << "\n";
            ++failures;
        }
    }
    if (failures) return 1;
    std::cout << unsigned(Case::count) << " effect update cases passed across all three routes, including "
              << faults << " fault sites\n";
} catch (const std::exception &e) {
    std::cerr << e.what() << "\n";
    return 1;
}
