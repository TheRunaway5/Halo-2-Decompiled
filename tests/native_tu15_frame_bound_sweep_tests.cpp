// Compiled in owned scratch by validate_native_frame_bound_sweep_tu15.py.
#include "native_tu15_frame_bound_fixture.hpp"

namespace {
enum class Mode {
    normal, observed, watched, guard, stale, trace, unsealed, anchored, retired, short_stack, wrong_thread,
    wrong_cursor, direction, serial, missing_method, missing_stack, readonly_stack, wrong_target, alias_method,
    split, live_float, active_mmx, wrong_policy, missing_source, missing_owner, missing_node, readonly_edges,
    stack_source, changed, remount, child_guard, second
};
struct Fixture {
    SourceRuntimeMemory memory;
    Services services;
    Observer observer;
    Result result;
    Mode mode;
    bool trace{}, second{}, guarded{};
    Word other{}, interrupt{}, top{};
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call, Abi &a,
                        const Observer &o) const {
            require(!call.tail && call.instruction == 0x31fbefu, "Unexpected caller");
            if (call.target != 0x2ea380u) {
                self->result.stop = call.target;
                throw std::runtime_error("Different dynamic method");
            }
            physics_step_detail::FpScope fp(defaults);
            State s{m, o, self->services, SourcePhysicsContactImage::TitleUpdate15};
            s.load(a);
            auto reserve = [&](State &state) { self->reserve(state); };
            world::Port<State> port(s, {&self->result.pc, {}}, nullptr);
            native_world_collision_update::BoundSweep<State, decltype(reserve)> sweep{port, reserve};
            try { sweep.run(); }
            catch (...) { port.abandon(); a = s.save(); throw; }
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
            (mode == Mode::child_guard && result.pc == 0x2eaf8du)) throw std::runtime_error("Interrupted");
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
        if (mode == Mode::wrong_policy) services.required_owner_policy.matches = nullptr;
        if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::observed) observer = [this](const Store &s) { result.stores.push_back(s); };
    }
    ~Fixture() {
        if (guarded) source_runtime_unregister_write_guard(memory, &observer);
        if (mode == Mode::watched) source_runtime_unregister_write_observer(memory, &observer);
    }
    void put(Word at, Word value) { memory.write(at, std::as_bytes(std::span(&value, 1))); }
    Word read(Word at) const { return physics_step_detail::r(memory, at, 4); }
    void reserve(State &s) {
        auto &g = s.gp;
        const Word sp = g[4], bp = g[5];
        const bool first = result.children.empty();
        result.children.insert(result.children.end(), {result.pc, sp, read(sp), read(sp+4), read(sp+8)});
        if (mode < Mode::changed) {
            result.stop = 0x2e3250u;
            throw std::runtime_error("Reserve boundary");
        }
        if (first) {
            if (mode == Mode::remount) memory.restore(memory.checkpoint());
            if (mode == Mode::child_guard) guard();
            // Reload the source at 2EAF7B, and both output slots after
            // allocation. A child can change the saved end pointer too.
            put(bp + 12, mode == Mode::second ? data + 0x1e0 : 0x61200000u);
            for (Word offset : {0x14u, 0x18u}) {
                const auto dst = data + 0x1500u + 8u * offset;
                put(dst, data + 0x1800u + 0x40u * offset);
                put(dst+4, 0);
                put(dst+8, 0x100);
                put(bp + offset, dst);
            }
            if (mode == Mode::second) {
                put((bp & ~15u) - 0x70u + 0x24u, top + 12u);
                put(top + 8, data + 0x180u);
            }
        }
        g[0] = 0x12345678u; g[1] = 0x9911u; g[2] = 0x7788u;
        s.flags.logic(0, 4);
        s.xmm[0] = _mm_set1_ps(-1.0f);
        s.pop();
    }
    Result run(const Json &row, bool bound) {
        auto &a = result.abi;
        a.gp = row.at("gp"); a.eflags = row.at("eflags"); a.xmm = row.at("xmm");
        top = a.gp[4];
        const auto &before = row.at("before_fp");
        a.floating_point = FloatingPoint{before[0].get<std::uint16_t>(), before[2].get<Word>()};
        a.x87_status = before[1];
        if (mode == Mode::direction) a.eflags |= 0x400u;
        if (mode == Mode::live_float) { a.x87_depth = 1; a.x87[0] = 1.25L; }
        if (mode == Mode::active_mmx) a.active_mmx.emplace();
        for (const auto &bank : row.at("banks")) {
            const Word at = bank.at("address");
            auto bytes = decode(bank.at("before"));
            if (at == stack && (mode == Mode::missing_stack || mode == Mode::readonly_stack || mode == Mode::split)) {
                const auto slot = top - 16u;
                memory.mount(at, std::span(bytes).first(slot-at), Access::ReadWrite, "low stack");
                if (mode != Mode::missing_stack) memory.mount(slot, std::span(bytes).subspan(slot-at, 4),
                    mode == Mode::readonly_stack ? Access::ReadOnly : Access::ReadWrite, "source slot");
                memory.mount(slot+4, std::span(bytes).subspan(slot+4-at), Access::ReadWrite, "high stack");
            } else if (at == data && mode == Mode::readonly_edges) {
                memory.mount(at, std::span(bytes).first(0x500), Access::ReadWrite, "data");
                memory.mount(at+0x500, std::span(bytes).subspan(0x500), Access::ReadOnly, "edges");
            } else memory.mount(at, bytes, Access::ReadWrite, "sweep");
        }
        if (mode == Mode::alias_method) { put(data, top-16u-20u); put(top-16u, 0x2ea380u); }
        if (mode == Mode::missing_method) put(data, 0x71000000u);
        if (mode == Mode::wrong_target) put(data+0x114, 0x2ea381u);
        if (mode == Mode::missing_source) put(top+0x40, 0x71000000u);
        if (mode == Mode::missing_owner) put(top+4, 0x71000000u);
        if (mode == Mode::missing_node) put(data+0x40, 0x71000000u);
        if (mode == Mode::stack_source) put(top+0x40, ((top-28u)&~15u)-0x50u);
        if (mode == Mode::guard) guard();
        if (mode == Mode::watched) source_runtime_register_write_observer(memory, &observer,
            [this](Word at, std::size_t n) { record(at, n); });
        Serial serial(memory, Serial::Visibility::CallBoundary);
        std::optional<Serial> secondary;
        if (mode == Mode::serial) secondary.emplace(memory);
        const Owner owner{memory, serial, this, result.pc, mode == Mode::short_stack ? top - 20u : stack, stack + 4096u,
            [](const void *f, Word, std::size_t) noexcept {return static_cast<const Fixture *>(f)->mode != Mode::anchored;}};
        put(data, read(data));
        const auto start = serial.load();
        const auto *counts = metrics();
        const auto accepted = counts->direct, args = counts->arguments, locals = counts->locals, lanes = counts->lanes;
        {
            std::optional<Scope> scope;
            if (bound) scope.emplace(owner, this, valid, defaults);
            physics_step_detail::FpScope fp(defaults);
            State s{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
            s.load(a);
            try {
                Caller{{{s}}}.step();
                result.stop = 0x31fbf2u;
            } catch (const std::exception &e) {result.fault = e.what();}
            a = s.save();
        }
        require(!Provider::current, "Escaped provider");
        result.direct = counts->direct - accepted;
        result.args = counts->arguments - args;
        result.locals = counts->locals - locals;
        result.lanes = counts->lanes - lanes;
        result.serial = serial.load() - start;
        result.memory = memory.checkpoint();
        return std::move(result);
    }
};
}

