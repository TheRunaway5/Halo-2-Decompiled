// Exercise the caller frames that publish a location cursor. Both combat
// callers use the native bridge, both restart paths use weapon dispatch.
#include "physics/runtime/native_tu15_frame_effect_iterator_kernel.hpp"
#include "physics/runtime/native_tu15_frame_effect_update_state.hpp"
#include "gameplay/units/native_tu15_effect_combat.hpp"
#include "gameplay/weapons/native_tu15_frame_effect_reset_kernel.hpp"
#include "halo2/detail/source_runtime_dirty_pages.hpp"
#include "halo2/native_weapon_effect_dispatch_tu15.hpp"
#include <algorithm>
#include <iostream>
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
using State = native_frame_effect_update::SharedState;
using Serial = SourceRuntimeWriteSerial;
using Store = SourcePhysicsContactRecordStore;
using Call = SourcePhysicsContactRuntimeCall;
constexpr Word none = ~Word{}, top = 0x600f0000, base = 0x12500000, pool = base + 0x200;
constexpr Word effect = base + 0x400, tags = base + 0x700, definition = base + 0x800;
constexpr Word events = base + 0xa00, rows = base + 0x1000, unmapped = 0x70000000;
constexpr std::array sites{0x38846eu, 0x21f590u, 0x33b595u};
void check(bool valid, const char *reason) {
    if (!valid) throw std::runtime_error(reason);
}
bool same(const Abi &a, const Abi &b) {
    return a.gp == b.gp && a.eflags == b.eflags && a.fs_base == b.fs_base && a.xmm == b.xmm &&
           a.x87 == b.x87 && a.x87_depth == b.x87_depth && a.x87_status == b.x87_status &&
           !a.active_mmx && !b.active_mmx && a.floating_point->mxcsr == b.floating_point->mxcsr &&
           a.floating_point->x87_control_word == b.floating_point->x87_control_word;
}

enum class Path { cluster, colors, sound, creation };
enum class Case {
    ordinary, unbound, empty, first_person, skip_two, alias, bad_table, bad_row,
    fail_next, stop_callback, x87, direction, wrong_parent, wrong_owner, wrong_bank,
    alternate, unsealed, nested, different_stack, short_stack, anchored, split, every_store, watched,
    guard, reject_first, reject_call, reject_save, reject_cursor, count
};

struct Result {
    SourceRuntimeMemory::Checkpoint memory;
    Abi abi{};
    std::vector<Abi> boundaries;
    std::vector<Word> calls, writes, pages;
    std::string failure;
    Word pc{};
    std::uint64_t serial{}, routed{}, direct{}, cursors{}, modes{}, effects{}, returns{};
};

void combat(Path path, SourceRuntimeMemory &bank, Abi &a, const Services &s, const Observer &o) {
    State state(bank, o, s, SourcePhysicsContactImage::TitleUpdate15);
    state.load(a);
    auto route = [](State &v, Word target, Word site) {
        auto child = v.save();
        try { v.services.required_owner(v.memory, {site, target, false}, child, v.observe); }
        catch (...) { v.load(child); throw; }
        v.load(child);
    };
    try {
        const auto status = path == Path::cluster ?
            native_effect_combat::bridge<0x17b880, 0x17b959>(state, route) :
            native_effect_combat::bridge<0x17e460, 0x17e5d1>(state, route);
        check(status == 0, "combat owner unavailable");
    } catch (...) { a = state.save(); throw; }
    a = state.save();
}

