// Compiled by tools/validate_native_frame_local_shape_types_tu15.py.
#include "physics/runtime/native_tu15_world_leaves.hpp"
#include "physics/runtime/native_tu15_live_support_fp_scope.hpp"
#include "physics/runtime/native_world_constant_queries.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include <ctime>

namespace {
using namespace motion_transfer_test;
namespace types = native_frame_local_shape_types;
namespace leaves = native_world_leaves_detail;
using Exchange = native_collection_exchange::Scope;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};
#include "shape_reference.inc"
using State = ObservedWorldState;

enum class Mode {
    normal, observed, guarded, stopped_store, stopped_guard, stopped_child, stopped_ret, changed_slot,
    activated_trace, active_fp, active_mmx, short_page, split_stack, missing_method, read_only, wrong_pc,
    unselected, changed_image, trace, routed, traversal, unsealed, replaced, executor, changed_sites,
    unsealed_after, switched_cursor, wrong_bank, count
};

struct Result {
    Abi abi;
    Word cursor, calls, status;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> events;
    std::vector<Store> stores;
    std::string fault;
};

struct Fixture {
    SourceRuntimeMemory bank, other;
    Services services;
    Abi input{};
    Observer observer;
    const Mode mode;
    Word site, method, slot, pc{}, calls{}, alternate{};
    bool trace{}, second_trace{}, guarding{}, watching{};
    std::vector<Word> events;
    std::vector<Store> stores;
    bool anchors(Word, std::size_t) const noexcept { return false; }
    bool collection() const { return site == 0x304492 || site == 0x30449a; }
    Word canonical() const { return site - (collection() ? 0x3ae0u : 0x3b00u); }