// Only the allocation child leaves the direct entry. Verify the selected
// World entry and exercise an allocation stop or a mutating return.
void halo2::source_run_physics_world_runtime_selected_observations(
    SourcePhysicsContactMemory &m, std::uint32_t entry, SourcePhysicsWorldRuntimeAbi &a,
    SourcePhysicsContactImage image, SourcePhysicsFactoryFloatingPoint fp,
    const SourcePhysicsWorldRuntimeServices &services, const SourcePhysicsContactRecordObserver &observe) {
    require(entry == 0x2df780u && image == SourcePhysicsContactImage::TitleUpdate15, "Wrong reserve route");
    physics_step_detail::FpScope controls(fp);
    physics_world_runtime_detail::WorldState s{m, observe, services, image};
    s.load(a);
    try { services.required_owner.target<Fixture::Required>()->self->reserve(s); }
    catch (...) { a = s.save(); throw; }
    a = s.save();
}

#include "native_tu15_frame_bound_comparison.inc"

int main(int argc, char **argv) try {
    require(argc == 3 && metrics(), "Missing sweep arguments");
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    const bool enabled = std::string_view(argv[2]) == "direct";
    std::size_t checked{}, direct{}, interrupted{}, mutated{}, ordered{}, physical{}, growth{};
    const auto compare = [&](const Json &row, Mode mode, bool grant, Word ordinal = 0) {
        const auto expected = Fixture(mode, ordinal).run(row, false);
        const auto actual = Fixture(mode, ordinal).run(row, true);
        if (actual.direct != (enabled && grant) || !same(actual, expected)) {
            std::cerr << "id=" << row.at("id") << " mode=" << unsigned(mode) << " ordinal=" << ordinal
                      << " direct=" << actual.direct << " grant=" << grant << " same=" << same(actual, expected)
                      << " gp=" << Json(actual.abi.gp) << "/" << Json(expected.abi.gp)
                      << " fault=" << actual.fault << "/" << expected.fault << "\n";
            throw std::runtime_error("Typed and ordinary intervals differ");
        }
        if (mode == Mode::normal) {
            if (actual.direct) require(actual.args == 4 && actual.locals == 2 && actual.lanes == 10,
                                       "Unexpected number of typed inputs");
            ordered += original(row, actual);
            growth += actual.stop == 0x2e3250u;
            ++physical;
        } else if (mode == Mode::guard || mode == Mode::child_guard) {
            require(actual.fault == "Interrupted", "Guard did not stop the write");
            ++interrupted;
        } else if (mode >= Mode::changed) {
            SourceRuntimeMemory bank;
            bank.restore(actual.memory);
            const Word top = row.at("gp")[4];
            const Word final = mode == Mode::second ? data + 0x220u : 0x61200020u;
            require(!actual.children.empty() && actual.stop == 0x31fbf2u &&
                    physics_step_detail::r(bank, top-16, 4) == final, "Stale source after child " + actual.fault);
            if (actual.direct) require(actual.args == 4 && actual.locals == 2 && actual.lanes == 10,
                                       "Reused expired sweep inputs");
            ++mutated;
        } else if (mode == Mode::alias_method) {
            require(actual.stop == data + 0x200u, "Early dynamic target fetch");
        }
        ++checked;
        direct += actual.direct;
    };
    for (const auto &row : rows) {
        compare(row, Mode::normal, row.at("direct"));
    }
    for (auto mode : {Mode::observed, Mode::watched, Mode::stale, Mode::trace, Mode::unsealed, Mode::anchored,
                      Mode::retired, Mode::short_stack, Mode::wrong_thread, Mode::wrong_cursor, Mode::direction,
                      Mode::serial, Mode::missing_method, Mode::missing_stack, Mode::readonly_stack, Mode::wrong_target,
                      Mode::alias_method, Mode::split, Mode::live_float, Mode::active_mmx, Mode::wrong_policy})
        compare(rows[0], mode, false);
    for (auto mode : {Mode::missing_source, Mode::missing_owner, Mode::missing_node, Mode::readonly_edges,
                      Mode::stack_source}) compare(rows[0], mode, true);
    const auto deliveries = Fixture(Mode::observed, 0).run(rows[0], false).stores.size();
    for (Word i = 1; i <= deliveries; ++i) compare(rows[0], Mode::guard, false, i);
    for (std::size_t i = rows.size() - 14; i != rows.size(); ++i) {
        require(rows[i].at("direct") && rows[i].at("stop") == 0x2e3250u, "Missing directed reserve edge");
        for (auto mode : {Mode::changed, Mode::remount, Mode::child_guard, Mode::second}) compare(rows[i], mode, true);
    }
    const auto &stats = *metrics();
    require(stats.calls == stats.direct + stats.declined && stats.stores == stats.direct * 6 &&
            direct == stats.direct && enabled == !!direct, "Counter mismatch");
    std::cout << Json{{"compared", checked}, {"direct", direct}, {"physical", physical}, {"growth", growth},
                      {"ordered", ordered}, {"interrupted", interrupted}, {"mutated", mutated}} << '\n';
    return 0;
} catch (const std::exception &e) { std::cerr << e.what() << '\n'; return 1; }
