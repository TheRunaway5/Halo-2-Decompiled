// Enter the real 17C140 caller and the real 17C020 selector. Only the
// component, publication and retirement callbacks are fixture boundaries.
#include "physics/runtime/native_tu15_frame_effect_event_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include <algorithm>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

namespace halo2 {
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
using Call = SourcePhysicsContactRuntimeCall;
using Store = SourcePhysicsContactRecordStore;
constexpr Word root = 0x600f0000, start = root - 32, entry = root - 68;
constexpr Word data = 0x12500000, effect = data + 0x400, definition = data + 0x800;
constexpr Word tags = data + 0xc00, events = data + 0x1000, randoms = data + 0x1c00;
constexpr Word handle = 0x80000000, unmapped = 0x70000000;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
void check(bool valid, const char *reason) {
    if (!valid) throw std::runtime_error(reason);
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

enum class Case {
    ordinary, end, loop, loop_none, repeat, primary, secondary, two_draws, nan,
    alias_return, alias_edi, alias_ebp, alias_handle, alias_event, alias_loop, alias_draw,
    component, changed_effect, changed_owner, changed_trace, changed_parent, remount,
    bad_tags, bad_effect, bad_definition, bad_rows, bad_stream, bad_scale, stop_after,
    observed, watched, late_push, late_store, guard, every_store, anchored, split, short_stack, wrong_return,
    wrong_caller, wrong_world, wrong_thread, wrong_cursor, wrong_bank, nested, unsealed,
    x87, mmx, direction, trace, alternate, stop_arg, stop_call, stop_ebx, stop_ebp,
    stop_slot, stop_esi, stop_last, stop_edi, stop_loop, stop_stream, stop_draw, count
};

Word fault(Case test) {
    switch (test) {
    case Case::bad_tags: return 0x17c023;
    case Case::bad_effect: return 0x17c02f;
    case Case::bad_definition: return 0x17c03e;
    case Case::bad_rows: return 0x17c0b8;
    case Case::bad_stream: return 0x17c0ec;
    case Case::bad_scale: return 0x17c111;
    case Case::alias_ebp: return 0x17c25c;
    case Case::stop_after: return 0x17c26b;
    case Case::stop_arg: return 0x17c256;
    case Case::stop_call: return 0x17c257;
    case Case::stop_ebx: return 0x17c029;
    case Case::stop_ebp: return 0x17c02a;
    case Case::stop_slot: return 0x17c048;
    case Case::stop_esi: return 0x17c057;
    case Case::stop_last: return 0x17c058;
    case Case::stop_edi: return 0x17c060;
    case Case::stop_loop: return 0x17c072;
    case Case::stop_stream: return 0x17c0fa;
    case Case::stop_draw: return 0x17c101;
    default: return 0;
    }
}
struct Result {
    SourceRuntimeMemory::Checkpoint memory;
    Abi abi{};
    std::vector<Abi> boundaries;
    std::vector<Store> stores;
    std::vector<Word> calls, writes, trace, pages;
    std::string failure;
    Word pc{}, other{};
    std::uint64_t routed{}, direct{}, inputs{}, returns{}, serial{}, vectors{};
};

struct Fixture {
    Case test;
    SourceRuntimeMemory bank;
    Services services;
    Observer observe;
    Result out;
    bool trace{}, trace2{}, watching{}, guarding{}, vector_case{};
    explicit Fixture(Case test, bool vector_case = false) : test(test), vector_case(vector_case) {}
    ~Fixture() {
        if (watching) source_runtime_unregister_write_observer(bank, this);
        if (guarding) source_runtime_unregister_write_guard(bank, this);
    }
    void mount(Word at, Word bytes = 4096) {
        bank.mount(at, std::vector<std::byte>(bytes), SourceRuntimeMemory::Access::ReadWrite, "effect event");
    }
    void put(Word at, Word value, unsigned bytes = 4) {
        bank.write(at, std::as_bytes(std::span(&value, 1)).first(bytes));
    }
    Word get(Word at) const {
        Word value{};
        bank.read(at, std::as_writable_bytes(std::span(&value, 1)));
        return value;
    }
    Word stream() const {
        switch (test) {
        case Case::alias_return: return entry;
        case Case::alias_edi: return entry - 24;
        case Case::alias_ebp: return entry - 16;
        case Case::alias_handle: return start + 4;
        case Case::alias_event: return events + 0x3c;
        case Case::alias_loop: return entry + 4;
        case Case::alias_draw: return entry - 4;
        case Case::bad_stream: return unmapped;
        default: return randoms;
        }
    }
    void seed() {
        if (test == Case::split) {
            const Word split = vector_case ? 32u : 64u;
            mount(root - 4096, 4096 - split);
            mount(root - split, 4096 + split);
        } else mount(root - 4096, 8192);
        mount(data, 8192);
        mount(0x4f0000);
        mount(0x4f3000);
        mount(0x4f7000);
        if (test != Case::bad_scale) {
            mount(0x46a000);
            put(0x46a160, 0x37800000);
            put(0x46a0dc, 0xbf800000);
        }
        put(root, test == Case::wrong_return ? 0x60309999 : 0x60300000);
        put(start, test == Case::wrong_caller ? 0x179d73 : 0x179d74);
        put(start + 4, handle);
        put(start + 8, 0x3f000000);
        put(0x4f720c, data);
        put(data + 0x44, effect);
        put(0x4f0414, tags);
        put(tags + 8, definition);
        const bool component = vector_case || (test >= Case::component && test <= Case::bad_definition);
        const bool loop = test == Case::loop || test == Case::loop_none || test == Case::stop_loop;
        put(effect + 2, component ? 1 : loop ? (test == Case::loop ? 11 : 0x209) : 9, 2);
        put(effect + 4, 0xdeef0000);
        put(effect + 0x5c, loop ? 3 : 0, 2);
        put(effect + 0x64, vector_case ? 0x3f800000 : 0x3f000000);
        put(definition, test == Case::secondary ? 0 : 4);
        put(definition + 4, test == Case::loop ? 2 : 0xffff, 2);
        put(definition + 0x14, test == Case::end ? 1 : 4);
        put(definition + 0x18, test == Case::bad_rows ? unmapped : events);
        put(0x4f3cd8, stream());
        put(randoms, 0x9ddae001);
        put(randoms + 4, 0xa77eb00b);
        if ((test >= Case::primary && test <= Case::alias_draw) || test == Case::bad_scale ||
            test == Case::bad_stream || test >= Case::stop_stream)
            put(events + 0x3c, test == Case::nan ? 0x7f800001 : test == Case::two_draws ? 0x3f800000 : 0x3e800000);
        if (test == Case::two_draws) put(events + 0x74, 0x3e800000);
        auto &a = out.abi;
        a.gp = {0xd2314567, 0x878a1234, 0xef872223, 0x8989ff, start, 0xee1212, 0x111555, 0x7474abab};
        a.eflags = test == Case::direction ? 0x602u : 0x202u;
        a.fs_base = 0x60310200;
        a.xmm[7] = {0xffc12345, 0x3f000000, 0x80000000, 0x00000001};
        a.floating_point = FloatingPoint{0x37f, 0x1f81};
        if (test == Case::mmx) a.active_mmx.emplace();
        a.x87_status = 0x4101;
        a.x87_depth = test == Case::x87 ? 1 : 0;
        a.x87[0] = 0.125L;
    }
    struct Required {
        Fixture *self;
        bool alternate{};
        static bool matches(const Services::RequiredOwner &fn, const void *ctx) noexcept {
            const auto *r = fn.target<Required>();
            return r && r->self == ctx && !r->alternate;
        }
        void operator()(Memory &m, const Call &call, Abi &a, const Observer &o) const {
            self->dispatch(m, call, a, o);
        }
    };
    static bool valid(const void *ctx, const Owner &owner, const Services &services) noexcept {
        const auto &f = *static_cast<const Fixture *>(ctx);
        return f.test != Case::wrong_world && owner.receipts == ctx && &services == &f.services &&
               &owner.bank == &f.bank && &owner.cursor == &f.out.pc;
    }
    static void vectors(Memory &m, Word target, Abi &a, FloatingPoint fp, const Services &s, const Observer &o) {
        const auto *required = s.required_owner.target<Required>();
        check(required && !required->alternate && !o && target == 0x17ce40 && a.gp[4] == root - 64,
              "wrong vector entry");
        check(fp.x87_control_word == 0x37f && fp.mxcsr == 0x1f80 && native_indexed_gate_transfer::Provider::current,
              "missing DeathCycle scope");
        check(!EventInput::vector_call(m, a, o, s), "recursive vector transfer");
        ++required->self->out.vectors;
        required->self->dispatch(m, {0x17c249, target, false}, a, o);
    }
    void change_binding() {
        if (test == Case::changed_owner) services.required_owner.target<Required>()->alternate = true;
        if (test == Case::changed_trace) trace2 = true;
        if (test == Case::changed_parent) put(start, 0x234521);
        if (test == Case::remount) {
            const auto bytes = bank.view(root - 4096, 8192);
            std::vector<std::byte> copy(bytes.begin(), bytes.end());
            bank.release(root - 4096);
            bank.mount(root - 4096, copy, SourceRuntimeMemory::Access::ReadWrite, "remount");
        }
    }
    void dispatch(Memory &m, const Call &call, Abi &a, const Observer &o) {
        auto &gp = a.gp;
        check(!call.tail && &m == &bank && get(gp[4]) == call.instruction + 5, "child return");
        if (call.target == 0x17c020) {
            check(call.instruction == 0x17c257 && gp[4] == entry && get(entry + 4) == gp[6], "selector argument");
            ++out.routed;
            native_weapon_effect_dispatch_tu15_run(m, call.target, a, services, o);
            return;
        }
        out.calls.insert(out.calls.end(), {call.instruction, call.target, out.pc, out.other});
        out.boundaries.push_back(a);
        check(out.boundaries.size() < 24, "runaway callback");
        gp[4] += 4;
        if (call.target == 0x17beb0) {
            gp[4] += 12;
            if (vector_case) {
                // These changes occur before the flag reload and the second CALL.
                if (test == Case::component) put(effect + 2, 9, 2);
                change_binding();
            }
        } else if (call.target == 0x17ce40) {
            if (vector_case && test == Case::stop_after) {
                a.xmm[0][0] = 0xc00100f0;
                throw std::runtime_error("vector callback stopped");
            }
            if (!vector_case) change_binding();
            if (test == Case::bad_effect) gp[6] = unmapped;
            if (test == Case::bad_definition) put(tags + 8, unmapped);
            if (test == Case::bad_tags) bank.release(0x4f0000);
            if (test == Case::changed_effect) {
                gp[6] = effect + 0x200;
                put(gp[6] + 0x5c, 1, 2);
            }
        } else if (call.target == 0x17b130) {
            check(gp[2] == get(start + 4) && gp[7] == gp[0], "publication parameters");
            if (test == Case::stop_after) {
                a.xmm[7][0] = 0xf0010012;
                throw std::runtime_error("publication stopped");
            }
            if (test != Case::repeat || out.boundaries.size() > 1) put(gp[6] + 2, 13, 2);
            else put(gp[6] + 0x5c, gp[7], 2);
        } else if (call.target == 0x17a4a0) gp[0] = 1;
        else throw std::logic_error("unexpected event child");
    }
    Result run(bool bound, bool original = false) {
        seed();
        services.instruction = [this](Word at) {
            (test == Case::wrong_cursor ? out.other : out.pc) = at;
            if (trace || trace2) out.trace.push_back(at);
        };
        services.instruction_cursor = {&out.pc, &trace, &trace2, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), !original, true};
        services.required_owner = Required{this, test == Case::alternate};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, Required::matches};
        if (test == Case::wrong_cursor) services.instruction_cursor.position = &out.other;
        if (test == Case::wrong_thread) services.instruction_cursor.executor = {};
        if (test == Case::trace) trace = true;
        if (test != Case::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (test == Case::observed) observe = [this](const Store &store) { out.stores.push_back(store); };
        if (test == Case::watched || test == Case::late_push || test == Case::late_store) {
            source_runtime_register_write_observer(bank, this, [this](Word at, std::size_t n) {
                out.writes.insert(out.writes.end(), {out.pc, at, Word(n)});
                if ((test == Case::late_push && out.pc == 0x17c151) ||
                    (test == Case::late_store && out.pc == 0x17c190)) {
                    observe = [this](const Store &store) {
                        if (store.instruction == 0x17c151)
                            check(out.abi.gp[4] == store.address, "observer saw uncommitted PUSH");
                        out.stores.push_back(store);
                    };
                }
            });
            watching = true;
        }
        if (test == Case::guard || test >= Case::stop_arg) {
            source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t n) {
                out.writes.insert(out.writes.end(), {out.pc, at, Word(n)});
                if (out.pc && out.pc == fault(test)) throw std::runtime_error("event write stopped");
            });
            guarding = true;
        }
        Serial serial(bank, Serial::Visibility::CallBoundary);
        std::optional<Serial> every;
        if (test == Case::every_store) every.emplace(bank);
        detail::SourceRuntimeDirtyPages pages(bank);
        SourceRuntimeMemory foreign;
        const Owner owner{test == Case::wrong_bank ? foreign : bank, serial, this, out.pc,
            test == Case::short_stack ? root - (vector_case ? 48u : 88u) : root - 4096, root + 4096,
            [](const void *ctx, Word, std::size_t) noexcept {
                return static_cast<const Fixture *>(ctx)->test != Case::anchored;
            }};
        const auto *stats = event_metrics();
        check(stats, "missing metrics");
        const auto calls = stats->calls, direct = stats->direct, declined = stats->declined;
        const auto inputs = stats->inputs, stores = stats->stores, returns = stats->returns;
        const auto writes = serial.load();
        const auto *v = vector_metrics();
        check(v, "missing vector metrics");
        const auto vector_calls = v->calls, vector_direct = v->direct, vector_declined = v->declined;
        {
            const FloatingPoint fp{0x37f, 0x1f80};
            std::optional<EventScope> scope, nested;
            if (bound) {
                scope.emplace(owner, services, this, valid, root, &fp, native_frame_effect_update::Binding{}, vectors);
                if (test == Case::nested) nested.emplace(owner, services, this, valid, root);
            }
            try {
                native_weapon_effect_dispatch_tu15_run(bank, 0x17c140, out.abi, services, observe);
            } catch (const std::exception &e) { out.failure = e.what(); }
        }
        check(!EventInput::Provider::current && !native_indexed_gate_transfer::Provider::current, "scope escaped");
        check(v->direct - vector_direct == out.vectors &&
              v->calls - vector_calls == out.vectors + v->declined - vector_declined, "vector accounting");
        out.serial = serial.load() - writes;
        out.direct = stats->direct - direct;
        out.inputs = stats->inputs - inputs;
        out.returns = stats->returns - returns;
        check(stats->calls - calls == out.direct + stats->declined - declined &&
              stats->stores - stores == 2 * (out.direct + out.inputs) &&
              out.inputs <= out.direct && out.returns <= out.direct, "transfer accounting");
        out.memory = bank.checkpoint();
        pages.drain([&](Word p) { out.pages.push_back(p); });
        return std::move(out);
    }
};

