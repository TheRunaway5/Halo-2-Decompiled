// The original 31FC5D–31FC7C caller is compared by the focused validator.
#include "native_tu15_frame_bound_fixture.hpp"
#include "halo2/detail/source_runtime_physical_guard.hpp"

namespace {
constexpr Word physical = 0x83001000u;
enum class Mode {
    normal, observed, watched, guard, retired, trace, stale, unsealed, wrong_thread, wrong_cursor, direction,
    live_float, live_mmx, second_trace, short_stack, anchor, fs_anchor, allocator_anchor, serial,
    missing_global, missing_allocator, missing_fs, readonly_fs,
    readonly_stack, readonly_allocator, split, alias_frame, alias_global, alias_allocator, alias_capacity,
    alias_boundary, alias_header, missing_boundary, canonical,
    callback, remount, retire_after, watch_after, second_owned, guard_after, guard_second,
    pages, deny_first, deny_second
};
namespace generated_release {
using namespace halo2::physics_world_runtime_detail;
#include "release_world.inc"
}
using Local = generated_release::ObservedWorldState;
struct Fixture {
    SourceRuntimeMemory memory;
    Services services;
    Observer observer;
    Result result;
    Mode mode;
    bool trace{}, second{}, guarded{}, generated{};
    Word other{}, interrupt{}, top{};
    std::shared_ptr<detail::PhysicalProtection> protection;
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call, Abi &a,
                        const Observer &o) const {
            require(!call.tail && call.target == 0x317870u && (call.instruction == 0x31fc66u ||
                    call.instruction == 0x31fc77u), "Wrong release caller");
            physics_step_detail::FpScope fp(defaults);
            Local s{m, o, self->services, SourcePhysicsContactImage::TitleUpdate15};
            s.selected_observation_pcs = self->mode != Mode::canonical;
            s.load(a);
            try {
                auto dispatch = [&](auto &child, Word target, Word site, bool tail) {
                    self->release(child, target, site, tail);
                };
                if (self->generated || !native_component_updates::admitted(s.image)) generated_release::run(s, dispatch);
                else native_component_updates::release_edges(s, dispatch);
            } catch (...) {a = s.save(); throw;}
            a = s.save();
        }
        static bool matches(const Services::RequiredOwner &fn, const void *expected) noexcept {
            const auto *provider = fn.target<Required>();
            return provider && provider->self == expected;
        }
    };
    static bool valid(const void *world, const Owner &owner, const Services &s) noexcept {
        const auto &f = *static_cast<const Fixture *>(world);
        return f.mode != Mode::retired && &owner.bank == &f.memory && owner.receipts == &f &&
            &owner.cursor == &f.result.pc && &s == &f.services && s.immutable_instruction_cursor.identifies(s);
    }
    void record(Word at, std::size_t n) {
        if (!result.pc) return;
        result.events.insert(result.events.end(), {result.pc, at, Word(n)});
        if ((interrupt && result.events.size() == 3 * interrupt) ||
            (mode == Mode::guard_after && result.pc == 0x31fc6fu) ||
            (mode == Mode::guard_second && result.pc == 0x3178cfu)) throw std::runtime_error("Interrupted");
    }
    void guard() {
        source_runtime_register_write_guard(memory, &observer, [this](Word at, std::size_t n) {record(at, n);});
        guarded = true;
    }
    Fixture(Mode m, Word stop) : mode(m), interrupt(stop) {
        services.instruction = [this](Word site) { *services.instruction_cursor.position = site; };
        services.instruction_cursor = {&result.pc, &trace, &second, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, Required::matches};
        if (mode == Mode::stale) services.required_owner_policy.owner = &other;
        if (mode == Mode::trace) trace = true;
        if (mode == Mode::second_trace) second = true;
        if (mode == Mode::wrong_thread) services.instruction_cursor.executor = {};
        if (mode == Mode::wrong_cursor) services.instruction_cursor.position = &other;
        if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::observed || mode == Mode::canonical)
            observer = [this](const Store &s) {result.stores.push_back(s);};
    }
    ~Fixture() {
        if (guarded) source_runtime_unregister_write_guard(memory, &observer);
        if (mode == Mode::watched || mode == Mode::watch_after)
            source_runtime_unregister_write_observer(memory, &observer);
        if (protection) source_runtime_unregister_write_guard(memory, protection.get());
    }
    void put(Word at, Word value) { memory.write(at, std::as_bytes(std::span(&value, 1))); }
    Word read(Word at) const { return physics_step_detail::r(memory, at, 4); }
    void release(State &s, Word target, Word site, bool tail) {
        const Word sp = s.gp[4];
        const bool arena = site == 0x313e9du;
        require(!tail && (arena || site == 0x313ed7u) && result.pc == site + 0x3a20u &&
                read(sp) == result.pc + 3, "Mismatched service or return PC");
        result.children.insert(result.children.end(), {result.pc, target, sp, read(sp), read(sp+4), read(sp+8)});
        if (mode < Mode::callback || mode > Mode::guard_second ||
            (mode == Mode::second_owned && result.children.size() == 12)) {
            result.stop = target;
            throw std::runtime_error("Allocation boundary");
        }
        require(target == (arena ? 0x2e1110u : 0x149e00u), "Wrong release owner");
        if (mode == Mode::remount) memory.restore(memory.checkpoint());
        if (mode == Mode::retire_after) services.required_owner_policy.owner = &other;
        // Neither the allocator nor the second entry count survives a child.
        put(top+0x2c, 11);
        put(0x48c938, data + 0xc00);
        put(data+0xc00, data + 0xa00);
        put(data+0xc08, 0x45670000u);
        put(data+0xc0c, 0x100u);
        put(data+0xc14, 0x11223344u);
        if (mode == Mode::second_owned) put(top+0x24, 0x21);
        if (mode == Mode::guard_after || mode == Mode::guard_second) guard();
        if (mode == Mode::watch_after)
            source_runtime_register_write_observer(memory, &observer, [this](Word at, std::size_t n) {record(at, n);});
        s.gp[0] = 0x45678900u;
        s.pop();
        s.gp[4] += arena ? 8 : 12;
    }
    Result run(const Json &row, bool bound, bool generated_owner = false) {
        generated = generated_owner;
        auto &a = result.abi;
        a.gp = row.at("gp"); a.eflags = row.at("eflags"); a.xmm = row.at("xmm"); a.fs_base = row.at("fs_base");
        top = a.gp[4];
        const auto &before = row.at("before_fp");
        a.floating_point = FloatingPoint{before[0].get<std::uint16_t>(), before[2].get<Word>()};
        a.x87_status = before[1];
        if (mode == Mode::direction) a.eflags |= 0x400u;
        if (mode == Mode::live_float) { a.x87_depth = 1; a.x87[0] = 1.25L; }
        if (mode == Mode::live_mmx) {
            a.active_mmx = SourcePhysicsMmxAlias{};
            a.active_mmx->known_mask = 1;
            a.active_mmx->physical[0].fill(std::byte{0xa7});
        }
        for (const auto &bank : row.at("banks")) {
            const Word at = bank.at("address");
            auto bytes = decode(bank.at("before"));
            if (mode == Mode::missing_boundary && at == data) bytes.resize(0x910);
            if ((mode == Mode::missing_global && at == 0x48c000u) ||
                (mode == Mode::missing_fs && at == a.fs_base)) continue;
            if (at == stack && mode == Mode::split) {
                memory.mount(at, std::span(bytes).first(top-at), Access::ReadWrite, "callee");
                memory.mount(top, std::span(bytes).subspan(top-at), Access::ReadWrite, "caller");
                continue;
            }
            const bool deny = (at == stack && mode == Mode::readonly_stack) ||
                              (at == data && mode == Mode::readonly_allocator) ||
                              (at == a.fs_base && mode == Mode::readonly_fs);
            memory.mount(at, bytes, deny ? Access::ReadOnly : Access::ReadWrite, "release");
        }
        if (mode == Mode::missing_allocator) put(0x48c938u, 0x72000000u);
        if (mode == Mode::alias_frame) a.fs_base = top - 4;
        if (mode == Mode::alias_global) a.fs_base = 0x48c938u;
        if (mode == Mode::alias_allocator) a.fs_base = data + 0x908;
        if (mode == Mode::alias_capacity) put(0x48c938u, top + 8u);
        if (mode == Mode::alias_boundary) a.fs_base = data + 0x914;
        if (mode == Mode::alias_header) {
            put(0x48c938u, 0x48c930u); // The first allocation cursor is the global itself.
            put(0x48c944u, 0x1234u);
            put(0x48c934u, 0x1122u); // After releasing 16 bytes the second arena is independent.
        }
        if (mode >= Mode::pages) {
            std::vector<std::byte> pages(8192);
            memory.mount(physical-4096, pages, Access::ReadWrite, "physical allocator");
            put(0x48c938u, physical-12);
            put(physical-4, 0x77700000u);
            put(physical, 0x1000);
            put(physical+8, 0x11110000);
            protection = std::make_shared<detail::PhysicalProtection>();
            if (mode != Mode::pages) {
                const Word page = mode == Mode::deny_first ? physical - 4096 : physical;
                protection->read_only.insert(page);
                protection->mark(page, true);
            }
            source_runtime_register_write_guard(memory, protection.get(),
                detail::PhysicalWriteGuard{protection, false}, 0x80000000ull);
        }
        if (mode == Mode::guard) guard();
        if (mode == Mode::watched) source_runtime_register_write_observer(memory, &observer,
            [this](Word at, std::size_t n) { record(at, n); });
        Serial serial(memory, Serial::Visibility::CallBoundary);
        std::optional<Serial> secondary;
        if (mode == Mode::serial) secondary.emplace(memory);
        const Owner owner{memory, serial, this, result.pc, mode == Mode::short_stack ? top - 20u : stack, stack + 4096u,
            [](const void *f, Word at, std::size_t) noexcept {
                const auto &test = *static_cast<const Fixture *>(f);
                return test.mode != Mode::anchor && !(test.mode == Mode::fs_anchor && at == test.result.abi.fs_base) &&
                       !(test.mode == Mode::allocator_anchor && at == data + 0x908u);
            }};
        if (mode != Mode::readonly_stack) put(top, read(top));
        const auto start = serial.load();
        const auto *counts = native_frame_hull_release::metrics();
        const auto accepted = counts->direct;
        {
            std::optional<Scope> scope;
            if (bound) scope.emplace(owner, this, valid, defaults);
            physics_step_detail::FpScope fp(defaults);
            State s{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
            s.load(a);
            try {
                Caller{{{s}}}.step();
                result.stop = 0x31fc7cu;
            } catch (const std::exception &e) {result.fault = e.what();}
            a = s.save();
        }
        require(!Provider::current, "Escaped grant");
        if (mode == Mode::wrong_cursor) result.pc = other;
        result.direct = counts->direct - accepted;
        result.serial = serial.load() - start;
        result.memory = memory.checkpoint();
        return std::move(result);
    }
};
}