    struct Required {
        Fixture *world;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            require(&m == &world->bank && call.instruction == 0x3009b2 && call.target == 0xae690 &&
                    !call.tail, "Unexpected nonlocal dispatch");
            selected_live(m, call.target, abi, controls, world->services, o);
        }
    };
    [[gnu::noinline]] void dispatch(State &s, Word target, Word caller) {
        require(method == target && caller == canonical(), "Wrong table selection or canonical PC");
        ++calls;
        switch (target) {
        case 0xa9520: return run_a0120(s);
        case 0xab4b0: return run_9ddc0(s);
        case 0xad390: return run_9d8e0(s);
        case 0x2e8cf0: return run_9d900(s);
        case 0xae690: return s.required(caller, target, false);
        default: throw std::logic_error("Unknown shape method");
        }
    }

    Fixture(const Json &row, Mode test)
        : mode(test), site(row.at("site")), method(row.at("target")), slot(row.at("slot")) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000u;
        floating(input, row.at("before_fp"));
        for (const auto &r : row.at("banks")) {
            const Word base = r.at("address");
            auto bytes = decode(r.at("before"));
            if (mode == Mode::short_page && base == stack) {
                bank.mount(base + 8, std::span(bytes).subspan(8), Access::ReadWrite, "partial stack");
            } else if (mode == Mode::split_stack && base == stack) {
                const Word n = input.gp[4] - base - 2;
                bank.mount(base, std::span(bytes).first(n), Access::ReadWrite, "split begin");
                bank.mount(base + n, std::span(bytes).subspan(n), Access::ReadWrite, "split end");
            } else {
                bank.mount(base, bytes, mode == Mode::read_only && base == stack ?
                           Access::ReadOnly : Access::ReadWrite, "TU1.5 fixture");
            }
        }
        if (mode == Mode::active_fp) { input.x87_depth = 1; input.x87[0] = 33.125L; }
        if (mode == Mode::active_mmx) { input.x87_status &= ~0x3800u; input.active_mmx.emplace(); }
        if (mode == Mode::missing_method) input.gp[row.at("base").get<unsigned>()] = 0x70000000;
        if (mode == Mode::observed || mode == Mode::stopped_store) {
            observer = [this](const Store &event) {
                stores.push_back(event);
                if (mode == Mode::stopped_store) throw std::runtime_error("stopped after PUSH");
            };
        }
        trace = mode == Mode::stopped_child || mode == Mode::stopped_ret;
        services.instruction = [this](Word value) {
            pc = value;
            if (trace || second_trace) events.push_back(value);
            if (mode == Mode::stopped_child && value == method) throw std::runtime_error("stopped MOV");
            if (mode == Mode::stopped_ret && value == method + 5) throw std::runtime_error("stopped RET");
        };
        services.instruction_cursor = {&pc, &trace, &second_trace, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::guarded || mode == Mode::stopped_guard) {
            source_runtime_register_write_guard(bank, this, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (mode == Mode::stopped_guard) throw std::runtime_error("PUSH rejected");
            });
            guarding = true;
        }
        if (mode == Mode::activated_trace || mode == Mode::wrong_pc || mode == Mode::changed_slot ||
            (mode >= Mode::replaced && mode <= Mode::switched_cursor)) {
            source_runtime_register_write_observer(bank, this, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (address != input.gp[4] - 4) return;
                if (mode == Mode::activated_trace) second_trace = true;
                if (mode == Mode::wrong_pc) ++pc;
                if (mode == Mode::replaced)
                    services.instruction = [this](Word value) { events.push_back(value); pc = value; };
                if (mode == Mode::executor) services.instruction_cursor.executor = {};
                if (mode == Mode::changed_sites) services.instruction_cursor.literal_service_sites = false;
                if (mode == Mode::unsealed_after) services.immutable_instruction_cursor = {};
                if (mode == Mode::switched_cursor) services.instruction_cursor.position = &alternate;
                if (mode == Mode::changed_slot && slot != address) {
                    const Word changed = method == 0xa9520 ? 0xab4b0 : 0xa9520;
                    bank.write(slot, std::as_bytes(std::span(&changed, 1)));
                }
            });
            watching = true;
        }
    }
    ~Fixture() {
        if (guarding) source_runtime_unregister_write_guard(bank, this);
        if (watching) source_runtime_unregister_write_observer(bank, this);
    }
    [[gnu::noinline]] void invoke(State &s) {
        auto route = [this](State &state, Word target, Word caller) { dispatch(state, target, caller); };
        struct Children { decltype(route) dispatch; } children{route};
        leaves::Trace<State> log;
        leaves::Port<State> port{s, {&pc, {}}, mode == Mode::trace ? &log : nullptr};
        try {
            if (collection()) {
                const auto top = s.gp[4];
                leaves::CollectionAgentAbi<State, Children> owner{port, children, top, s.gp[5]};
                owner.virtual_call<true>(site, port.gp[site == 0x304492 ? 2 : 0] + 20, site + 3, canonical(), top);
            } else {
                using enum native_world_leaves::swept_pair::TypeQuery;
                leaves::SweptPairAbi<State, Children> owner{port, children, s.gp[4], s.gp[5]};
                owner.shape_type(site == 0x2e5010 ? shape_a : site == 0x2e512c ? shape_b : cache_b,
                                 s.gp[1], s.gp[site == 0x2e5010 ? 0 : 2]);
            }
            require(s.gp == port.gp, "Local child did not publish its register result");
            if (mode == Mode::trace)
                require(log.calls.size() == 1 && log.calls[0].target == method, "Missing verification child");
        } catch (...) {
            s.gp = port.gp;
            s.flags = port.flags;
            throw;
        }
        s.gp = port.gp;
        s.flags = port.flags;
    }
    Result run(bool enabled) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial counter(bank, Serial::Visibility::CallBoundary);
        State s(bank, observer, services, mode == Mode::changed_image ?
                SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15);
        s.selected_observation_pcs = mode != Mode::unselected;
        s.load(input);
        const auto before = counter.load();
        std::string fault;
        {
            std::optional<Exchange> scope;
            if (enabled) scope.emplace(mode == Mode::wrong_bank ? other : bank, counter, services, *this,
                mode == Mode::traversal ? Exchange::Access::traversal : Exchange::Access::collection,
                mode == Mode::routed ? Exchange::TraversalCalls::routed : Exchange::TraversalCalls::world);
            try { invoke(s); }
            catch (const std::exception &e) { fault = e.what(); }
        }
        return {s.save(), pc, calls, s.fp.status, counter.load() - before, bank.checkpoint(), events, stores, fault};
    }

    // Exercise the source World instruction callback in the isolated CPU
    // comparison. None of the leaf PCs request clocks or device services.
    struct Inert {
        void require_executor() { throw std::logic_error("Unexpected service"); }
        Word milliseconds() { throw std::logic_error("Unexpected clock"); }
    };
    enum class SourceExecutionInputKind { Milliseconds };
    Word source_execution_input(SourceRuntimeMemory &, SourceExecutionInputKind, Word, auto) {
        throw std::logic_error("Unexpected input");
    }
    void put(SourceRuntimeMemory &, Word, Word) { throw std::logic_error("Unexpected write"); }
    Word &last_instruction = pc;
    std::thread::id main_thread = std::this_thread::get_id();
    bool canonical_cache{true}, sound_timing_active{};
    bool &first_person_phase_active = trace, &weapon_effect_phase_active = second_trace;
    std::vector<Word> first_person_phase_trace, weapon_effect_phase_trace;
    Inert *execution_inputs{}, *clocks{};
    Word native_tick_count{}, tick_adjustment{};