void compare(const Result &a, const Result &b) {
    if (a.failure != b.failure || a.memory != b.memory || a.serial != b.serial || a.pages != b.pages ||
        !same(a.abi, b.abi) || a.calls != b.calls || a.writes != b.writes || a.trace != b.trace ||
        a.stores != b.stores || a.pc != b.pc || a.other != b.other ||
        a.routed != b.direct + b.routed ||
        !std::equal(a.boundaries.begin(), a.boundaries.end(), b.boundaries.begin(), b.boundaries.end(), same)) {
        std::cerr << "PC " << std::hex << a.pc << "/" << b.pc << " serial " << a.serial << "/" << b.serial
                  << " stops " << a.failure << "/" << b.failure << "\n";
        throw std::runtime_error("different event result");
    }
}
void compare(Case test) {
    const auto original = Fixture(test).run(false, true);
    const auto routed = Fixture(test).run(false);
    const auto direct = Fixture(test).run(true);
    compare(original, routed);
    compare(routed, direct);
    const Word stop = fault(test);
    if (bool(stop) != !direct.failure.empty() || (stop && stop != direct.pc)) {
        std::cerr << "at " << std::hex << direct.pc << " " << direct.failure << "\n";
        throw std::runtime_error("unexpected stop");
    }
    if (!stop) check(direct.abi.gp[4] == start + 12, "RET 8");
    if (test == Case::bad_scale) check(direct.abi.x87_depth == 1, "lost integer before FMUL");
    if (test == Case::changed_effect) check(direct.boundaries.back().gp[7] == 2, "stale selected effect");
    if (test == Case::loop_none || test == Case::loop)
        check(direct.boundaries.back().gp[7] == (test == Case::loop ? 2 : 0), "loop slot");
    if (test == Case::alias_handle) check(direct.boundaries.back().gp[2] != handle, "stale handle");
    if (test == Case::late_push || test == Case::late_store) {
        auto full = Fixture(Case::observed).run(false, true);
        const Word site = test == Case::late_push ? 0x17c151 : 0x17c190;
        const auto first = std::find_if(full.stores.begin(), full.stores.end(),
            [site](const Store &s) { return s.instruction == site; });
        check(first != full.stores.end(), "missing observer boundary");
        first->before.clear(); // The observer was absent when the write began.
        check(std::equal(first, full.stores.end(), direct.stores.begin(), direct.stores.end()),
              "late observer lost a store or saw incorrect before bytes");
    }
    const bool disabled = reference_event() || reference("HALO2_REFERENCE_WRITE_DISPATCH") ||
        reference("HALO2_REFERENCE_WARM_SCALAR_STORE") || reference("HALO2_REFERENCE_DIRECT_WRITE_FUSION") ||
        reference("HALO2_REFERENCE_SCALAR_VECTOR_READS") || reference("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS");
    if (disabled || test >= Case::observed || test == Case::changed_owner ||
        test == Case::changed_trace || test == Case::changed_parent) {
        check(!direct.direct, "unqualified direct path");
    } else {
        check(direct.direct == (test == Case::repeat ? 2u : 1u), "missing direct event");
        check(direct.inputs == (test == Case::bad_tags ? 0u : direct.direct), "missing typed input");
        const bool interrupted = stop && stop < 0x17c140;
        check(direct.returns == (interrupted || test == Case::alias_return ? 0u : direct.direct),
              "wrong event return");
    }
}
void compare_vectors(Case test) {
    const auto original = Fixture(test, true).run(false, true);
    const auto routed = Fixture(test, true).run(false);
    const auto direct = Fixture(test, true).run(true);
    compare(original, routed);
    compare(routed, direct);
    const bool stopped = test == Case::stop_after;
    check(stopped == !direct.failure.empty() && (!stopped || direct.pc == 0x17c249), "unexpected vector stop");
    check(std::count(direct.calls.begin(), direct.calls.end(), 0x17ce40u) == (test == Case::component ? 0 : 1),
          "vector membership");
    const bool disabled = reference_event() || reference("HALO2_REFERENCE_FRAME_EFFECT_VECTOR_TRANSFER") ||
        std::getenv("HALO2_REFERENCE_FRAME_EFFECT_FIELDS") || reference("HALO2_REFERENCE_SCALAR_VECTOR_READS") ||
        reference("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS");
    const bool allowed = test == Case::ordinary || test == Case::stop_after || test == Case::remount ||
        test == Case::guard || test == Case::watched || test == Case::every_store;
    check(direct.vectors == unsigned(!disabled && allowed), "wrong vector admission");
}
} // namespace

