// Compiled by tools/validate_native_frame_contact_material_tu15.py.
#include "physics/runtime/native_tu15_frame_contact_material_scope.hpp"
#include "physics/runtime/native_tu15_physics_capsule_sweep.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace material = native_frame_contact_material;
namespace sweep = native_physics_capsule_sweep_detail;
using Owner = native_frame_tick::Owner;
using State = physics_world_runtime_detail::WorldState;
struct Selected : State {
    using WorldState::WorldState;
    bool selected_observation_pcs = true;
};
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};
constexpr Word caller = 0x18557eu, target = 0x1f66d0u;
enum class Mode {
    normal, observed, stopped_call, stopped_save, stopped_result, observer, guarded, guarded_result, every,
    replaced, stopped_child, trace, trace_after_push, stale, unsealed, active_fp, active_mmx, direction,
    wrong_executor, nested, bad_extent, watched_save, watched_result, split_stack, split_input, read_only,
    foreign_owner, wrong_pc, invalid_controls, changed_image, caller_frame, reset, changed_key,
    missing_shape, missing_table, missing_default, adapter_trace, unwind, bad_output, bad_shape, count
};

struct Result {
    Abi abi;
    Word pc, calls, object, shape, publication_flags, publication_eax;
    std::uint64_t serial;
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
    Mode mode;
    Word pc{}, calls{}, object{}, shape{}, publication_flags{}, publication_eax{};
    bool trace{}, second_trace{}, nested_caller_frame{}, guarding{}, watching{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;

    // Same World ABI entry, selected instruction PCs and fault return as
    // source_run_physics_world_runtime_selected_observations, canonical 1F1DE0.
    struct Required {
        Fixture *fixture;
        void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &observe) const {
            auto &f = *fixture;
            require(&memory == &f.bank && !call.tail && call.instruction == caller && call.target == target,
                    "Incorrect material owner");
            ++f.calls;
            if (f.mode == Mode::stopped_child) {
                abi.gp[3] ^= 0x5500u;
                abi.gp[4] -= 4u;
                f.pc = target;
                throw std::runtime_error("stopped child");
            }
            physics_step_detail::FpScope scope(controls);
            Selected child(memory, observe, f.services, SourcePhysicsContactImage::TitleUpdate15);
            child.load(abi);
            try { native_object_queries::Material<Selected>{{child}}.material(); }
            catch (...) { abi = child.save(); throw; }
            abi = child.save();
        }
        static bool matches(const Services::RequiredOwner &fn, const void *expected) noexcept {
            const auto *p = fn.target<Required>();
            return p && p->fixture == expected;
        }
    };

    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &active) noexcept {
        const auto &f = *static_cast<const Fixture *>(ctx);
        return f.mode != Mode::stale && &active == &f.services && owner.receipts == &f &&
               &owner.bank == &f.bank && &owner.cursor == &f.pc && &owner.serial == f.serial;
    }
    static bool unwatched(const void *ctx, Word at, std::size_t bytes) noexcept {
        const auto &f = *static_cast<const Fixture *>(ctx);
        if (f.mode == Mode::watched_save && at == f.input.gp[4] - 8 && bytes == 8) return false;
        if (f.mode == Mode::watched_result && at == f.input.gp[4] + 20 && bytes == 2) return false;
        return true;
    }
    void put(Word address, Word value) { bank.write(address, std::as_bytes(std::span(&value, 1))); }

    Fixture(const Json &row, Mode test) : mode(test) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000u;
        floating(input, row.at("before_fp"));
        for (const auto &r : row.at("banks")) {
            const Word base = r.at("address");
            auto bytes = decode(r.at("before"));
            if (mode == Mode::missing_default && base == 0x55d000) continue;
            if ((mode == Mode::split_stack && base == stack) ||
                (mode == Mode::split_input && base == 0x61000000u)) {
                const auto split = base == stack ? input.gp[4] - base - 6 : input.gp[3] - base + 29;
                bank.mount(base, std::span(bytes).first(split), Access::ReadWrite, "split begin");
                bank.mount(base + split, std::span(bytes).subspan(split), Access::ReadWrite, "split end");
            } else {
                bank.mount(base, bytes, mode == Mode::read_only && base == stack ?
                            Access::ReadOnly : Access::ReadWrite, "original fixture");
            }
        }
        if (mode == Mode::active_fp) { input.x87_depth = 1; input.x87[0] = 33.125L; }
        if (mode == Mode::active_mmx) { input.x87_status &= ~0x3800u; input.active_mmx.emplace(); }
        if (mode == Mode::direction) input.eflags |= 0x400u;
        if (mode == Mode::missing_shape) input.gp[3] = 0x65000000u;
        if (mode == Mode::missing_table) {
            put(input.gp[3]+28, 0x44u);
            put(0x4f0414, 0x65000000u);
        }
        if (mode == Mode::observed || mode == Mode::stopped_call || mode == Mode::stopped_save ||
            mode == Mode::stopped_result) {
            observer = [this](const Store &event) {
                stores.push_back(event);
                if ((mode == Mode::stopped_call && stores.size() == 1) ||
                    (mode == Mode::stopped_save && stores.size() == 2) ||
                    (mode == Mode::stopped_result && stores.size() == 3))
                    throw std::runtime_error("stopped committed store");
            };
        }
        trace = mode == Mode::trace;
        nested_caller_frame = mode == Mode::caller_frame;
        execution_depth = mode == Mode::nested ? 2 : 1;
        if (mode == Mode::reset) vehicle_input_resets.push_back(3);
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
        if (mode == Mode::guarded || mode == Mode::guarded_result) {
            source_runtime_register_write_guard(bank, &guarding, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (mode == Mode::guarded_result && bytes == 2) throw std::runtime_error("blocked result");
            });
            guarding = true;
        }
        if (mode == Mode::observer || mode == Mode::replaced || mode == Mode::trace_after_push ||
            mode == Mode::wrong_pc || mode == Mode::changed_key) {
            source_runtime_register_write_observer(bank, &watching, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (address != input.gp[4] - 4) return;
                if (mode == Mode::trace_after_push) second_trace = true;
                if (mode == Mode::wrong_pc) ++pc;
                if (mode == Mode::changed_key) put(input.gp[3]+24, 0xffffu);
                if (mode == Mode::replaced) {
                    services.required_owner = [owner = Required{this}](auto &m, auto &c, auto &a, auto &o) {
                        owner(m, c, a, o);
                        a.gp[6] ^= 0xa0001u;
                    };
                }
            });
            watching = true;
        }
    }
    ~Fixture() {
        if (guarding) source_runtime_unregister_write_guard(bank, &guarding);
        if (watching) source_runtime_unregister_write_observer(bank, &watching);
    }

    void invoke(State &state) {
        auto dispatch = [](State &s, Word method, Word site) { s.required(site, method, false); };
        auto unused = [](State &, Word) { throw std::logic_error("Unexpected direct child"); };
        native_object_tick_detail::Trace<State> record;
        using Adapter = sweep::Adapter<State, decltype(dispatch), decltype(unused)>;
        Adapter frame(state, &pc, mode == Mode::adapter_trace ? &record : nullptr, dispatch, unused);
        frame.load();
        sweep::Kept kept{};
        frame.refresh(kept);
        native_object_tick_detail::boundary::Memory<Adapter> memory{frame};
        using enum native_physics_capsule_sweep::Access;
#include "contact_material_publication.inc"
        object = kept.object_handle;
        shape = kept.target_cd;
        state.gp = frame.gp;
        state.flags = frame.flags;
        if (mode == Mode::adapter_trace) {
            require(record.calls.size() == 1 && record.calls[0].target == target, "Missing parent child record");
            events.push_back(Word(record.events.size()));
        }
    }

    Result run(bool enabled) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial counter(bank, mode == Mode::every ? Serial::Visibility::EveryStore : Serial::Visibility::CallBoundary);
        serial = &counter;
        Owner permit{bank, counter, this, pc, mode == Mode::bad_extent ? input.gp[4] : stack, stack + 8192, unwatched};
        State s(bank, observer, services, mode == Mode::changed_image ?
                SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15);
        s.load(input);
        const auto before = serial->load();
        std::string fault;
        {
            std::optional<material::Scope<Fixture>> scope, nested;
            if (enabled) scope.emplace(permit, services, *this, controls);
            const auto *prior = material::Provider::current;
            if (enabled && mode == Mode::invalid_controls)
                nested.emplace(permit, services, *this, SourcePhysicsFactoryFloatingPoint{0, 0});
            if (enabled && mode == Mode::unwind) {
                try {
                    material::Scope<Fixture> disabled(permit, services, *this, {0, 0});
                    require(!material::Provider::current, "Nested invalid controls admitted");
                    throw 1;
                } catch (int) {}
                require(prior == material::Provider::current, "Lost previous material scope");
            }
            if (enabled && (mode == Mode::bad_output || mode == Mode::bad_shape)) {
                pc = caller;
                s.gp[4] -= 4;
                s.gp[0] = s.gp[4] + 24;
                s.gp[2] = s.gp[3];
                require(!material::complete(s, &pc, caller+1, target) &&
                        !material::complete(s, &pc, caller, target+1), "Wrong owner admitted");
                if (mode == Mode::bad_output) ++s.gp[0]; else ++s.gp[2];
                require(!material::complete(s, &pc, caller, target), "Wrong register admitted");
                s.gp = input.gp;
                pc = 0;
            }
            try { invoke(s); }
            catch (const std::exception &e) { fault = e.what(); }
        }
        require(!material::Provider::current, "Leaked material scope");
        return {s.save(), pc, calls, object, shape, publication_flags, publication_eax, serial->load() - before, bank.checkpoint(), events, stores, fault};
    }
    std::uint64_t time_calls(bool direct, unsigned n) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial counter(bank, Serial::Visibility::CallBoundary);
        serial = &counter;
        Owner permit{bank, counter, this, pc, stack, stack + 8192, unwatched};
        State state(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        state.load(input);
        material::Scope<Fixture> scope(permit, services, *this, controls);
        const auto before = counter.load();
        const auto start = std::chrono::steady_clock::now();
        for (unsigned i = 0; i < n; ++i) {
            state.gp = input.gp;
            state.flags.load(input.eflags);
            invoke(state);
        }
        const auto elapsed = std::chrono::steady_clock::now() - start;
        require(calls == (direct ? 0u : n) && counter.load() - before == n * 4u && pc == 0x18558eu,
                "Material measurement did not cover all selected calls and stores");
        return std::chrono::duration_cast<std::chrono::nanoseconds>(elapsed).count();
    }
};

