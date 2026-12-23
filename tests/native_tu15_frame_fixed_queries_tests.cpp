// Compiled by tools/validate_native_frame_fixed_queries_tu15.py.
#include "physics/runtime/native_tu15_frame_fixed_queries_scope.hpp"
#include "physics/runtime/native_tu15_entry_kind.hpp"
#include "physics/runtime/native_tu15_update_motion.hpp"
#include "rendering/effects/native_tu15_particle_birth_interface.hpp"
#include "rendering/renderer/native_tu15_object_lights.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include "component_tick.inc"

namespace {
using namespace motion_transfer_test;
namespace fixed = native_frame_fixed_queries;
using Owner = native_frame_tick::Owner;
using State = physics_world_runtime_detail::WorldState;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};

enum class Mode {
    normal, observed, stopped_store, guarded, stopped_guard, moved_target, stopped_child,
    replaced, preexisting_trace, activated_trace, stale, unsealed, active_fp, wrong_executor,
    nested, bad_extent, watched, short_page, split_stack, missing_method, read_only,
    foreign_owner, wrong_pc, other_table, no_controls, active_mmx, changed_image, caller_frame, count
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
    Word site, method, method_slot, pc{}, calls{};
    bool trace{}, second_trace{}, nested_caller_frame{}, guarding{}, watching{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;

    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            require(&m == &self->bank && call.instruction == self->site && !call.tail &&
                    call.target == self->method, "Wrong selected method");
            ++self->calls;
            if (self->mode == Mode::stopped_child) {
                abi.gp[5] ^= 0x7fffffff;
                abi.gp[4] -= 8;
                self->pc = call.target;
                throw std::runtime_error("stopped child");
            }
            native_object_queries::required_result(m, abi, controls, self->services, o, call.target,
                                                   native_object_queries::result_for(call.target));
        }
        static bool matches(const Services::RequiredOwner &fn, const void *expected) noexcept {
            const auto *p = fn.target<Required>();
            return p && p->self == expected;
        }
    };
    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &active) noexcept {
        const auto &self = *static_cast<const Fixture *>(ctx);
        return self.mode != Mode::stale && &active == &self.services && owner.receipts == &self &&
               &owner.bank == &self.bank && &owner.cursor == &self.pc && &owner.serial == self.serial;
    }
    void put(Word address, Word value) { bank.write(address, std::as_bytes(std::span(&value, 1))); }
    Fixture(const Json &row, Mode test) : mode(test), site(row.at("site")), method(row.at("target")),
                                         method_slot(row.at("slot")) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000u;
        floating(input, row.at("before_fp"));
        for (auto &r : row.at("banks")) {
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
        if (mode == Mode::active_mmx) input.active_mmx.emplace();
        if (mode == Mode::other_table) { method = 0xad740; put(method_slot, method); }
        if (mode == Mode::missing_method) {
            if (site == 0x1d8ec2) put(0x61000380, 0x70000000);
            else input.gp[row.at("base").get<unsigned>()] = 0x70000000;
        }
        if (mode == Mode::observed || mode == Mode::stopped_store) {
            observer = [this](const Store &event) {
                stores.push_back(event);
                if (mode == Mode::stopped_store) throw std::runtime_error("stopped after PUSH");
            };
        }
        trace = mode == Mode::preexisting_trace;
        nested_caller_frame = mode == Mode::caller_frame;
        execution_depth = mode == Mode::nested ? 2 : 1;
        services.instruction = [this](Word value) {
            pc = value;
            if (trace || second_trace) events.push_back(pc);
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
        if (mode == Mode::activated_trace || mode == Mode::wrong_pc ||
            mode == Mode::replaced || mode == Mode::moved_target) {
            source_runtime_register_write_observer(bank, this, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (address != input.gp[4] - 4) return;
                if (mode == Mode::activated_trace) second_trace = true;
                if (mode == Mode::wrong_pc) ++pc;
                if (mode == Mode::replaced) {
                    services.required_owner = [owner = Required{this}](auto &m, auto &c, auto &a, auto &o) {
                        owner(m, c, a, o);
                        a.gp[0] = 0x519515;
                    };
                }
                if (mode == Mode::moved_target && method_slot != address) put(method_slot, 0xad740u);
            });
            watching = true;
        }
    }
    ~Fixture() {
        if (guarding) source_runtime_unregister_write_guard(bank, this);
        if (watching) source_runtime_unregister_write_observer(bank, this);
    }

    void invoke(State &s) {
        auto dispatch = [](State &state, Word target, Word caller, bool tail = false) {
            state.required(caller, target, tail);
        };
        auto unused = [](State &) { throw std::logic_error("Unexpected earlier child"); };
        switch (site) {
        case 0x1d705e: case 0x1d721c: {
            using Tick = native_object_component_tick::Frame<State, decltype(dispatch)>;
            Tick owner(s, dispatch, nullptr, &pc);
            owner.call_motion_type(site, site + 3, site == 0x1d705e ? Tick::edx : Tick::eax);
            break;
        }
        case 0x1d9f87: {
            native_entry_kind_detail::Kind<State, decltype(dispatch)> owner(s, &pc, nullptr, dispatch);
            owner.load();
            typename decltype(owner)::Kept kept{};
            owner.kind(owner.read(site, owner.gp[2] + 24, 4), kept);
            owner.publish(pc);
            break;
        }
        case 0x11826c: {
            using Empty = decltype(unused);
            native_object_lights_detail::Adapter<State, decltype(dispatch), Empty, Empty, Empty>
                owner(s, &pc, nullptr, dispatch, unused, unused, unused);
            owner.load();
            native_object_lights_detail::Kept kept{};
            owner.type(owner.gp[1], owner.read(site, owner.gp[0] + 24, 4), kept);
            owner.publish(pc);
            break;
        }
        case 0x1d8ec2: {
            native_update_motion::Frame<0x1d8eb0, State> owner(s, &pc, nullptr);
            owner.motion_kind(dispatch);
            break;
        }
        case 0x25126e: {
            native_world_leaves_detail::Port<State> port(s, {&pc, {}}, nullptr);
            native_particle_birth_interface_detail::BirthInterface owner{port, unused, dispatch};
            owner.call_method(port.gp[0] + 20, site, site + 3);
            break;
        }
        default: throw std::logic_error("Unknown caller");
        }
    }

    Result run(bool enabled) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial serial_number(bank, Serial::Visibility::CallBoundary);
        serial = &serial_number;
        Owner permit{bank, serial_number, this, pc, mode == Mode::bad_extent ? input.gp[4] : stack,
                     stack + 0x1000, [](const void *p, Word, std::size_t) noexcept {
                         return static_cast<const Fixture *>(p)->mode != Mode::watched;
                     }};
        State s(bank, observer, services, mode == Mode::changed_image ?
                SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15);
        s.load(input);
        const auto before = serial->load();
        std::string fault;
        {
            std::optional<fixed::Scope<Fixture>> scope, nested;
            if (enabled) scope.emplace(permit, services, *this, controls);
            if (enabled && mode == Mode::no_controls)
                nested.emplace(permit, services, *this, SourcePhysicsFactoryFloatingPoint{0, 0});
            try { invoke(s); }
            catch (const native_move_queries::Resume &) { fault = "resume"; }
            catch (const std::exception &e) { fault = e.what(); }
        }
        require(!fixed::Provider::current, "Leaked fixed query scope");
        return {s.save(), pc, calls, serial->load() - before, bank.checkpoint(), events, stores, fault};
    }

    std::uint64_t time_calls(bool direct, unsigned iterations) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial counter(bank, Serial::Visibility::CallBoundary);
        serial = &counter;
        Owner owner{bank, counter, this, pc, stack, stack + 4096,
                    [](const void *, Word, std::size_t) noexcept { return true; }};
        State state(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        state.load(input);
        fixed::Scope<Fixture> scope(owner, services, *this, controls);
        const auto writes = counter.load();
        const auto start = std::chrono::steady_clock::now();
        for (unsigned n = 0; n < iterations; ++n) {
            state.gp = input.gp;
            state.flags.load(input.eflags);
            invoke(state);
        }
        const auto elapsed = std::chrono::steady_clock::now() - start;
        require(calls == (direct ? 0 : iterations) && counter.load() - writes == iterations,
                "Unexpected timing route");
        return std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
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
    const Word site = row.at("site"), target = row.at("target");
    require(result.fault.empty() && result.writes == 1, "Expected one committed CALL store");
    require(result.cursor == (site == 0x1d8ec2 ? 0x1d8ecd : target + (site == 0x25126e ? 3 : 5)), "RET cursor");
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
    require(argc == 3, "Expected input file and direct/control selector");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    if (std::string_view(argv[2]) == "bench") {
        constexpr unsigned iterations = 10000;
        const bool direct = !std::getenv("HALO2_REFERENCE_FRAME_FIXED_QUERIES");
        std::uint64_t ns{};
        for (unsigned i = 0; i < 12; ++i) {
            Fixture sample(rows.at(i), Mode::normal);
            ns += sample.time_calls(direct, iterations);
        }
        std::cout << Json{{"calls",iterations * 12},{"ns",double(ns) / (iterations * 12)}} << '\n';
        return 0;
    }
    const bool active = std::string_view(argv[2]) == "direct";
    std::uint64_t comparisons{}, direct{}, stopped{}, aliases{};
    for (const auto &row : rows) {
        const unsigned modes = active && row.at("id").get<unsigned>() < 12 ? unsigned(Mode::count) : 1;
        for (unsigned n = 0; n < modes; ++n) {
            const auto mode = Mode(n);
            Fixture baseline(row, mode), candidate(row, mode);
            const auto checked = baseline.run(false), actual = candidate.run(true);
            const bool expected_direct = active && (mode == Mode::normal || mode == Mode::guarded ||
                                                     mode == Mode::moved_target);
            if (!same(checked.abi, actual.abi) || checked.memory != actual.memory ||
                checked.cursor != actual.cursor || checked.events != actual.events ||
                checked.writes != actual.writes || checked.fault != actual.fault || checked.stores != actual.stores ||
                checked.calls != actual.calls + unsigned(expected_direct)) {
                differences(checked.abi, actual.abi);
                std::cerr << "case " << row.at("id") << " mode " << n << " calls " << checked.calls << "/"
                          << actual.calls << " faults " << checked.fault << "/" << actual.fault << '\n';
                throw std::runtime_error("Checked dispatch differs");
            }
            if (mode == Mode::normal) {
                physical(row, candidate, actual);
                if (candidate.method_slot == candidate.input.gp[4] - 4) ++aliases;
            }
            if (mode == Mode::stopped_child) require(actual.fault == "stopped child", "Lost child stop");
            if (mode == Mode::stopped_guard) require(actual.writes == 0 && !actual.fault.empty(), "Guard prefix");
            if (mode == Mode::stopped_store) require(actual.writes == 1 && !actual.fault.empty(), "Observer prefix");
            if (mode == Mode::replaced) require(actual.calls == 1, "Replaced owner was skipped");
            ++comparisons;
            stopped += !actual.fault.empty();
            direct += expected_direct;
        }
    }
    const auto *stats = fixed::counts();
    require(stats && stats->direct == direct && stats->calls == stats->direct + stats->policy + stats->inputs &&
            stats->direct == stats->clamp + stats->acceleration + stats->motion + stats->kind +
                             stats->lights + stats->particle, "Fixed query accounting");
    std::cout << Json{{"comparisons",comparisons},{"direct",direct},{"stopped",stopped},{"aliases",aliases},
                      {"policy",stats->policy},{"inputs",stats->inputs},{"calls",stats->calls},
                      {"clamp",stats->clamp},{"acceleration",stats->acceleration},{"motion",stats->motion},
                      {"kind",stats->kind},{"lights",stats->lights},{"particle",stats->particle}} << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
