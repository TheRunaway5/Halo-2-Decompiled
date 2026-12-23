// 179A40 normally dispatches 17C710 across a translation-unit boundary.
// Compare that required route with the scoped binding to the very same
// prepared Lens owner. Its priority and request children are real bodies.
#include "physics/runtime/native_tu15_frame_marked_submission_kernel.hpp"
#include "rendering/shadows/native_tu15_marked_records.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/source_lens_flare_tu15.hpp"
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace halo2;
namespace transfer = native_frame_marked_submission;
namespace marked = native_marked_records_detail;
using State = transfer::State;
using Services = transfer::Services;
using Word = transfer::Word;
using Abi = SourcePhysicsWorldRuntimeAbi;
using Observer = SourcePhysicsContactRecordObserver;
using Store = SourcePhysicsContactRecordStore;
using Serial = SourceRuntimeWriteSerial;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
constexpr Word stack = 0x600f0000, base = stack - 4096, stack_size = 8192, handle_cell = stack - 20;
constexpr Word pool = 0x10000000, records = pool + 0x1000, tags = pool + 0x3000;
constexpr Word effect = records + 7 * 0x190, definition = tags + 0x100, event = tags + 0x200;
constexpr Word part = tags + 0x300, location = tags + 0x400, color = tags + 0x500, lens = tags + 0x600;
constexpr Word none = 0xffffffffu;
void check(bool ok, const char *message) {
    if (!ok) throw std::runtime_error(message);
}
enum class Case {
    empty, skipped_tag, lens, twice, rebound, remapped, shifted_child, missing_handle, missing_tags,
    missing_part, throw_child, throw_finish, changed_policy, changed_owner, changed_trace, changed_cursor,
    observer, watched, guard, alter_datum, fail_first, fail_second, fail_call, fail_save,
    split, no_save, short_stack, shifted, direction, occupied_x87, every_store, anchored, wrong_executor,
    alternate_owner, wrong_world, foreign_memory, first_trace, second_trace, fake_cursor,
    peer_scope, verified_caller, throw_scan, count
};
constexpr bool eligible(Case test) { return test <= Case::changed_cursor; }
constexpr bool repeated(Case test) { return test >= Case::changed_policy && test <= Case::changed_cursor; }
constexpr bool fault(Case test) {
    return (test >= Case::shifted_child && test <= Case::throw_finish) ||
           (test >= Case::fail_first && test <= Case::fail_save) ||
           test == Case::no_save || test == Case::throw_scan;
}
struct Result {
    Abi abi{};
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> calls, writes, pages, handles;
    std::vector<Store> observed;
    Word pc{}, other_pc{}, submitted{}, finished{};
    std::uint64_t serial{}, direct{}, declined{}, reads{}, fallback{};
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
    Word pc{}, other_pc{}, request_count{};
    bool trace{}, trace2{}, guarded{}, watched{}, inside{};
    Result out;