void physical(const Json &row, Fixture &fixture, const Result &result) {
    Abi expected = fixture.input;
    expected.gp = row.at("final_gp");
    expected.eflags = row.at("final_eflags");
    expected.xmm = row.at("final_xmm");
    floating(expected, row.at("final_fp"));
    if (!same(expected, result.abi)) {
        differences(expected, result.abi);
        throw std::runtime_error("Original CPU differs");
    }
    require(result.fault.empty() && result.serial == 4 && result.pc == 0x18558eu,
            "Expected four committed stores and parent publication");
    for (const auto &r : row.at("banks")) {
        auto bytes = decode(r.at("before"));
        const Word base = r.at("address");
        for (const auto &store : row.at("writes")) {
            const Word offset = store[1].get<Word>() - base;
            if (offset >= bytes.size()) continue;
            const auto value = decode(store[3]);
            require(offset + value.size() <= bytes.size() &&
                    std::ranges::equal(decode(store[2]), std::span(bytes).subspan(offset, value.size())),
                    "Unexpected physical preimage");
            std::memcpy(bytes.data() + offset, value.data(), value.size());
        }
        require(std::ranges::equal(bytes, fixture.bank.view(base, bytes.size())), "Original memory differs");
    }
}

bool accepted(Mode mode, Word variant) {
    return (mode == Mode::normal && variant != 7) || mode == Mode::split_input ||
        mode == Mode::missing_shape || mode == Mode::missing_table || mode == Mode::missing_default ||
        mode == Mode::unwind || mode == Mode::bad_output || mode == Mode::bad_shape;
}
} // namespace

