// Compiled by tools/validate_native_frame_moving_shape_types_tu15.py.
#include "physics/runtime/native_tu15_frame_moving_shape_types_scope.hpp"
#include "physics/runtime/native_tu15_moving_shape_frame.hpp"
#include "physics/runtime/native_world_constant_queries.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include <ctime>

namespace {
using namespace motion_transfer_test;
namespace types = native_frame_moving_shape_types;
using Owner = native_frame_tick::Owner;
using State = physics_world_runtime_detail::WorldState;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};

#include "moving_shape_reference.inc"

enum class Mode {
    normal, observed, guarded, stopped_store, stopped_guard, stopped_child, stopped_ret,
    replaced, moved_target, interrupted_trace, stale, unsealed, active_fp, wrong_executor,
    root, recursive, bad_extent, watched, short_page, split_stack, missing_method, read_only,
    foreign_owner, wrong_pc, no_controls, active_mmx, changed_image, caller_frame,
    packet, unaligned, depth_change, duplicate, reset, preexisting_trace, count
};

struct Result {
    Abi abi;
    Word cursor, calls;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> events;
    std::vector<Store> stores;
    std::string fault;
};

struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observer;
    const Serial *serial{};
    const Mode mode;
    Word site, method, slot, pc{}, calls{};
    bool compare{}, trace{}, second_trace{}, nested_caller_frame{}, guarding{}, watching{};
    unsigned execution_depth{2};
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;

    struct Required {
        Fixture *world;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            require(&m == &world->bank && call.instruction == world->site && !call.tail &&
                    call.target == world->method, "Wrong selected method");
            ++world->calls;
            if (world->mode == Mode::stopped_child) {
                abi.gp[5] ^= 0x7fffffffu;
                abi.gp[4] -= 8;
                world->pc = call.target;
                throw std::runtime_error("stopped child");
            }
            // A9520 enters World in the live game. Other methods here are
            // checked stand-ins to verify that the caller still dispatches.
            const Word canonical = call.target == 0xa9520 ? 0xa0120 : call.target == 0xab4b0 ? 0x9ddc0 :
                                   call.target == 0x2e8cf0 ? 0x9d900 : 0x9d8e0;
            source_run_physics_world_runtime_impl(m, canonical, abi, SourcePhysicsContactImage::TitleUpdate15,
                                                  controls, world->services, o, true);
        }
        static bool matches(const Services::RequiredOwner &fn, const void *expected) noexcept {
            const auto *p = fn.target<Required>();
            return p && p->world == expected;
        }
    };

    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &active) noexcept {
        const auto &self = *static_cast<const Fixture *>(ctx);
        return self.mode != Mode::stale && &active == &self.services && owner.receipts == &self &&
               &owner.bank == &self.bank && &owner.cursor == &self.pc && &owner.serial == self.serial;
    }
    Owner owner(Serial &counter) {
        serial = &counter;
        return {bank, counter, this, pc, mode == Mode::bad_extent ? input.gp[4] : stack, stack + 4096,
                [](const void *p, Word, std::size_t) noexcept {
                    return static_cast<const Fixture *>(p)->mode != Mode::watched;
                }};
    }
    Word entry() const {
        return input.gp[4] + 0x80u + (mode == Mode::packet ? 16 : mode == Mode::unaligned ? 1 : 0);
    }
    Fixture(const Json &row, Mode test)
        : mode(test), site(row.at("site")), method(row.at("target")), slot(row.at("slot")),
          compare(row.at("compare")) {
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
        if (mode == Mode::active_mmx) {
            input.x87_status &= ~0x3800u;
            input.active_mmx.emplace();
        }
        if (mode == Mode::missing_method) input.gp[site == 0x2e537b ? 2 : 0] = 0x70000000;
        if (mode == Mode::observed || mode == Mode::stopped_store) {
            observer = [this](const Store &event) {
                stores.push_back(event);
                if (mode == Mode::stopped_store) throw std::runtime_error("stopped after PUSH");
            };
        }
        execution_depth = mode == Mode::root ? 1 : mode == Mode::recursive ? 3 : 2;
        if (mode == Mode::reset) vehicle_input_resets.push_back(1);
        trace = mode == Mode::preexisting_trace || mode == Mode::stopped_ret;
        nested_caller_frame = mode == Mode::caller_frame;
        services.instruction = [this](Word value) {
            pc = value;
            if (trace || second_trace) events.push_back(value);
            if (mode == Mode::stopped_ret && value == method + 5) throw std::runtime_error("stopped RET");
        };
        services.instruction_cursor = {&pc, &trace, &second_trace, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::foreign_owner) services.required_owner_policy.owner = &events;
        if (mode == Mode::wrong_executor) services.required_owner_policy.executor = {};
        if (mode == Mode::stopped_child) services.required_owner_policy.matches = nullptr;
        if (mode == Mode::guarded || mode == Mode::stopped_guard) {
            source_runtime_register_write_guard(bank, this, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (mode == Mode::stopped_guard) throw std::runtime_error("PUSH rejected");
            });
            guarding = true;
        }
        if (mode == Mode::interrupted_trace || mode == Mode::wrong_pc || mode == Mode::depth_change ||
            mode == Mode::replaced || mode == Mode::moved_target) {
            source_runtime_register_write_observer(bank, this, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (address != input.gp[4] - 4) return;
                if (mode == Mode::interrupted_trace) second_trace = true;
                if (mode == Mode::depth_change) ++execution_depth;
                if (mode == Mode::wrong_pc) ++pc;
                if (mode == Mode::replaced) {
                    services.required_owner = [owner = Required{this}](auto &m, auto &c, auto &a, auto &o) {
                        owner(m, c, a, o);
                        a.gp[0] = 0x519515;
                    };
                }
                if (mode == Mode::moved_target && slot != address) {
                    const Word changed = method == 0xa9520 ? 0xad390 : 0xa9520;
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

    void invoke(State &s) {
        auto dispatch = [](State &state, Word target, Word caller, bool tail) { state.required(caller, target, tail); };
        native_moving_shape_frame::Process<State> frame{{s}};
        switch (site) {
        case 0x2e537b: frame.shape_type<0x2e537b>(s.gp[2] + 20, dispatch); break;
        case 0x2e5497: frame.shape_type<0x2e5497>(s.gp[0] + 20, dispatch); break;
        case 0x2e55ff: frame.shape_type<0x2e55ff>(s.gp[0] + 20, dispatch); break;
        default: throw std::logic_error("Unknown caller");
        }
        if (compare) {
            frame.at(site + 3);
            frame.flags.minus(s.gp[0], site == 0x2e55ff ? 5 : 23, 4);
        }
    }
    Result run(bool enabled) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial number(bank, Serial::Visibility::CallBoundary);
        State s(bank, observer, services, mode == Mode::changed_image ?
                SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15);
        s.load(input);
        const auto before = number.load();
        std::string fault;
        {
            std::optional<types::Scope<Fixture>> scope, nested;
            if (enabled) scope.emplace(owner(number), services, *this,
                mode == Mode::no_controls ? SourcePhysicsFactoryFloatingPoint{0, 0} : controls, entry());
            if (enabled && mode == Mode::duplicate) nested.emplace(owner(number), services, *this, controls, entry());
            try { invoke(s); }
            catch (const std::exception &e) { fault = e.what(); }
        }
        require(!types::Provider::current, "Leaked moving-shape scope");
        return {s.save(), pc, calls, number.load() - before, bank.checkpoint(), events, stores, fault};
    }

    std::uint64_t time_calls(bool direct, unsigned iterations) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial counter(bank, Serial::Visibility::CallBoundary);
        State state(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        state.load(input);
        types::Scope<Fixture> scope(owner(counter), services, *this, controls, entry());
        const auto writes = counter.load();
        const auto now = [] {
            timespec t{};
            if (clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &t)) throw std::runtime_error("CPU clock unavailable");
            return std::uint64_t(t.tv_sec) * 1000000000u + t.tv_nsec;
        };
        const auto start = now();
        for (unsigned n = 0; n < iterations; ++n) {
            state.gp = input.gp;
            state.flags.load(input.eflags);
            invoke(state);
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
    const Word site = current.site, target = current.method;
    require(result.fault.empty() && result.writes == 1, "Expected one committed CALL store");
    require(result.cursor == (current.compare ? site + 3 : target + 5), "RET or CMP cursor");
    for (const auto &r : row.at("banks")) {
        auto bytes = decode(r.at("before"));
        const Word base = r.at("address");
        if (base == stack) {
            const auto &store = row.at("write");
            const auto after = decode(store[3]);
            const auto offset = store[1].get<Word>() - base;
            require(store[0] == site && offset == current.input.gp[4] - 4 - base && after.size() == 4 &&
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
        constexpr unsigned iterations = 25000;
        const bool direct = !std::getenv("HALO2_REFERENCE_FRAME_MOVING_SHAPE_TYPES");
        std::uint64_t selected{}, other{};
        for (const auto &row : rows) {
            if (row.at("variant") != 0) continue;
            Fixture sample(row, Mode::normal);
            if (sample.method == 0xa9520) selected += sample.time_calls(direct, iterations);
            if (sample.method == 0xad390) other += sample.time_calls(false, iterations);
        }
        require(selected && other, "Missing CPU samples");
        std::cout << Json{{"per_route",3 * iterations},{"selected",double(selected) / (3 * iterations)},
                          {"other",double(other) / (3 * iterations)}} << '\n';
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
            const bool selected = active && candidate.method == 0xa9520 &&
                (mode == Mode::normal || mode == Mode::guarded || mode == Mode::moved_target);
            if (!same(checked.abi, actual.abi) || checked.memory != actual.memory ||
                checked.cursor != actual.cursor || checked.events != actual.events ||
                checked.writes != actual.writes || checked.fault != actual.fault || checked.stores != actual.stores ||
                checked.calls != actual.calls + unsigned(selected)) {
                differences(checked.abi, actual.abi);
                std::cerr << "case " << row.at("id") << " mode " << n << " calls " << checked.calls << "/"
                          << actual.calls << " faults " << checked.fault << "/" << actual.fault << '\n';
                throw std::runtime_error("Checked dispatch differs");
            }
            if (mode == Mode::normal) {
                physical(row, candidate, actual);
                if (candidate.slot == candidate.input.gp[4] - 4) ++aliases;
            }
            if (mode == Mode::stopped_child) require(actual.fault == "stopped child", "Lost child stop");
            if (mode == Mode::stopped_ret) require(actual.fault == "stopped RET" &&
                actual.cursor == candidate.method + 5 && actual.abi.gp[4] == candidate.input.gp[4] - 4, "Lost RET stop");
            if (mode == Mode::stopped_guard) require(actual.writes == 0 && !actual.fault.empty(), "Guard prefix");
            if (mode == Mode::stopped_store) require(actual.writes == 1 && !actual.fault.empty(), "Observer prefix");
            if (mode == Mode::replaced) require(actual.calls == 1 && actual.abi.gp[0] == 0x519515, "Replaced owner");
            ++comparisons;
            stopped += !actual.fault.empty();
            direct += selected;
        }
    }
    const auto *stats = types::counts();
    require(stats && stats->direct == direct && stats->calls == stats->direct + stats->policy + stats->inputs &&
            stats->direct == stats->first + stats->second + stats->refresh, "Shape type accounting");
    std::cout << Json{{"comparisons",comparisons},{"direct",direct},{"stopped",stopped},{"aliases",aliases},
                      {"policy",stats->policy},{"inputs",stats->inputs},{"calls",stats->calls},
                      {"first",stats->first},{"second",stats->second},{"refresh",stats->refresh}} << '\n';
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