struct Fixture {
    Path path;
    Case test;
    SourceRuntimeMemory bank;
    Services services;
    Observer observer;
    bool trace{}, trace2{}, watching{}, guarding{};
    Result out;
    Fixture(Path path, Case test) : path(path), test(test) {}
    ~Fixture() {
        if (watching) source_runtime_unregister_write_observer(bank, &watching);
        if (guarding) source_runtime_unregister_write_guard(bank, &guarding);
    }
    bool cluster() const { return path == Path::cluster; }
    bool colors() const { return path == Path::colors; }
    bool sound() const { return !cluster() && !colors(); }
    Word cursor() const { return cluster() ? top - 4 : colors() ? top + 8 : top + 4; }
    Word site() const { return cluster() ? 0x17b8de : colors() ? 0x17e550 : 0x17a20f; }
    Word entry() const { return top - (cluster() ? 28u : colors() ? 100u : 32u); }
    Word first() const { return cluster() ? 0x17b8d6 : colors() ? 0x17e548 : 0x17a203; }
    Word fault() const {
        switch (test) {
        case Case::bad_table: return 0x17dcfe;
        case Case::bad_row: case Case::fail_next: return 0x17dd03;
        case Case::stop_callback: return cluster() ? 0x17b915 : colors() ? 0x17e562 : 0x17a21c;
        case Case::reject_first: return first();
        case Case::reject_call: return site();
        case Case::reject_save: return 0x17dce0;
        case Case::reject_cursor: return 0x17dd06;
        default: return 0;
        }
    }
    void mount(Word at, Word bytes = 4096) {
        bank.mount(at, std::vector<std::byte>(bytes), SourceRuntimeMemory::Access::ReadWrite, "effect locations");
    }
    void put(Word at, Word value, unsigned n = 4) {
        bank.write(at, std::as_bytes(std::span(&value, 1)).first(n));
    }
    Word get(Word at) const {
        Word value{};
        bank.read(at, std::as_writable_bytes(std::span(&value, 1)));
        return value;
    }
    void seed() {
        if (test == Case::split) {
            mount(top - 4096, entry() + 8 - (top - 4096));
            mount(entry() + 8, top + 4096 - entry() - 8);
        } else mount(top - 4096, 8192);
        mount(base, 8192);
        for (Word p : {0x4f0000, 0x4f7000, 0x474000, 0x46a000, 0x4ec000}) mount(p);
        auto &a = out.abi;
        a.gp = {none, effect, 0x91791210, 0xf2d017af, top, 0x41826265, effect, 0x8aba9909};
        a.eflags = test == Case::direction ? 0x602u : 0x202u;
        a.fs_base = 0x60310200;
        a.xmm[7] = {0xffc12345, 0x3f000000, 0x80000000, 0x00000001};
        a.floating_point = FloatingPoint{0x37f, 0x1f80};
        a.x87_status = 0x4101;
        a.x87_depth = test == Case::x87 ? 1 : 0;
        a.x87[0] = 0.125L;
        const Word parent = cluster() ? 0x178ff3 : colors() ? 0x179017 :
                            path == Path::creation ? 0x17902f : 0x17e04b;
        put(top, test == Case::wrong_parent ? 0x917de1 : parent);
        put(top + 4, sound() ? 0x80000000 : 0);
        put(top + 8, 1);
        put(0x4f0414, tags);
        put(tags + 8, definition);
        put(definition + 12, 1);
        put(definition + 0x18, events);
        put(definition + 0x20, 0x80fd0002);
        put(definition + 0x24, 0);
        put(0x4f720c, base);
        put(base + 0x24, 400);
        put(base + 0x38, 1);
        put(base + 0x44, effect);
        put(effect, 0x8000);
        put(effect + 4, 0x84ad0000);
        put(effect + 8, none);
        put(effect + 0x7c, test == Case::empty ? none : test == Case::alias ? 0x00010000 : 0x81000000);
        put(effect + 0xfc, none);
        put(0x474c24, 1, 2);
        put(0x46a0dc, 0xbf800000);
        put(0x4f7208, test == Case::bad_table ? unmapped : pool);
        put(pool + 0x44, test == Case::bad_row ? unmapped : test == Case::alias ? cursor() - 2 : rows);
        const bool skip = test == Case::first_person || test == Case::skip_two || test == Case::fail_next;
        put(rows + 2, skip ? 0x8001 : test == Case::unbound ? 0xffff : 3, 2);
        put(rows + 4, test == Case::fail_next ? 0x80007fff : test == Case::skip_two ? 0x81000001 : none);
        put(rows + 62, 0x8003, 2);
        put(rows + 64, 0x81000002);
        put(rows + 122, 2, 2);
        put(rows + 124, none);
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
        return f.test != Case::wrong_owner && owner.receipts == ctx && &services == &f.services &&
               &owner.bank == &f.bank && &owner.cursor == &f.out.pc;
    }
    void dispatch(Memory &m, const Call &call, Abi &a, const Observer &o) {
        auto &gp = a.gp;
        check(!call.tail && &m == &bank && get(gp[4]) == call.instruction + 5, "child return");
        if (call.target == 0x17dce0) {
            check(call.instruction == site() && gp[4] == entry() && get(entry() + 4) == effect &&
                  get(entry() + 8) == cursor() && get(entry() + 12) == (cluster() ? 0u : 3u),
                  "selector input frame");
            ++out.routed;
            native_weapon_effect_dispatch_tu15_run(m, call.target, a, services, o);
            return;
        }
        if (call.target == 0x17b130) {
            native_weapon_effect_dispatch_tu15_run(m, call.target, a, services, o);
            return;
        }
        out.calls.insert(out.calls.end(), {call.instruction, call.target, out.pc});
        out.boundaries.push_back(a);
        if (call.instruction == fault() && test == Case::stop_callback)
            throw std::runtime_error("location consumer stopped");
        gp[4] += 4;
        switch (call.target) {
        case 0xbcdf0: gp[4] += 4; gp[0] = 0; break;
        case 0x14cdb0: gp[0] = none; break;
        case 0x17ba50: gp[4] += 4; gp[0] = gp[7]; break;
        case 0xd4f90: gp[4] += 20; gp[0] = 0; break;
        case 0x18d540: gp[4] += 4; gp[0] = 0xc1182208; break;
        default: throw std::logic_error("unexpected location service");
        }
    }
    Result run(bool bound) {
        seed();
        services.instruction = [this](Word at) { out.pc = at; };
        services.instruction_cursor = {&out.pc, &trace, &trace2, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this, test == Case::alternate};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, Required::matches};
        if (test != Case::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (test == Case::watched) {
            source_runtime_register_write_observer(bank, &watching, [this](Word at, std::size_t n) {
                out.writes.insert(out.writes.end(), {out.pc, at, Word(n)});
            });
            watching = true;
        }
        if (test >= Case::guard) {
            source_runtime_register_write_guard(bank, &guarding, [this](Word at, std::size_t n) {
                out.writes.insert(out.writes.end(), {out.pc, at, Word(n)});
                if (out.pc && out.pc == fault()) throw std::runtime_error("location write stopped");
            });
            guarding = true;
        }
        Serial serial(bank, Serial::Visibility::CallBoundary);
        std::optional<Serial> every;
        if (test == Case::every_store) every.emplace(bank);
        detail::SourceRuntimeDirtyPages pages(bank);
        SourceRuntimeMemory foreign;
        const Owner owner{test == Case::wrong_bank ? foreign : bank, serial, this, out.pc,
            test == Case::short_stack ? entry() - 8 : top - 4096, top + 4096,
            [](const void *ctx, Word, std::size_t) noexcept {
                return static_cast<const Fixture *>(ctx)->test != Case::anchored;
            }};
        const auto *stats = iterator_metrics();
        check(stats, "missing metrics");
        const auto calls = stats->calls, direct = stats->direct, declined = stats->declined;
        const auto clusters = stats->clusters, samples = stats->colors, sounds = stats->sounds;
        const auto stores = stats->stores, returns = stats->returns;
        const auto cursors = stats->cursors, modes = stats->modes, effects = stats->effects;
        const auto writes = serial.load();
        {
            std::optional<IteratorScope> scope, nested;
            std::optional<native_frame_effect_reset::Scope> reset;
            if (path == Path::creation) {
                auto parent = owner;
                if (test == Case::different_stack) parent.low += 4;
                reset.emplace(parent);
            }
            if (bound) {
                scope.emplace(owner, services, this, valid, Iterator::run);
                if (test == Case::nested) nested.emplace(owner, services, this, valid, Iterator::run);
            }
            try {
                if (sound()) native_weapon_effect_dispatch_tu15_run(bank, 0x17a1a0, out.abi, services, observer);
                else combat(path, bank, out.abi, services, observer);
            } catch (const std::exception &e) { out.failure = e.what(); }
        }
        check(!Iterator::current, "scope escaped");
        out.serial = serial.load() - writes;
        out.direct = stats->direct - direct;
        out.returns = stats->returns - returns;
        out.cursors = stats->cursors - cursors;
        out.modes = stats->modes - modes;
        out.effects = stats->effects - effects;
        check(stats->calls - calls == out.direct + stats->declined - declined &&
              stats->clusters - clusters == (cluster() ? out.direct : 0u) &&
              stats->colors - samples == (colors() ? out.direct : 0u) &&
              stats->sounds - sounds == (sound() ? out.direct : 0u) &&
              stats->stores - stores == (sound() ? 0u : 4u * out.direct) &&
              out.returns <= out.direct && out.cursors <= out.direct &&
              out.modes <= out.cursors && out.effects <= out.modes, "iterator accounting");
        out.memory = bank.checkpoint();
        pages.drain([&](Word p) { out.pages.push_back(p); });
        return std::move(out);
    }
};