int main(int argc, char **argv) try {
    if (argc != 3) return 1;
    const auto rows = Json::parse(std::ifstream(argv[1]));
    const bool active = !material::reference();
    if (std::string_view(argv[2]) == "bench") {
        constexpr unsigned n = 40000;
        std::array<double, 3> average{};
        for (unsigned i = 0; i < 3; ++i) {
            Fixture sample(rows[i], Mode::normal);
            average[i] = double(sample.time_calls(active, n)) / n;
        }
        std::cout << Json{{"calls",n*3},{"ns",average},{"direct",active}} << '\n';
        return 0;
    }
    std::uint64_t comparisons{}, stopped{}, direct{}, observed{}, undefined_af{};
    for (const auto &row : rows) {
        const auto id = row.at("id").get<unsigned>() % 96;
        const unsigned modes = active && id < 12 ? unsigned(Mode::count) : 1;
        for (unsigned k = 0; k < modes; ++k) {
            const auto mode = Mode(k);
            Fixture reference(row, mode), candidate(row, mode);
            const auto checked = reference.run(false), actual = candidate.run(true);
            const bool take = active && accepted(mode,row.at("variant"));
            if (!same(checked.abi, actual.abi) || checked.memory != actual.memory ||
                checked.pc != actual.pc || checked.publication_flags != actual.publication_flags ||
                checked.publication_eax != actual.publication_eax || checked.events != actual.events || checked.serial != actual.serial ||
                checked.object != actual.object || checked.shape != actual.shape ||
                checked.fault != actual.fault || checked.stores != actual.stores ||
                checked.calls != actual.calls + unsigned(take)) {
                differences(checked.abi, actual.abi);
                std::cerr << "case " << id << " mode " << k << " calls " << checked.calls << '/' << actual.calls
                          << " faults " << checked.fault << '/' << actual.fault << '\n';
                throw std::runtime_error("Checked dispatch differs");
            }
            if (mode == Mode::normal) {
                physical(row, candidate, actual);
                require(actual.publication_eax == row.at("publication_eax"), "Wrong pre-TEST result register");
                const auto diff = actual.publication_flags ^ row.at("publication_flags").get<Word>();
                require(!diff || (id % 3 == 0 && diff == 0x10u), "Defined publication flags differ");
                undefined_af += bool(diff);
            }
            if (mode == Mode::observed) {
                require(actual.stores.size() == 4, "Missing observed material store");
                for (unsigned j = 0; j < 4; ++j) {
                    const auto &physical_store = row.at("writes")[j];
                    const auto &event = actual.stores[j];
                    require(physical_store[0] == event.instruction && physical_store[1] == event.address &&
                            decode(physical_store[2]) == event.before && decode(physical_store[3]) == event.written,
                            "Observed material sequence differs");
                }
                observed += 4;
            }
            if (mode == Mode::stopped_child) require(actual.fault == "stopped child", "Lost child stop");
            if (mode == Mode::guarded_result) require(actual.serial == 2 && !actual.fault.empty(), "Result guard");
            if (mode == Mode::stopped_save) require(actual.serial == 2 && !actual.fault.empty(), "Saved ESI prefix");
            if (mode == Mode::stopped_result) require(actual.serial == 3 && !actual.fault.empty(), "Result prefix");
            if (mode == Mode::missing_shape) require(actual.pc == target && actual.serial == 1, "First read fault");
            if (mode == Mode::missing_default) require(actual.pc == 0x1f66d7u && actual.serial == 2, "Default fault");
            if (mode == Mode::missing_table) require(actual.pc == 0x1f66efu && actual.serial == 2, "Tag fault");
            ++comparisons;
            stopped += !actual.fault.empty();
            direct += take;
        }
    }
    auto *stats = material::counts();
    require(stats && stats->direct == direct && stats->calls == stats->direct + stats->policy + stats->inputs &&
            stats->direct == stats->instance + stats->global + stats->defaults + stats->stopped &&
            (!active || (stats->instance && stats->global && stats->defaults && stats->stopped == 36)),
            "Wrong material accounting");
    std::cout << Json{{"comparisons",comparisons},{"direct",direct},{"stopped",stopped},{"observed",observed},
                      {"policy",stats->policy},{"inputs",stats->inputs},{"calls",stats->calls},
                      {"instance",stats->instance},{"global",stats->global},{"defaults",stats->defaults},
                      {"direct_faults",stats->stopped},{"pre_test_undefined_af_differences",undefined_af}} << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