void halo2::source_run_physics_world_runtime_selected_observations(
    SourcePhysicsContactMemory &, std::uint32_t, SourcePhysicsWorldRuntimeAbi &,
    SourcePhysicsContactImage, SourcePhysicsFactoryFloatingPoint,
    const SourcePhysicsWorldRuntimeServices &, const SourcePhysicsContactRecordObserver &) {
    throw std::logic_error("A pair-list release cannot grow the sorted-edge array");
}

#include "native_tu15_frame_bound_comparison.inc"

namespace {
// Only the owned-storage callback has 3178F0 (SHL EAX,3) as its last
// flag writer. The instruction leaves AF and OF undefined. Reproduce the
// physical host's bits independently. The checked and direct port runs
// must still agree on every bit, including the port's zero AF and OF.
Word shifted_flags(Word capacity) {
    unsigned char overflow;
    asm volatile("andl $0x7fffffff, %%eax\n\tshll $3, %%eax\n\tseto %%dl\n\tlahf"
                 : "+a"(capacity), "=d"(overflow) : : "cc");
    return ((capacity >> 8) & 0xd5u) | (Word(overflow) << 11);
}
}

int main(int argc, char **argv) try {
    const auto *counts = native_frame_hull_release::metrics();
    require(argc == 3 && counts, "Missing release arguments");
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    const bool enabled = std::string_view(argv[2]) == "direct";
    std::size_t checked{}, direct{}, interrupted{}, mutated{}, ordered{}, physical_count{}, boundaries{};
    std::size_t aligned_boundaries{}, host_af{}, host_of{};
    const auto compare = [&](const Json &row, Mode mode, Word grants, Word ordinal = 0) {
        const auto expected = Fixture(mode, ordinal).run(row, false);
        const auto generated = Fixture(mode, ordinal).run(row, false, true);
        const auto actual = Fixture(mode, ordinal).run(row, true);
        if (actual.direct != (enabled ? grants : 0) || !same(actual, expected) || !same(actual, generated)) {
            std::cerr << "id=" << row.at("id") << " mode=" << unsigned(mode) << " ordinal=" << ordinal
                      << " direct=" << actual.direct << " grants=" << grants << " same=" << same(actual, expected)
                      << " generated=" << same(actual, generated) << " cursor=" << actual.pc << "/" << generated.pc
                      << " gp=" << Json(actual.abi.gp) << "/" << Json(expected.abi.gp)
                      << " fault=" << actual.fault << "/" << expected.fault << "\n";
            throw std::runtime_error("Typed and ordinary releases differ");
        }
        if (mode == Mode::normal) {
            if (actual.stop == 0x149e00u) {
                SourceRuntimeMemory memory;
                memory.restore(actual.memory);
                const Word flags = shifted_flags(physics_step_detail::r(memory, actual.abi.gp[6] + 8));
                require((actual.abi.eflags & 0x8d5u) == (flags & ~0x810u), "Unexpected checked SHL flags");
                auto host = actual;
                host.abi.eflags |= flags & 0x810u;
                host_af += !!(flags & 0x10u);
                host_of += !!(flags & 0x800u);
                ordered += original(row, host);
            } else ordered += original(row, actual);
            ++physical_count;
            boundaries += actual.stop != 0x31fc7cu;
            aligned_boundaries += actual.stop != 0x31fc7cu && !(row.at("gp")[4].get<Word>() & 3u);
        } else if (mode == Mode::guard || mode == Mode::guard_after || mode == Mode::guard_second) {
            require(actual.fault == "Interrupted", "Guard did not stop the write");
            ++interrupted;
        } else if (mode == Mode::canonical) {
            require(actual.stores.size() == 30 && actual.stores[1].instruction == 0x31fc66u &&
                    actual.stores[2].instruction == 0x313e50u && actual.stores[16].instruction == 0x31fc77u &&
                    actual.stores[17].instruction == 0x313e50u, "Wrong canonical World store sites");
        } else if (mode == Mode::missing_boundary) {
            require(grants == 2 ? actual.stop == 0x31fc7cu :
                    !actual.fault.empty() && actual.pc == 0x3178aeu, "Wrong boundary load");
        } else if (mode == Mode::second_owned) {
            require(actual.stop == 0x149e00u && actual.children.size() == 12 &&
                    actual.children.back() == 0x108u, "Changed ownership was ignored");
            ++mutated;
        } else if (mode >= Mode::callback && mode <= Mode::watch_after) {
            SourceRuntimeMemory bank;
            bank.restore(actual.memory);
            if (mode == Mode::watch_after) require(!actual.events.empty(), "Post-child observer missed writes");
            const Word top = row.at("gp")[4];
            require(actual.stop == 0x31fc7cu && actual.children.size() == 6 &&
                    physics_step_detail::r(bank, data+0xc08) == 0x4566ffa0u &&
                    physics_step_detail::r(bank, data+0xc0c) == 0x160u &&
                    physics_step_detail::r(bank, top+0x2c) == 11u, "Lost replacement allocator or capacity");
            ++mutated;
        } else if (mode == Mode::deny_first || mode == Mode::deny_second) {
            require(!actual.fault.empty() && actual.pc == (mode == Mode::deny_first ? 0x3178ccu : 0x3178cfu),
                    "Protected allocator write did not stop");
        }
        ++checked;
        direct += actual.direct;
    };
    for (const auto &row : rows) compare(row, Mode::normal, row.at("direct"));
    for (auto mode : {Mode::observed, Mode::watched, Mode::retired, Mode::trace, Mode::stale, Mode::unsealed,
                      Mode::wrong_thread, Mode::wrong_cursor, Mode::direction, Mode::live_float, Mode::short_stack,
                      Mode::live_mmx, Mode::second_trace, Mode::anchor, Mode::fs_anchor, Mode::allocator_anchor,
                      Mode::serial, Mode::missing_global, Mode::missing_allocator, Mode::missing_fs,
                      Mode::readonly_fs, Mode::readonly_stack, Mode::readonly_allocator, Mode::split, Mode::alias_frame,
                      Mode::alias_global, Mode::alias_allocator, Mode::alias_capacity, Mode::alias_boundary,
                      Mode::canonical, Mode::deny_first, Mode::deny_second})
        compare(rows[1], mode, 0);
    compare(rows[0], Mode::alias_header, 0);
    compare(rows[1], Mode::alias_header, 1);
    compare(rows[0], Mode::missing_boundary, 2);
    compare(rows[1], Mode::missing_boundary, 0);
    compare(rows[7], Mode::missing_boundary, 1);
    compare(rows[1], Mode::pages, 2);
    for (Word ordinal = 1; ordinal <= 30; ++ordinal) compare(rows[1], Mode::guard, 0, ordinal);
    for (auto mode : {Mode::callback, Mode::remount, Mode::retire_after, Mode::watch_after,
                      Mode::second_owned, Mode::guard_after, Mode::guard_second})
        for (auto index : {3, 4}) compare(rows[index], mode, mode == Mode::callback || mode == Mode::remount);
    require(counts->calls == counts->direct + counts->declined && counts->first + counts->second == counts->direct &&
            counts->stores == 14 * counts->direct && counts->fields == 3 * counts->direct &&
            counts->allocator <= counts->declined && (!enabled || counts->allocator >= aligned_boundaries) &&
            direct == counts->direct && enabled == !!direct, "Release counter mismatch");
    std::cout << Json{{"compared", checked}, {"direct", direct}, {"physical", physical_count},
                      {"boundaries", boundaries}, {"ordered", ordered}, {"interrupted", interrupted},
                      {"mutated", mutated}, {"owned_host_af", host_af}, {"owned_host_of", host_of}} << '\n';
    return 0;
} catch (const std::exception &e) {std::cerr << e.what() << '\n'; return 1;}