#include "shape_clock.inc"

    std::uint64_t time_calls(bool direct, unsigned iterations) {
        actual_callback();
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial counter(bank, Serial::Visibility::CallBoundary);
        State s(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        s.load(input);
        s.selected_observation_pcs = true;
        Exchange scope(bank, counter, services, *this, Exchange::Access::collection, Exchange::TraversalCalls::world);
        const auto writes = counter.load();
        const auto now = [] {
            timespec t{};
            if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t)) throw std::runtime_error("CPU clock unavailable");
            return std::uint64_t(t.tv_sec) * 1000000000u + t.tv_nsec;
        };
        const auto start = now();
        for (unsigned n = 0; n < iterations; ++n) {
            s.gp = input.gp;
            s.flags.load(input.eflags);
            invoke(s);
        }
        const auto elapsed = now() - start;
        require(calls == (direct ? 0 : iterations) && counter.load() - writes == iterations, "Timing route");
        return elapsed;
    }
};

void physical(const Json &row, Fixture &current, const Result &result) {
    Abi expected = current.input;
    expected.gp = row.at("final_gp");
    expected.eflags = row.at("final_eflags");
    expected.xmm = row.at("final_xmm");
    floating(expected, row.at("final_fp"));
    if (!same(expected, result.abi)) {
        differences(expected, result.abi);
        throw std::runtime_error("Original CPU differs");
    }
    require(result.fault.empty() && result.writes == 1, "Expected one committed CALL store");
    require(result.cursor == current.method + 5, "RET cursor");
    for (const auto &r : row.at("banks")) {
        auto bytes = decode(r.at("before"));
        const Word base = r.at("address");
        if (base == stack) {
            const auto &store = row.at("write");
            const auto after = decode(store[3]);
            const auto offset = store[1].get<Word>() - base;
            require(store[0] == current.site && offset == current.input.gp[4] - 4 - base && after.size() == 4 &&
                    std::ranges::equal(decode(store[2]), std::span(bytes).subspan(offset, 4)), "CALL preimage");
            std::memcpy(bytes.data() + offset, after.data(), 4);
        }
        require(std::ranges::equal(bytes, current.bank.view(base, bytes.size())), "Original memory differs");
    }
}
} // namespace

