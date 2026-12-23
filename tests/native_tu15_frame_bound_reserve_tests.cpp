// The original 31FB86–31FBB1 caller is compared by the focused validator.
#include "native_tu15_frame_bound_fixture.hpp"
#include "physics/runtime/native_tu15_world_small_array.hpp"
#include "halo2/detail/source_runtime_physical_guard.hpp"

namespace {
constexpr Word physical = 0x83001000u;
enum class Mode {
    normal, observed, watched, guard, retired, trace, stale, unsealed, wrong_thread, wrong_cursor, direction,
    live_float, short_stack, anchor, serial, missing_global, missing_allocator, missing_fs, readonly_fs,
    readonly_stack, readonly_allocator, split, alias_frame, alias_global, alias_allocator, alias_capacity,
    callback, remount, retire_after, guard_after, pages, deny_first, deny_second
};
struct Local : State {
    using physics_world_runtime_detail::WorldState::WorldState;
    bool selected_observation_pcs = true;
};
struct Fixture {
    SourceRuntimeMemory memory;
    Services services;
    Observer observer;
    Result result;
    Mode mode;
    bool trace{}, second{}, guarded{};
    Word other{}, interrupt{}, top{};
    std::shared_ptr<detail::PhysicalProtection> protection;
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call, Abi &a,
                        const Observer &o) const {
            require(!call.tail && call.target == 0x3177e0u && (call.instruction == 0x31fb91u ||
                    call.instruction == 0x31fbacu), "Wrong reservation caller");
            physics_step_detail::FpScope fp(defaults);
            Local s{m, o, self->services, SourcePhysicsContactImage::TitleUpdate15};
            s.load(a);
            try {
                native_tu15_world_small_array::reserve(s, [&](auto &child, Word target) {self->allocate(child, target);});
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
            (mode == Mode::guard_after && result.pc == 0x31fba4u)) throw std::runtime_error("Interrupted");
    }
    void guard() {
        source_runtime_register_write_guard(memory, &observer, [this](Word at, std::size_t n) {record(at, n);});
        guarded = true;
    }
    Fixture(Mode m, Word stop) : mode(m), interrupt(stop) {
        services.instruction = [this](Word site) { result.pc = site; };
        services.instruction_cursor = {&result.pc, &trace, &second, sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, Required::matches};
        if (mode == Mode::stale) services.required_owner_policy.owner = &other;
        if (mode == Mode::trace) trace = true;
        if (mode == Mode::wrong_thread) services.instruction_cursor.executor = {};
        if (mode == Mode::wrong_cursor) services.instruction_cursor.position = &other;
        if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::observed) observer = [this](const Store &s) {result.stores.push_back(s);};
    }
    ~Fixture() {
        if (guarded) source_runtime_unregister_write_guard(memory, &observer);
        if (mode == Mode::watched) source_runtime_unregister_write_observer(memory, &observer);
        if (protection) source_runtime_unregister_write_guard(memory, protection.get());
    }
    void put(Word at, Word value) { memory.write(at, std::as_bytes(std::span(&value, 1))); }
    Word read(Word at) const { return physics_step_detail::r(memory, at, 4); }
    void allocate(State &s, Word target) {
        const Word sp = s.gp[4];
        result.children.insert(result.children.end(), {result.pc, target, sp, read(sp), read(sp+4)});
        if (mode < Mode::callback || mode > Mode::guard_after) {
            result.stop = target;
            throw std::runtime_error("Allocation boundary");
        }
        require(target == 0x2e10a0u && read(sp) == 0x317831u, "Wrong arena owner");
        if (mode == Mode::remount) memory.restore(memory.checkpoint());
        if (mode == Mode::retire_after) services.required_owner_policy.owner = &other;
        // The second descriptor must reload both the requested count and
        // the allocator cursor after a real allocation service boundary.
        put(data+0x738, 11);
        put(data+0x908, 0x45670000u);
        put(data+0x90c, 0x100u);
        if (mode == Mode::guard_after) guard();
        s.gp[0] = 0x45678900u;
        s.pop();
        s.gp[4] += 4;
    }
    Result run(const Json &row, bool bound) {
        auto &a = result.abi;
        a.gp = row.at("gp"); a.eflags = row.at("eflags"); a.xmm = row.at("xmm"); a.fs_base = row.at("fs_base");
        top = a.gp[4];
        const auto &before = row.at("before_fp");
        a.floating_point = FloatingPoint{before[0].get<std::uint16_t>(), before[2].get<Word>()};
        a.x87_status = before[1];
        if (mode == Mode::direction) a.eflags |= 0x400u;
        if (mode == Mode::live_float) { a.x87_depth = 1; a.x87[0] = 1.25L; }
        for (const auto &bank : row.at("banks")) {
            const Word at = bank.at("address");
            auto bytes = decode(bank.at("before"));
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
            memory.mount(at, bytes, deny ? Access::ReadOnly : Access::ReadWrite, "reserve");
        }
        if (mode == Mode::missing_allocator) put(0x48c938u, 0x72000000u);
        if (mode == Mode::alias_frame) a.fs_base = top - 4;
        if (mode == Mode::alias_global) a.fs_base = 0x48c938u;
        if (mode == Mode::alias_allocator) a.fs_base = data + 0x908;
        if (mode == Mode::alias_capacity) put(0x48c938u, top - 16u);
        if (mode >= Mode::pages) {
            std::vector<std::byte> pages(8192);
            memory.mount(physical-4096, pages, Access::ReadWrite, "physical allocator");
            put(0x48c938u, physical-12);
            put(physical-4, 0x77700000u);
            put(physical, 0x1000);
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
            [](const void *f, Word, std::size_t) noexcept {return static_cast<const Fixture *>(f)->mode != Mode::anchor;}};
        if (mode != Mode::readonly_stack) put(top, read(top));
        const auto start = serial.load();
        const auto *counts = native_frame_bound_reserve::metrics();
        const auto accepted = counts->direct;
        {
            std::optional<Scope> scope;
            if (bound) scope.emplace(owner, this, valid, defaults);
            physics_step_detail::FpScope fp(defaults);
            State s{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
            s.load(a);
            try {
                Caller{{{s}}}.step();
                result.stop = 0x31fbb1u;
            } catch (const std::exception &e) {result.fault = e.what();}
            a = s.save();
        }
        require(!Provider::current, "Escaped grant");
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
    throw std::logic_error("A pair-list constructor cannot grow the sorted-edge array");
}

#include "native_tu15_frame_bound_comparison.inc"

int main(int argc, char **argv) try {
    const auto *counts = native_frame_bound_reserve::metrics();
    require(argc == 3 && counts, "Missing reservation arguments");
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    const bool enabled = std::string_view(argv[2]) == "direct";
    std::size_t checked{}, direct{}, interrupted{}, mutated{}, ordered{}, physical_count{}, boundaries{};
    const auto compare = [&](const Json &row, Mode mode, Word grants, Word ordinal = 0) {
        const auto expected = Fixture(mode, ordinal).run(row, false);
        const auto actual = Fixture(mode, ordinal).run(row, true);
        if (actual.direct != (enabled ? grants : 0) || !same(actual, expected)) {
            std::cerr << "id=" << row.at("id") << " mode=" << unsigned(mode) << " ordinal=" << ordinal
                      << " direct=" << actual.direct << " grants=" << grants << " same=" << same(actual, expected)
                      << " gp=" << Json(actual.abi.gp) << "/" << Json(expected.abi.gp)
                      << " fault=" << actual.fault << "/" << expected.fault << "\n";
            throw std::runtime_error("Typed and ordinary reservations differ");
        }
        if (mode == Mode::normal) {
            ordered += original(row, actual);
            ++physical_count;
            boundaries += actual.stop == 0x2e10a0u;
        } else if (mode == Mode::guard || mode == Mode::guard_after) {
            require(actual.fault == "Interrupted", "Guard did not stop the write");
            ++interrupted;
        } else if (mode >= Mode::callback && mode <= Mode::retire_after) {
            SourceRuntimeMemory bank;
            bank.restore(actual.memory);
            const Word top = row.at("gp")[4];
            require(actual.stop == 0x31fbb1u && actual.children.size() == 5 &&
                    physics_step_detail::r(bank, top+8) == 0x45670000u &&
                    physics_step_detail::r(bank, top+24) == 11u, "Lost replacement allocator or capacity");
            ++mutated;
        } else if (mode == Mode::deny_first || mode == Mode::deny_second) {
            require(!actual.fault.empty() && actual.pc == (mode == Mode::deny_first ? 0x317840u : 0x317843u),
                    "Protected allocator write did not stop");
        }
        ++checked;
        direct += actual.direct;
    };
    for (const auto &row : rows) compare(row, Mode::normal, row.at("direct"));
    for (auto mode : {Mode::observed, Mode::watched, Mode::retired, Mode::trace, Mode::stale, Mode::unsealed,
                      Mode::wrong_thread, Mode::wrong_cursor, Mode::direction, Mode::live_float, Mode::short_stack,
                      Mode::anchor, Mode::serial, Mode::missing_global, Mode::missing_allocator, Mode::missing_fs,
                      Mode::readonly_fs, Mode::readonly_stack, Mode::readonly_allocator, Mode::split, Mode::alias_frame,
                      Mode::alias_global, Mode::alias_allocator, Mode::alias_capacity, Mode::deny_first, Mode::deny_second})
        compare(rows[1], mode, 0);
    compare(rows[1], Mode::pages, 2);
    for (Word ordinal = 1; ordinal <= 47; ++ordinal) compare(rows[1], Mode::guard, 0, ordinal);
    for (auto mode : {Mode::callback, Mode::remount, Mode::retire_after, Mode::guard_after})
        compare(rows[3], mode, mode == Mode::callback || mode == Mode::remount);
    require(counts->calls == counts->direct + counts->declined && counts->first + counts->second == counts->direct &&
            counts->stores == 23 * counts->first + 24 * counts->second && counts->arguments == counts->direct &&
            counts->fields == 4 * counts->direct && counts->allocator <= counts->declined &&
            direct == counts->direct && enabled == !!direct, "Reservation counter mismatch");
    std::cout << Json{{"compared", checked}, {"direct", direct}, {"physical", physical_count},
                      {"boundaries", boundaries}, {"ordered", ordered}, {"interrupted", interrupted},
                      {"mutated", mutated}} << '\n';
    return 0;
} catch (const std::exception &e) {std::cerr << e.what() << '\n'; return 1;}
