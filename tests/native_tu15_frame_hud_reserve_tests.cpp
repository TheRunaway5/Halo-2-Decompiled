// Compiled by tools/validate_native_frame_hud_reserve_tu15.py.
#include "physics/runtime/native_tu15_frame_hud_reserve_scope.hpp"
#include "gameplay/weapons/native_tu15_weapon_hud_snapshot.hpp"
#include "gameplay/units/native_tu15_seat_sum.hpp"
#include "physics/runtime/native_tu15_linked_object_query.hpp"
#include "physics/runtime/native_tu15_team_query.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace reserve = native_frame_hud_reserve;
using Owner = native_frame_tick::Owner;
using State = physics_world_runtime_detail::WorldState;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};
#include "reserve_reference.inc"

void original(State &s) {
    auto ask = [](State &child) {
        if (!native_team_query_detail::bridge(child, replay_15c7f0)) run_15c7f0(child);
    };
    auto linked = [&](State &child) {
        if (!native_linked_object_query_detail::bridge(child, replay_10b0f0, ask)) run_10b0f0(child);
    };
    native_seat_sum_detail::live(s, linked);
}

enum class Mode {
    normal, observed, stopped_guard, stopped_store, stopped_child, replaced, preexisting_trace,
    activated_trace, stale, unsealed, active_fp, wrong_executor, nested, bad_extent, watched,
    split_stack, read_only, foreign_owner, wrong_pc, no_controls, active_mmx, changed_image,
    caller_frame, missing_vehicle, missing_game, missing_team, read_only_save,
    observe_writes, change_skip, every_store, traced_caller, reset, count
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
    Word site, pc{}, calls{}, stop, ordinal{};
    bool trace{}, second_trace{}, nested_caller_frame{}, guarding{}, watching{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;

    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            require(&m == &self->bank && call.instruction == self->site && !call.tail &&
                    call.target == reserve::target, "Wrong reserve query");
            ++self->calls;
            if (self->mode == Mode::stopped_child) {
                abi.gp[5] ^= 0x7fffffff;
                abi.gp[4] -= 8;
                self->pc = call.target;
                throw std::runtime_error("stopped child");
            }
            physics_step_detail::FpScope environment(controls);
            State callee(m, o, self->services, SourcePhysicsContactImage::TitleUpdate15);
            callee.load(abi);
            try { original(callee); }
            catch (...) { abi = callee.save(); throw; }
            abi = callee.save();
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
    Word slot() const { return input.gp[4] - 12; }
    Fixture(const Json &row, Mode test, Word interrupt) : mode(test), site(row.at("site")), stop(interrupt) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000u;
        floating(input, row.at("before_fp"));
        for (auto &r : row.at("banks")) {
            const Word base = r.at("address");
            auto bytes = decode(r.at("before"));
            if (mode == Mode::missing_team && base == 0x4f6000) continue;
            if ((mode == Mode::split_stack || mode == Mode::read_only_save) && base == stack) {
                const Word n = slot() - base - 12;
                bank.mount(base, std::span(bytes).first(n), mode == Mode::read_only_save ?
                           Access::ReadOnly : Access::ReadWrite, "split begin");
                bank.mount(base + n, std::span(bytes).subspan(n), Access::ReadWrite, "split end");
            } else {
                bank.mount(base, bytes, mode == Mode::read_only && base == stack ?
                           Access::ReadOnly : Access::ReadWrite, "TU1.5 fixture");
            }
        }
        if (mode == Mode::active_fp) { input.x87_depth = 1; input.x87[0] = 33.125L; }
        if (mode == Mode::active_mmx) { input.x87_status &= ~0x3800u; input.active_mmx.emplace(); }
        if (mode == Mode::missing_vehicle) put(0x61000400 + 6*12 + 8, 0x71000000);
        if (mode == Mode::missing_game) put(0x4f3218, 0x71000000);
        if (mode == Mode::reset) vehicle_input_resets.push_back(1);
        if (mode == Mode::observed || mode == Mode::stopped_store || mode == Mode::change_skip) {
            observer = [this](const Store &event) {
                stores.push_back(event);
                if (mode == Mode::stopped_store && ++ordinal == stop)
                    throw std::runtime_error("stopped after write");
                if (mode == Mode::change_skip && event.instruction == 0x105739)
                    put(slot() + 8, 1);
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
        if (mode == Mode::stopped_guard) {
            source_runtime_register_write_guard(bank, &guarding, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (++ordinal == stop) throw std::runtime_error("stopped before write");
            });
            guarding = true;
        }
        if (mode == Mode::activated_trace || mode == Mode::wrong_pc ||
            mode == Mode::observe_writes || mode == Mode::replaced) {
            source_runtime_register_write_observer(bank, &watching, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (address != slot()) return;
                if (mode == Mode::activated_trace) second_trace = true;
                if (mode == Mode::wrong_pc) ++pc;
                if (mode == Mode::replaced) {
                    services.required_owner = [owner = Required{this}](auto &m, auto &c, auto &a, auto &o) {
                        owner(m, c, a, o);
                        a.gp[0] = 0x519515;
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

    void invoke(State &s) {
        auto dispatch = [](State &child, Word target, Word caller, bool tail) {
            child.required(caller, target, tail);
        };
        native_object_tick_detail::Trace<State> log;
        auto *record = mode == Mode::traced_caller ? &log : nullptr;
        using Frame = native_weapon_hud_snapshot_detail::Adapter<State, decltype(dispatch)>;
        using enum native_weapon_hud_snapshot_detail::Access;
        Frame frame(s, &pc, record, dispatch);
        frame.load();
        native_object_tick_detail::boundary::Memory<Frame> memory{frame};
        const auto handle = memory.load32(weapon_datum_mag_arg_read, frame.esp_off(0x98));
        const auto rounds = memory.load16(mag_def_rounds_read, frame.gp[7] + 10);
        frame.push_ammo_args(handle);
        memory.store16(mag_rounds_write, frame.gp[6] + 0x2a, rounds);
        frame.call_magazine_ammo_query();
        frame.publish(pc);
        if (record) require(log.calls.size() == 1 && log.calls.front().target == reserve::target, "Missing trace edge");
    }

    Result run(bool enabled) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial serial_number(bank, mode == Mode::every_store ? Serial::Visibility::EveryStore :
                                                               Serial::Visibility::CallBoundary);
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
            std::optional<reserve::Scope<Fixture>> scope, nested;
            if (enabled) scope.emplace(permit, services, *this, controls);
            if (enabled && mode == Mode::no_controls)
                nested.emplace(permit, services, *this, SourcePhysicsFactoryFloatingPoint{0, 0});
            try { invoke(s); }
            catch (const std::exception &e) { fault = e.what(); }
        }
        require(!reserve::Provider::current, "Leaked HUD reserve scope");
        return {s.save(), pc, calls, serial->load() - before, bank.checkpoint(), events, stores, fault};
    }
};

std::vector<Store> stream(const Json &row) {
    std::vector<Store> result;
    for (const auto &item : row.at("stores"))
        result.push_back({item[0], item[1], decode(item[2]), decode(item[3])});
    return result;
}

void physical(const Json &row, const std::vector<Store> &stores, Fixture &current, const Result &result) {
    Abi expected = current.input;
    expected.gp = row.at("final_gp");
    expected.eflags = row.at("final_eflags");
    expected.xmm = row.at("final_xmm");
    floating(expected, row.at("final_fp"));
    if (!same(expected, result.abi)) {
        differences(expected, result.abi);
        throw std::runtime_error("Original CPU differs " + row.at("name").get<std::string>());
    }
    require(result.fault.empty() && result.writes == stores.size(), "Physical store count");
    require(result.cursor == row.at("exit"), "Wrong return cursor");
    if (current.mode == Mode::observed) require(result.stores == stores, "Physical ordered stores");
    for (const auto &r : row.at("banks")) {
        auto bytes = decode(r.at("before"));
        const Word base = r.at("address");
        for (const auto &store : stores) {
            if (store.address < base || store.address >= base + bytes.size()) continue;
            const auto offset = store.address - base;
            require(offset <= bytes.size() - store.written.size() &&
                    std::ranges::equal(store.before, std::span(bytes).subspan(offset, store.before.size())),
                    "Physical store preimage");
            std::memcpy(bytes.data() + offset, store.written.data(), store.written.size());
        }
        require(std::ranges::equal(bytes, current.bank.view(base, bytes.size())), "Physical memory differs");
    }
}

struct Totals {
    std::uint64_t comparisons{}, direct{}, stopped{}, aliases{}, prefixes{}, observed{};
    void compare(const Json &row, const std::vector<Store> &stores, Mode mode, bool enabled, Word stop = 0) {
        Fixture baseline(row, mode, stop), candidate(row, mode, stop);
        const auto checked = baseline.run(false), actual = candidate.run(true);
        const bool selected = enabled && mode == Mode::normal && row.at("direct").get<bool>();
        if (!same(checked.abi, actual.abi) || checked.memory != actual.memory ||
            checked.cursor != actual.cursor || checked.events != actual.events ||
            checked.writes != actual.writes || checked.fault != actual.fault || checked.stores != actual.stores ||
            checked.calls != actual.calls + unsigned(selected)) {
            differences(checked.abi, actual.abi);
            std::cerr << "case " << row.at("name") << " mode " << unsigned(mode) << " stop " << stop
                      << " calls " << checked.calls << "/" << actual.calls << " faults "
                      << checked.fault << "/" << actual.fault << '\n';
            throw std::runtime_error("Checked dispatch differs");
        }
        if (mode == Mode::normal || mode == Mode::observed) {
            physical(row, stores, candidate, actual);
            if (mode == Mode::normal && row.at("alias").get<bool>()) ++aliases;
            if (mode == Mode::observed) observed += stores.size();
        }
        if (mode == Mode::missing_game)
            require(!actual.fault.empty() && actual.cursor == 0x10b0f6, "Game mode PC");
        if (mode == Mode::missing_team)
            require(!actual.fault.empty() && actual.cursor == 0x15c7f0, "Team session PC");
        if (mode == Mode::missing_vehicle)
            require(!actual.fault.empty() && (actual.cursor == 0x105a62 || actual.cursor == 0x10b136),
                    "Vehicle or parent PC");
        if (mode == Mode::read_only_save)
            require(!actual.fault.empty() && actual.cursor == 0x1059d0, "Saved ESI PC");
        if (mode == Mode::change_skip)
            require(actual.calls == 1 && (actual.abi.gp[2] & 255) == 1, "Changed skip byte ignored");
        if (mode == Mode::observe_writes) require(actual.events.size() == 3*stores.size(), "Mutation observations");
        if (mode == Mode::stopped_child) require(actual.fault == "stopped child", "Lost child stop");
        if (mode == Mode::stopped_guard || mode == Mode::stopped_store) {
            require(!actual.fault.empty() && actual.cursor == stores.at(stop-1).instruction &&
                    actual.writes == stop - unsigned(mode == Mode::stopped_guard), "Interrupted store prefix");
            if (mode == Mode::stopped_store)
                require(std::ranges::equal(actual.stores, std::span(stores).first(stop)), "Observer prefix");
            ++prefixes;
        }
        if (mode == Mode::replaced) require(actual.calls == 1, "Replaced owner was skipped");
        ++comparisons;
        stopped += !actual.fault.empty();
        direct += selected;
    }
};
} // namespace

int main(int argc, char **argv) try {
    require(argc == 3, "Expected input file and direct/control selector");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    const bool active = std::string_view(argv[2]) == "direct";
    Totals totals;
    for (const auto &row : rows) {
        const auto stores = stream(row);
        const auto id = row.at("id").get<unsigned>();
        totals.compare(row, stores, Mode::normal, active);
        if (!active) continue;
        totals.compare(row, stores, Mode::observed, true);
        if (id < 4 || id == 64 || id == 65) {
            for (Word stop = 1; stop <= stores.size(); ++stop) {
                totals.compare(row, stores, Mode::stopped_guard, true, stop);
                totals.compare(row, stores, Mode::stopped_store, true, stop);
            }
        }
        if (id < 3) {
            for (unsigned n = unsigned(Mode::stopped_child); n < unsigned(Mode::count); ++n) {
                if (!id && Mode(n) == Mode::missing_team) continue;
                totals.compare(row, stores, Mode(n), true);
            }
        }
    }
    const auto *stats = reserve::counts();
    require(stats && stats->direct == totals.direct && stats->calls == stats->direct + stats->policy +
            stats->inputs + stats->writes && stats->linked <= stats->mask && stats->mask <= stats->team &&
            stats->team <= stats->direct && stats->vehicle <= stats->direct &&
            stats->stores == 8*stats->direct + 2*stats->team + stats->mask + stats->vehicle &&
            stats->direct == (active ? 64 : 0), "HUD reserve accounting");
    std::cout << Json{{"comparisons",totals.comparisons},{"direct",totals.direct},{"all_stops",totals.stopped},
                      {"aliases",totals.aliases},{"interrupted_stores",totals.prefixes},{"observed",totals.observed},
                      {"policy",stats->policy},{"inputs",stats->inputs},{"calls",stats->calls},
                      {"team",stats->team},{"mask",stats->mask},{"linked",stats->linked},{"vehicle",stats->vehicle},
                      {"writes",stats->writes},{"stores",stats->stores}} << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