int main(int argc, char **argv) try {
    require(argc == 3, "Expected input file and selector");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    if (std::string_view(argv[2]) == "bench") {
        constexpr unsigned iterations = 24000;
        const bool active = !std::getenv("HALO2_REFERENCE_FRAME_LOCAL_SHAPE_TYPES");
        Json samples = Json::object();
        for (const auto &row : rows) {
            if (row.at("variant") != 0) continue;
            Fixture sample(row, Mode::normal);
            const bool selected = sample.method == 0xa9520 || sample.method == 0xab4b0;
            auto key = sample.collection() ? std::string("collection") : "swept";
            if (!selected) key += sample.method == 0xae690 ? "_required" : "_other";
            samples[key].push_back(double(sample.time_calls(active && selected, iterations)) / iterations);
        }
        std::cout << samples << '\n';
        return 0;
    }
    const bool active = std::string_view(argv[2]) == "direct";
    std::uint64_t comparisons{}, direct{}, stopped{}, aliases{};
    for (const auto &row : rows) {
        const unsigned modes = active && (row.at("variant") == 0 || row.at("variant") == 5) ?
            unsigned(Mode::count) : 1;
        for (unsigned n = 0; n < modes; ++n) {
            const auto mode = Mode(n);
            Fixture baseline(row, mode), candidate(row, mode);
            const auto checked = baseline.run(false), actual = candidate.run(true);
            const bool selected = active && (candidate.method == 0xa9520 || candidate.method == 0xab4b0) &&
                (mode == Mode::normal || mode == Mode::guarded || mode == Mode::changed_slot || mode == Mode::active_fp);
            if (!same(checked.abi, actual.abi) || checked.memory != actual.memory ||
                checked.cursor != actual.cursor || checked.events != actual.events ||
                checked.writes != actual.writes || checked.fault != actual.fault || checked.stores != actual.stores ||
                checked.calls != actual.calls + unsigned(selected) || checked.status != actual.status) {
                differences(checked.abi, actual.abi);
                std::cerr << "case " << row.at("id") << " mode " << n << " calls " << checked.calls << "/"
                          << actual.calls << " faults " << checked.fault << "/" << actual.fault << '\n';
                throw std::runtime_error("Checked dispatch differs");
            }
            if (mode == Mode::normal) {
                physical(row, candidate, actual);
                if (candidate.slot == candidate.input.gp[4] - 4) ++aliases;
            }
            if (mode == Mode::stopped_child) require(actual.fault == "stopped MOV", "Lost child stop");
            if (mode == Mode::stopped_ret) require(actual.fault == "stopped RET" &&
                actual.cursor == candidate.method + 5 && actual.abi.gp[4] == candidate.input.gp[4] - 4, "Lost RET stop");
            if (mode == Mode::stopped_guard) require(actual.writes == 0 && !actual.fault.empty(), "Guard prefix");
            if (mode == Mode::stopped_store) require(actual.writes == 1 && !actual.fault.empty(), "Observer prefix");
            if (mode == Mode::replaced) require(actual.calls == 1 && actual.events.size() >= 5, "Replaced owner");
            ++comparisons;
            stopped += !actual.fault.empty();
            direct += selected;
        }
    }
    const auto *m = types::counts();
    require(m && m->direct == direct && m->calls == m->direct + m->policy + m->inputs + m->other &&
            m->direct == m->collection + m->swept + m->cache && m->direct == m->type_23 + m->type_24,
            "Local shape type accounting");
    std::cout << Json{{"comparisons",comparisons},{"direct",direct},{"stopped",stopped},{"aliases",aliases},
                      {"policy",m->policy},{"inputs",m->inputs},{"calls",m->calls},{"other",m->other},
                      {"collection",m->collection},{"swept",m->swept},{"cache",m->cache},
                      {"type_23",m->type_23},{"type_24",m->type_24}} << '\n';
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