int main() {
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    unsigned failures{}, stops{};
    for (unsigned i = 0; i < unsigned(Case::count); ++i) {
        try {
            compare(Case(i));
            stops += fault(Case(i)) != 0;
        } catch (const std::exception &e) {
            std::cerr << "event case " << std::dec << i << " failed: " << e.what() << "\n";
            ++failures;
        }
    }
    constexpr std::array vector_cases{
        Case::ordinary, Case::component, Case::stop_after, Case::changed_owner, Case::changed_trace,
        Case::changed_parent, Case::remount, Case::observed, Case::guard, Case::watched, Case::every_store,
        Case::late_push, Case::late_store, Case::anchored, Case::split, Case::short_stack, Case::wrong_return,
        Case::wrong_caller, Case::wrong_world, Case::wrong_thread, Case::wrong_cursor, Case::wrong_bank,
        Case::nested, Case::unsealed, Case::x87, Case::mmx, Case::direction, Case::trace, Case::alternate};
    for (const auto test : vector_cases) {
        try { compare_vectors(test); }
        catch (const std::exception &e) {
            std::cerr << "vector case " << std::dec << unsigned(test) << " failed: " << e.what() << "\n";
            ++failures;
        }
    }
    if (failures) return 1;
    std::cout << vector_cases.size() << " effect vector transfer cases matched across three routes\n";
    std::cout << unsigned(Case::count) << " event transfer cases matched across three routes, including "
              << stops << " interrupted exits\n";
}
