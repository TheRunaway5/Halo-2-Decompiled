// 2E8C03 through the selected World composition and RET 8.
#include "native_tu15_frame_bound_fixture.hpp"

namespace {
namespace selected {
using namespace physics_world_runtime_detail;
#include "world.inc"
}
enum class Mode {
    normal, observed, watched, guard, retired, trace, stale, unsealed, wrong_thread, wrong_cursor, direction,
    live_float, short_stack, anchor, serial, missing_left, missing_right, missing_input, missing_push,
    readonly_stack, readonly_output, readonly_sources, split, unaligned, wrong_frame, wrong_right,
    change_arg, change_parent, change_row
};
struct Fixture {
    SourceRuntimeMemory memory;
    Services services;
    Observer observer;
    Result result;
    Mode mode;
    bool trace{}, second{}, guarded{};
    Word other{}, interrupt{}, top{};
    bool changed{};
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call, Abi &a,
                        const Observer &o) const {
            require(!call.tail && call.target == 0x2e44d0u && call.instruction == 0x2e8c54u,
                    "Wrong composition caller");
            physics_step_detail::FpScope fp(defaults);
            selected::ObservedWorldState s{m, o, self->services, SourcePhysicsContactImage::TitleUpdate15};
            s.selected_observation_pcs = true;
            s.load(a);
            try { selected::run_2e09e0(s); }
            catch (...) {a = s.save(); throw;}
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
        if (interrupt && result.events.size() == 3 * interrupt) throw std::runtime_error("Interrupted");
        if (changed) return;
        if (mode == Mode::change_arg && result.pc == 0x2e8c4au) {
            changed = true;
            put(top - 8u, data + 0x700u);
        }
        if (mode == Mode::change_parent && result.pc == 0x2e8c34u) {
            changed = true;
            put(data + 0x300u, 0xfefe2233u);
        }
        if (mode == Mode::change_row && result.pc == 0x2e4522u) {
            changed = true;
            put(data + 0x610u, 0x12345678u);
        }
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
        if (mode == Mode::observed) {
            services.instruction_cursor.observation_only_stores = false;
            observer = [this](const Store &s) {result.stores.push_back(s);};
        }
    }
    ~Fixture() {
        if (guarded) source_runtime_unregister_write_guard(memory, &observer);
        if (mode == Mode::watched || mode >= Mode::change_arg)
            source_runtime_unregister_write_observer(memory, &observer);
    }
    void put(Word at, Word value) { memory.write(at, std::as_bytes(std::span(&value, 1))); }
    Result run(const Json &row, bool bound) {
        auto &a = result.abi;
        a.gp = row.at("gp"); a.eflags = row.at("eflags"); a.xmm = row.at("xmm");
        top = a.gp[4];
        const auto &before = row.at("before_fp");
        a.floating_point = FloatingPoint{before[0].get<std::uint16_t>(), before[2].get<Word>()};
        a.x87_status = before[1];
        if (mode == Mode::direction) a.eflags |= 0x400u;
        if (mode == Mode::live_float) { a.x87_depth = 1; a.x87[0] = 1.25L; }
        for (const auto &bank : row.at("banks")) {
            const Word at = bank.at("address");
            auto bytes = decode(bank.at("before"));
            if (at == stack && mode == Mode::missing_push) {
                memory.mount(top, std::span(bytes).subspan(top-at), Access::ReadWrite, "caller");
                continue;
            }
            if (at == stack && (mode == Mode::split || mode == Mode::readonly_output)) {
                const auto words = std::span(bytes);
                const Word split = mode == Mode::split ? top : top + 0x70u;
                memory.mount(at, words.first(split-at), Access::ReadWrite, "callee");
                memory.mount(split, words.subspan(split-at), mode == Mode::split ? Access::ReadWrite : Access::ReadOnly,
                             "caller");
                continue;
            }
            const bool deny = (at == stack && mode == Mode::readonly_stack) ||
                              (at == data && mode == Mode::readonly_sources);
            memory.mount(at, bytes, deny ? Access::ReadOnly : Access::ReadWrite, "compose");
        }
        if (mode == Mode::missing_input) put(data + 0x108, 0x71000000u);
        if (mode == Mode::missing_left) put(data + 0x108, data + 0xfe0u);
        if (mode == Mode::missing_right) { a.gp[0] = data + 0xfe0u; a.gp[6] = data + 0xfd0u; }
        if (mode == Mode::unaligned) { ++a.gp[0]; ++a.gp[6]; }
        if (mode == Mode::wrong_frame) a.gp[5] += 32u;
        if (mode == Mode::wrong_right) ++a.gp[6];
        if (mode == Mode::guard) {
            source_runtime_register_write_guard(memory, &observer, [this](Word at, std::size_t n) {record(at, n);});
            guarded = true;
        }
        if (mode == Mode::watched || mode >= Mode::change_arg)
            source_runtime_register_write_observer(memory, &observer, [this](Word at, std::size_t n) { record(at, n); });
        Serial serial(memory, Serial::Visibility::CallBoundary);
        std::optional<Serial> secondary;
        if (mode == Mode::serial) secondary.emplace(memory);
        const Owner owner{memory, serial, this, result.pc, mode == Mode::short_stack ? top - 20u : stack, stack + 4096u,
            [](const void *f, Word, std::size_t) noexcept {return static_cast<const Fixture *>(f)->mode != Mode::anchor;}};
        if (mode != Mode::readonly_stack) put(top, physics_step_detail::r(memory, top));
        const auto start = serial.load();
        const auto *counts = native_frame_bound_compose::metrics();
        const auto accepted = counts->direct;
        {
            std::optional<Scope> scope;
            if (bound) scope.emplace(owner, this, valid, defaults);
            physics_step_detail::FpScope fp(defaults);
            State s{memory, observer, services, SourcePhysicsContactImage::TitleUpdate15};
            s.load(a);
            try {
                Caller{{{s}}}.step();
                result.stop = 0x2e8c59u;
            } catch (const std::exception &e) {
                result.fault = e.what();
                result.stop = result.pc;
            }
            a = s.save();
        }
        require(!Provider::current, "Escaped grant");
        if (mode >= Mode::change_arg) require(changed, "Operand mutation was missed");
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
    throw std::logic_error("Unexpected array growth from a composition");
}

#include "native_tu15_frame_bound_comparison.inc"

int main(int argc, char **argv) try {
    const auto *counts = native_frame_bound_compose::metrics();
    require(argc == 3 && counts, "Missing composition arguments");
    std::ifstream input(argv[1]);
    const auto rows = Json::parse(input);
    const bool enabled = std::string_view(argv[2]) == "direct";
    std::size_t checked{}, direct{}, interrupted{}, mutated{}, ordered{}, physical_count{}, faults{};
    const auto compare = [&](const Json &row, Mode mode, Word grants, Word ordinal = 0) {
        const auto expected = Fixture(mode, ordinal).run(row, false);
        const auto actual = Fixture(mode, ordinal).run(row, true);
        if (actual.direct != (enabled ? grants : 0) || !same(actual, expected)) {
            std::cerr << "id=" << row.at("id") << " mode=" << unsigned(mode) << " ordinal=" << ordinal
                      << " direct=" << actual.direct << " grants=" << grants << " same=" << same(actual, expected)
                      << " gp=" << Json(actual.abi.gp) << "/" << Json(expected.abi.gp)
                      << " pc=" << actual.pc << "/" << expected.pc
                      << " fault=" << actual.fault << "/" << expected.fault << "\n";
            throw std::runtime_error("Typed and ordinary compositions differ");
        }
        if (mode == Mode::normal || row.value("alignment_fault", false)) {
            if (row.value("alignment_fault", false))
                require(actual.fault == "Original aligned-vector operand is unaligned", "Missing alignment fault");
            ordered += original(row, actual);
            ++physical_count;
        } else if (mode == Mode::guard) {
            require(actual.fault == "Interrupted", "Guard did not stop the write");
            ++interrupted;
        } else if ((mode >= Mode::missing_left && mode <= Mode::readonly_output) || mode == Mode::unaligned) {
            require(!actual.fault.empty(), "Missing fault mode=" + std::to_string(unsigned(mode)) +
                    " final pc=" + std::to_string(actual.pc));
            ++faults;
        } else if (mode >= Mode::change_arg) {
            // A later source mutation must be seen by the real kernel.
            // The optional pure overlay is intentionally blind to it.
            const bool detected = mode == Mode::change_row && native_tu15_leaves::verify_mode();
            const bool matched = detected ? actual.fault == "Native TU1.5 matrix leaf differs from its original body"
                                          : actual.stop == 0x2e8c59u;
            require(matched && actual.events.size() == 24 * 3,
                    "Missing observer mutation mode=" + std::to_string(unsigned(mode)) +
                    " events=" + std::to_string(actual.events.size()) + " fault=" + actual.fault);
            ++mutated;
        }
        ++checked;
        direct += actual.direct;
    };
    for (const auto &row : rows) {
        // A verifier dry run faults before committing any callee stores.
        // Use the observed reference for its physical interruption prefix.
        const bool dry_fault = row.value("alignment_fault", false) && native_tu15_leaves::verify_mode();
        compare(row, dry_fault ? Mode::observed : Mode::normal, row.at("direct"));
    }
    for (auto mode : {Mode::observed, Mode::watched, Mode::retired, Mode::trace, Mode::stale, Mode::unsealed,
                      Mode::wrong_thread, Mode::wrong_cursor, Mode::direction, Mode::live_float, Mode::short_stack,
                      Mode::anchor, Mode::serial, Mode::missing_left, Mode::missing_right, Mode::missing_input,
                      Mode::missing_push, Mode::readonly_stack, Mode::readonly_output, Mode::split, Mode::unaligned,
                      Mode::wrong_frame, Mode::wrong_right, Mode::change_arg, Mode::change_parent, Mode::change_row})
        compare(rows[1], mode, 0);
    compare(rows[1], Mode::readonly_sources, 1);
    for (Word ordinal = 1; ordinal <= 23; ++ordinal) compare(rows[1], Mode::guard, 0, ordinal);
    require(counts->calls == counts->direct + counts->declined && counts->arguments == 2 * counts->direct &&
            counts->vectors == 20 * counts->direct && counts->stores == 23 * counts->direct &&
            direct == counts->direct && enabled == !!direct, "Composition counter mismatch");
    std::cout << Json{{"compared", checked}, {"direct", direct}, {"physical", physical_count},
                      {"faults", faults}, {"ordered", ordered}, {"interrupted", interrupted},
                      {"mutated", mutated}} << '\n';
    return 0;
} catch (const std::exception &e) {std::cerr << e.what() << '\n'; return 1;}