    explicit Fixture(Case test) : test(test) {}
    ~Fixture() {
        if (guarded) source_runtime_unregister_write_guard(bank, this);
        if (watched) source_runtime_unregister_write_observer(bank, &out);
    }
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    Word get(Word at) const { return physics_step_detail::r(bank, at, 4); }
    void mount(Word address, Word length) {
        bank.mount(address, std::vector<std::byte>(length), SourceRuntimeMemory::Access::ReadWrite, "marked");
    }
    void seed() {
        if (test == Case::split || test == Case::no_save) {
            constexpr Word save = stack - 16u - 12u - 0x98u;
            const Word at = test == Case::split ? stack - 24 : save;
            mount(base, at - base);
            const Word after = at + (test == Case::no_save ? 4u : 0u);
            mount(after, base + stack_size - after);
        } else mount(base, stack_size);
        for (Word address : {0x46a000u, 0x474000u, 0x4c6000u, 0x4f7000u}) mount(address, 4096);
        if (test != Case::missing_tags) { mount(0x4f0000, 4096); put(0x4f0414, tags); }
        mount(pool, 0x4000);
        put(stack, 0x60300000u);
        put(0x4f720c, pool);
        put(pool + 0x24, 0x190);
        put(pool + 0x38, repeated(test) ? 9 : 8);
        put(pool + 0x44, records);
        put(pool + 0x48, pool + 0x80);
        put(pool + 0x80, 0x180);
        put(0x4c66f4, none);
        put(0x4c66f8, none);
        put(0x474c2c, color);
        put(0x46a0d0, 0x3f800000u);
        put(tags + 0x18, definition);
        put(tags + 0x28, lens);
        put(definition + 0xc, 1);
        put(definition + 0x18, event);
        put(event + 0x18, test == Case::empty ? 0 : 1);
        put(event + 0x1c, test == Case::missing_part ? 0x7fff1000u : part);
        put(part + 0xc, test == Case::skipped_tag ? 0x70617274u : 0x6c656e73u);
        put(part + 0x10, 0x10000002u);
        put(lens + 0x3c, 3);
        put(location, 0xffff0000u); // negative node index
        put(location + 0xc, 0x3f800000u);
        put(location + 0x2c, 0x3f800000u);
        put(location + 0x30, 0x40000000u);
        put(location + 0x34, 0xbf800000u);
        put(location + 0x38, 0x3f000000u);
        put(color + 4, 0x3f4ccccdu);
        put(color + 8, 0x3f19999au);
        put(color + 12, 0x3ecccccdu);
        for (Word row : {effect, effect + 0x190}) {
            put(row, 0x0001a923u); // full high-bit salt and enabled
            put(row + 4, 0x10000001u);
            put(row + 0x24, 0x3f800000u);
            put(row + 0x48, none);
            put(row + 0x58, none);
            put(row + 0x60, 0x3ecccccdu);
            put(row + 0x64, 0x3f800000u);
            put(row + 0x7c, test == Case::twice ? 2 : 1);
        }
    }
    void guard() {
        source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t bytes) {
            out.writes.insert(out.writes.end(), {pc, at, Word(bytes)});
            if (test == Case::alter_datum && pc == 0x17c71c && !inside) {
                inside = true;
                put(stack - 24, effect + 0x190);
                inside = false;
            }
            if ((test == Case::fail_first && pc == 0x179abc) ||
                (test == Case::fail_second && pc == 0x179abd) ||
                (test == Case::fail_call && pc == 0x179abe) ||
                (test == Case::fail_save && pc == 0x17c71c) ||
                (test == Case::shifted_child && pc == 0x17cba3))
                throw std::runtime_error("injected write fault");
        });
        guarded = true;
    }
    void remap() {
        const auto old = bank.view(base, stack_size);
        const std::vector<std::byte> copy(old.begin(), old.end());
        bank.release(base);
        if (test == Case::remapped) {
            bank.mount(base, copy, SourceRuntimeMemory::Access::ReadWrite, "replacement");
            put(handle_cell, 0x73661234u);
        } else {
            bank.mount(base, std::span(copy).first(handle_cell - base), SourceRuntimeMemory::Access::ReadWrite, "low");
            bank.mount(handle_cell + 4u, std::span(copy).subspan(handle_cell + 4u - base),
                       SourceRuntimeMemory::Access::ReadWrite, "high");
        }
    }
    void watch() {
        source_runtime_register_write_observer(bank, &out, [this](Word at, std::size_t bytes) {
            out.writes.insert(out.writes.end(), {pc, at, Word(bytes)});
            if (pc == 0x17cba4) out.handles.push_back(get(at + 4)); // pushed by 17CBA3
        });
        watched = true;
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
            check(!call.tail && &memory == &f.bank, "unexpected service");
            const Word sp = abi.gp[4];
            if (call.target == 0x17c710u) {
                ++f.out.submitted;
                check(call.instruction == 0x179abe && f.get(sp) == 0x179ac3 &&
                      f.get(sp + 4) == abi.gp[6] && f.get(sp + 8) == abi.gp[5], "argument transport");
                source_run_lens_flare_tu15(memory, call.target, abi, *abi.floating_point, f.services, observer);
                return;
            }
            f.out.calls.insert(f.out.calls.end(), {call.target, call.instruction, sp, f.get(sp),
                                                   abi.gp[0], abi.gp[1], abi.gp[2], abi.eflags,
                                                   abi.floating_point->mxcsr, abi.x87_status});
            if (call.target == 0x16ea60u) {
                check(call.instruction == 0x179a4c && abi.gp[1] == pool, "scan");
                if (f.test == Case::throw_scan) {
                    abi.gp[2] = 0xfee10001;
                    abi.eflags = 0xa13;
                    throw std::runtime_error("injected scan fault");
                }
                abi.gp[0] = 7u;
                abi.gp[4] += 4;
            } else if (call.target == 0x17dce0u) {
                const auto cell = f.get(sp + 8);
                const auto remaining = f.get(cell);
                if (remaining) f.put(cell, remaining - 1);
                abi.gp[0] = remaining ? location : 0;
                abi.gp[4] += 16;
            } else if (call.target == 0x17f8a0u) {
                ++f.request_count;
                if (f.test == Case::rebound || f.test == Case::twice)
                    f.put(handle_cell, 0x92afcafeu + f.request_count);
                if (f.test == Case::remapped || f.test == Case::missing_handle) f.remap();
                if (f.test == Case::shifted_child) {
                    abi.gp[4] += 4;
                    f.guard();
                }
                if (f.test == Case::throw_child) {
                    abi.gp[2] ^= 0xdeadc0deu;
                    abi.floating_point->mxcsr |= 8;
                    throw std::runtime_error("injected child fault");
                }
                if (!f.watched && (f.test == Case::rebound || f.test == Case::remapped ||
                                   f.test == Case::twice)) f.watch();
                abi.xmm[0][0] = 0x3e800000u;
                abi.gp[4] += 4;
            } else throw std::logic_error("unexpected required child " + std::to_string(call.target));
        }
    };
    static bool valid(const void *ctx, const transfer::Owner &owner, const Services &active) noexcept {
        const auto &f = *static_cast<const Fixture *>(ctx);
        return f.test != Case::wrong_world && &active == &f.services && owner.receipts == ctx &&
               &owner.bank == &f.bank && &owner.cursor == &f.pc;
    }
    void configure() {
        services.instruction = [this](Word at) { pc = at; };
        services.instruction_cursor = {&pc, &trace, &trace2, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this, test == Case::alternate_owner};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, Required::matches};
        if (test == Case::observer) observe = [this](const Store &event) { out.observed.push_back(event); };
        if (test == Case::watched) watch();
        if (test >= Case::guard && test <= Case::fail_save) guard();
    }
    void finish(State &s) {
        const auto sp = s.gp[4];
        ++out.finished;
        out.calls.insert(out.calls.end(), {0x17cd10, sp, get(sp), get(sp + 4), s.gp[0], s.gp[1], s.gp[2],
                                           s.flags.bits(), s.fp.word(), _mm_getcsr()});
        check(get(sp) == 0x179ac9 && get(sp + 4) == s.gp[6], "bad finish");
        if (test == Case::throw_finish) {
            s.gp[5] = 0xfee10002;
            s.flags.load(0x845);
            throw std::runtime_error("injected finish fault");
        }
        s.gp[4] += 8;
        if (out.finished == 1) {
            if (test == Case::changed_policy) services.required_owner_policy.owner = nullptr;
            if (test == Case::changed_owner) services.required_owner = Required{this, true};
            if (test == Case::changed_trace) trace2 = true;
            if (test == Case::changed_cursor) services.instruction_cursor.position = &other_pc;
        }
    }
    Abi initial() const {
        Abi a{};
        a.gp = {0x12442413, 0x33212, 0x1abcd, 0xdeadbeef, stack, 0x34322, 0xc0009462, 0xb1c332d4};
        if (test == Case::shifted) a.gp[4] -= 4;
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
    Result run(bool typed) {
        seed();
        configure();
        const auto a = initial();
        physics_step_detail::FpScope environment(*a.floating_point);
        State state{bank, observe, services, SourcePhysicsContactImage::TitleUpdate15};
        state.load(a);
        if (test == Case::wrong_executor) services.instruction_cursor.executor = {};
        if (test == Case::fake_cursor) services.instruction_cursor.position = &other_pc;
        if (test == Case::first_trace) trace = true;
        if (test == Case::second_trace) trace2 = true;
        Serial serial(bank, Serial::Visibility::CallBoundary);
        std::optional<Serial> every;
        if (test == Case::every_store) every.emplace(bank);
        detail::SourceRuntimeDirtyPages pages(bank);
        SourceRuntimeMemory foreign;
        const transfer::Owner owner{test == Case::foreign_memory ? foreign : bank, serial, this, pc,
            test == Case::short_stack ? stack - 64u : base, base + stack_size,
            [](const void *ctx, Word, std::size_t) noexcept {
                return static_cast<const Fixture *>(ctx)->test != Case::anchored;
            }};
        auto route = [](State &s, Word target, Word site) { s.required(site, target, false); };
        auto child = [this](State &s) { finish(s); };
        native_object_tick_detail::Trace<State> trace_data;
        marked::Marked<State, decltype(route), decltype(child)> frame(state, &pc,
            test == Case::verified_caller ? &trace_data : nullptr, route, child);
        const auto *stats = transfer::metrics();
        check(stats, "missing metrics");
        const auto direct = stats->direct, declined = stats->declined;
        const auto reads = stats->reads, fallback = stats->fallback;
        const auto writes = serial.load();
        {
            std::optional<transfer::Scope> scope, nested;
            if (typed) {
                scope.emplace(owner, services, this, valid, stack, transfer::submit);
                if (test == Case::peer_scope)
                    nested.emplace(owner, services, this, valid, stack, transfer::Binding{});
            }
            frame.load();
            try { frame.run(); }
            catch (const std::exception &e) { out.failure = e.what(); }
        }
        check(!transfer::Provider::current, "escaped scope");
        out.direct = stats->direct - direct;
        out.declined = stats->declined - declined;
        out.reads = stats->reads - reads;
        out.fallback = stats->fallback - fallback;
        out.pc = pc;
        out.other_pc = other_pc;
        out.serial = serial.load() - writes;
        out.abi = state.save();
        out.memory = bank.checkpoint();
        pages.drain([&](Word page) { out.pages.push_back(page); });
        return std::move(out);
    }
};
void compare(Case test) {
    const auto routed = Fixture(test).run(false);
    const auto bound = Fixture(test).run(true);
    const auto direct = !transfer::reference() && transfer::submit.enabled() && eligible(test);
    if (!same(routed.abi, bound.abi) || routed.memory != bound.memory ||
        routed.pages != bound.pages || routed.serial != bound.serial || routed.observed != bound.observed ||
        routed.writes != bound.writes || routed.calls != bound.calls || routed.handles != bound.handles ||
        routed.finished != bound.finished || routed.failure != bound.failure ||
        routed.pc != bound.pc || routed.other_pc != bound.other_pc ||
        routed.submitted != bound.submitted + bound.direct || bound.direct != Word(direct) ||
        !bound.failure.empty() != fault(test)) {
        std::cerr << "case " << int(test) << " direct " << bound.direct << " refused " << bound.declined
                  << " required " << routed.submitted << '/' << bound.submitted << " finished " << bound.finished
                  << " ABI " << same(routed.abi, bound.abi) << " banks " << (routed.memory == bound.memory)
                  << " serial " << routed.serial << '/' << bound.serial << " cursor " << std::hex
                  << routed.pc << '/' << bound.pc << std::dec << " failure " << routed.failure
                  << " / " << bound.failure << '\n';
        throw std::runtime_error("marked submission differs");
    }
    if (!fault(test)) check(bound.finished == (repeated(test) ? 2u : 1u), "missing visit");
    if (test == Case::missing_handle) check(bound.pc == 0x17cb84u, "missing handle PC");
    if (test == Case::missing_tags) check(bound.pc == 0x17c716u, "missing tags PC");
    if (test >= Case::fail_first && test <= Case::fail_call) {
        const auto index = unsigned(test) - unsigned(Case::fail_first);
        check(bound.pc == 0x179abcu + index && bound.abi.gp[4] == stack - 20u - 4u * index &&
              bound.abi.gp[5] == 0xa9230007u && bound.abi.gp[6] == effect, "unretired caller push");
    }
    if (test == Case::throw_scan)
        check(bound.abi.gp[2] == 0xfee10001 && bound.abi.eflags == 0xa13, "scan fault state overwritten");
    if (test == Case::throw_finish)
        check(bound.abi.gp[5] == 0xfee10002 && bound.abi.eflags == 0xa47, "finish fault state overwritten");
    if (test == Case::missing_handle || test == Case::missing_tags ||
        test == Case::missing_part || test == Case::shifted_child) {
        const auto sp = stack - (test == Case::missing_handle ? 0xc8u : test == Case::missing_tags ? 0xb0u :
                                 test == Case::missing_part ? 0xc0u : 0xd8u);
        check(bound.abi.gp[4] == sp && bound.abi.eflags == (test == Case::missing_handle ? 0x203u : 0x206u),
              "fault state did not retire the original pushes and flags");
    }
    if (test == Case::throw_child) {
        const auto &calls = bound.calls;
        check(calls.size() >= 10 && bound.abi.gp[2] == (calls[calls.size() - 4] ^ 0xdeadc0deu) &&
              (bound.abi.floating_point->mxcsr & 8u), "child exception state overwritten");
    }
    if (test == Case::rebound || test == Case::twice || test == Case::remapped) {
        const auto expected = test == Case::twice ? std::vector<Word>{0xcaff, 0xcb00} :
                              std::vector<Word>{test == Case::remapped ? 0x1234u : 0xcaffu};
        check(bound.handles == expected, "stale handle pushed");
    }
    if (direct) {
        const auto reads = test == Case::twice ? 2u :
            Word(test == Case::lens || test == Case::rebound || test == Case::remapped ||
                 test == Case::shifted_child || test == Case::throw_finish || repeated(test));
        const auto changed = test == Case::twice || test == Case::rebound ||
                             test == Case::remapped || test == Case::shifted_child;
        check(bound.reads == reads && bound.fallback == (changed ? reads : 0u), "wrong handle counts");
        check(bound.declined == Word(repeated(test)), "second visit did not revalidate");
    }
}
} // namespace

int main() try {
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    for (unsigned i = 0; i < unsigned(Case::count); ++i) compare(Case(i));
    const auto &total = *transfer::metrics();
    check(total.calls == total.direct + total.declined && total.arguments == 2u * total.direct &&
          total.stores == 3u * total.direct && total.fallback <= total.reads, "bad accounting");
    std::cout << "Passed " << unsigned(Case::count) << " paired marked submissions\n";
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