bool compare(Path path, Case test) {
    const auto a = Fixture(path, test).run(false);
    const auto b = Fixture(path, test).run(true);
    Fixture f(path, test);
    if (a.failure != b.failure || a.memory != b.memory || a.serial != b.serial || a.pages != b.pages ||
        !same(a.abi, b.abi) || a.calls != b.calls || a.writes != b.writes || a.pc != b.pc ||
        a.routed != b.direct + b.routed ||
        !std::equal(a.boundaries.begin(), a.boundaries.end(), b.boundaries.begin(), b.boundaries.end(), same)) {
        std::cerr << "PC " << std::hex << a.pc << "/" << b.pc << " serial " << a.serial << "/" << b.serial
                  << " stops " << a.failure << "/" << b.failure << "\n";
        throw std::runtime_error("different location result");
    }
    const Word stop = f.fault();
    if (bool(stop) != !b.failure.empty() || (stop && stop != b.pc)) {
        std::cerr << "at " << std::hex << b.pc << " " << b.failure << "\n";
        throw std::runtime_error("unexpected stop");
    }
    if (!stop) check(b.abi.gp[4] == top + (f.cluster() ? 4u : f.colors() ? 12u : 8u), "wrong return");
    const bool disabled = reference_iterator() || reference("HALO2_REFERENCE_WRITE_DISPATCH") ||
        reference("HALO2_REFERENCE_WARM_SCALAR_STORE") || reference("HALO2_REFERENCE_DIRECT_WRITE_FUSION") ||
        reference("HALO2_REFERENCE_SCALAR_VECTOR_READS") || reference("HALO2_REFERENCE_SMALL_MEMORY_TRANSFERS");
    if (disabled || test >= Case::x87 || (test == Case::empty && f.cluster()))
        check(!b.direct, "unqualified direct path");
    else {
        check(b.direct == 1, "missing direct path");
        check(b.returns == (!stop || test == Case::stop_callback), "wrong selector return count");
        if (!f.sound() || path == Path::creation) {
            check(b.cursors == 1, "missing typed cursor");
            check(b.modes == (test != Case::empty && test != Case::bad_table && test != Case::bad_row),
                  "wrong mode count");
            check(b.effects == (f.cluster() && (test == Case::first_person || test == Case::skip_two ||
                                               test == Case::fail_next)), "wrong recursive argument");
        }
    }
    return stop != 0;
}
} // namespace

int main() {
    setenv("HALO2_NATIVE_FRAME_TICK_STATS", "1", 1);
    unsigned failures{}, cases{}, stops{};
    for (auto path : {Path::cluster, Path::colors, Path::sound, Path::creation}) {
        for (unsigned i = 0; i < unsigned(Case::count); ++i) {
            if (Case(i) == Case::fail_next && path != Path::cluster) continue;
            if (Case(i) == Case::different_stack && path != Path::creation) continue;
            try {
                stops += compare(path, Case(i));
                ++cases;
            } catch (const std::exception &e) {
                std::cerr << "iterator " << std::dec << unsigned(path) << " case " << i << " failed: "
                          << e.what() << "\n";
                ++failures;
            }
        }
    }
    if (failures) return 1;
    std::cout << cases << " location transfer cases matched, including " << stops << " interrupted exits\n";
}
