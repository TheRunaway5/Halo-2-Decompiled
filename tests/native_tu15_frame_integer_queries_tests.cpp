// Compiled by tools/validate_native_frame_integer_queries_tu15.py.
#include "physics/runtime/native_tu15_frame_integer_queries_scope.hpp"
#include "physics/runtime/native_tu15_header_unanswered.hpp"
#include "gameplay/units/native_tu15_effect_activity.hpp"
#include "gameplay/players/native_tu15_player_weapon_sync.hpp"
#include "gameplay/multiplayer/native_tu15_action_allowed.hpp"
#include "weapon.inc"
#include "gameplay/objects/native_tu15_first_person_model_preparation.hpp"
#include "gameplay/objects/native_tu15_sandbox_object_attachment.hpp"
#include "gameplay/weapons/native_tu15_projectile_firing_context.hpp"
#include "physics/runtime/native_tu15_update_command_state.hpp"
#include "rendering/effects/native_tu15_particle_birth_interface.hpp"
#include "gameplay/units/native_tu15_effect_combat.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace integer = native_frame_integer_queries;
using Owner = native_frame_tick::Owner;
using State = physics_world_runtime_detail::WorldState;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};

Word canonical_branch(Word pc, SourcePhysicsContactImage) {
    if (!pc || pc == 0x11e070 || pc == 0x11e074) return pc;
    throw std::runtime_error("Unbound TU1.5 contact dispatch target");
}
#include "integer_reference.inc"

// The same native owner and original fallback at the far side of the
// required service. This path always performs the physical return load.
void original(State &s, Word target) {
    switch (target) {
    case 0x11e780:
        if (!native_cluster_visible_detail::bridge(s, run_11e780)) run_11e780(s);
        break;
    case 0x13f620:
        if (!native_game_hold_detail::bridge(s, run_13f620)) run_13f620(s);
        break;
    case 0xbbd10:
        native_observed_object_hierarchy_root::run<true>(s);
        break;
    case 0xce230:
        if (!native_slot_handle_detail::bridge(s, run_ce230)) run_ce230(s);
        break;
    case 0x11e060:
        if (!native_kind_entry_detail::bridge(s, run_11e060, canonical_branch)) run_11e060(s);
        break;
    case 0xcfb40:
        if (!native_both_slots_detail::bridge(s, run_cfb40)) run_cfb40(s);
        break;
    case 0x22ac90: {
        auto unexpected = [](auto &, Word, Word) { throw std::logic_error("Unexpected child"); };
        if (native_effect_combat::bridge<0x22ac90, 0x22ac99>(s, unexpected) == ~0u) run_22ac90(s);
        break;
    }
    case 0x22ac80:
        run_22ac80(s);
        break;
    default: throw std::logic_error("Unexpected target");
    }
}

enum class Mode {
    normal, observed, stopped_store, stopped_guard, stopped_child, replaced, preexisting_trace,
    activated_trace, stale, unsealed, active_fp, wrong_executor, nested, bad_extent, watched,
    short_page, split_stack, read_only, foreign_owner, wrong_pc, no_controls, active_mmx,
    changed_image, caller_frame, late_fault, stopped_save, observed_save, rejected_case,
    changed_case, moved_method, other_method, missing_method, count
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
    Word site, target, pc{}, calls{};
    bool trace{}, second_trace{}, nested_caller_frame{}, guarding{}, watching{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;

    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            require(&m == &self->bank && call.instruction == self->site && !call.tail &&
                    call.target == self->target, "Wrong selected query");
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
            try { original(callee, call.target); }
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
    Fixture(const Json &row, Mode test) : mode(test), site(row.at("site")), target(row.at("target")) {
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
        bank.mount(0x11e09c, decode(row.at("jump_table")), Access::ReadWrite, "kind jump table");
        if (mode == Mode::active_fp) { input.x87_depth = 1; input.x87[0] = 33.125L; }
        if (mode == Mode::active_mmx) input.active_mmx.emplace();
        if (mode == Mode::other_method) {
            target = 0x22ac80;
            put(input.gp[2] + 24, target);
        }
        if (mode == Mode::missing_method) input.gp[2] = 0x70000000;
        if (mode == Mode::rejected_case || mode == Mode::changed_case)
            put(0x11e09c, mode == Mode::rejected_case ? 0 : 0x11e074);
        if (mode == Mode::late_fault) {
            constexpr Word unmapped = 0x70100000;
            switch (target) {
            case 0x11e780: input.gp[0] = unmapped; break;
            case 0x13f620: put(0x51df50, unmapped); break;
            case 0xbbd10: put(0x61000140 + 0x44, unmapped); break;
            case 0xce230: case 0xcfb40: put(0x61000240 + 3 * 12 + 8, unmapped); break;
            case 0x11e060: input.gp[6] = unmapped; break;
            case 0x22ac90: put(input.gp[1] + 8, unmapped); break;
            }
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
        if (mode == Mode::stopped_guard || mode == Mode::stopped_save) {
            source_runtime_register_write_guard(bank, &guarding, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (address == input.gp[4] - (mode == Mode::stopped_guard ? 4 : 8))
                    throw std::runtime_error("PUSH rejected");
            });
            guarding = true;
        }
        if (mode == Mode::activated_trace || mode == Mode::wrong_pc || mode == Mode::observed_save ||
            mode == Mode::replaced || mode == Mode::moved_method) {
            source_runtime_register_write_observer(bank, &watching, [this](Word address, std::size_t bytes) {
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
                if (mode == Mode::moved_method) put(input.gp[2] + 24, 0x22ac80);
            });
            watching = true;
        }
    }
    ~Fixture() {
        if (guarding) source_runtime_unregister_write_guard(bank, &guarding);
        if (watching) source_runtime_unregister_write_observer(bank, &watching);
    }

    void invoke(State &s) {
        auto dispatch = [](State &child, Word target, Word caller, bool tail = false) {
            child.required(caller, target, tail);
        };
        auto unused = [](State &) { throw std::logic_error("Unexpected sibling"); };
        using Dispatch = decltype(dispatch);
        using Empty = decltype(unused);
        switch (site) {
        case 0x17c351: {
            native_header_unanswered_detail::Query<State, Dispatch> frame(s, &pc, nullptr, dispatch);
            frame.load();
            frame.ask(0);
            frame.publish(pc);
            break;
        }
        case 0x17c637: {
            using Frame = native_effect_activity_detail::Activity<State, Dispatch, true>;
            Frame frame(s, &pc, nullptr, dispatch);
            Frame::Kept kept{};
            frame.load();
            frame.test(kept, Frame::Test::position, s.gp[0]);
            frame.publish(pc);
            break;
        }
        case 0x168d30: {
            using namespace native_player_weapon_sync_detail;
            Adapter<State, Empty, Empty, Dispatch> frame(s, &pc, nullptr, unused, unused, dispatch);
            Kept kept{};
            frame.load();
            frame.weapon(0, kept);
            frame.publish(pc);
            break;
        }
        case 0x1efe29: case 0x1efe8b: case 0x1efeed: case 0x1eff2b: case 0x1eff8e: case 0x1effdf: {
            using namespace native_action_allowed_detail;
            Adapter<State, Empty, Dispatch> frame(s, &pc, nullptr, unused, dispatch);
            Kept kept{};
            frame.load();
            frame.routed(site, target, 0, kept);
            frame.publish(pc);
            break;
        }
        case 0x1f041a: {
            using namespace native_action_allowed_detail;
            Adapter<State, Empty, Dispatch> frame(s, &pc, nullptr, unused, dispatch);
            Kept kept{};
            frame.load();
            frame.weapon(kept, s.gp[0], 8);
            frame.publish(pc);
            break;
        }
        case 0x1f0ccf: case 0x1f0cfc: {
            native_player_finished_weapon_detail::WeaponFrame<State> frame(s, &services.instruction_cursor);
            frame.invoke(dispatch, site, target, site + 5);
            break;
        }
        case 0x16900a: {
            native_first_person_model_preparation::Frame<State, Dispatch, false> frame(s, &pc, nullptr, dispatch);
            frame.child(site, site + 5, target);
            break;
        }
        case 0x16b61e: case 0x16b533: {
            using namespace native_sandbox_object_attachment_detail;
            Adapter<State, Dispatch, Empty, Empty> frame(s, &pc, nullptr, dispatch, unused, unused);
            Kept kept{};
            frame.load();
            frame.routed(site, target, kept);
            frame.publish(pc);
            break;
        }
        case 0x1067ac: {
            native_tu15_projectile_firing_context::FiringContext frame{s, dispatch};
            frame.call(site, site + 5, target);
            break;
        }
        case 0xeb3f5: {
            native_move_queries::Frame<State> frame(s, &pc, nullptr);
            native_update_common::actions::CommandState<0xeb360, State, Dispatch> owner{{{frame, dispatch}}};
            owner.query_slots();
            break;
        }
        case 0x251158: {
            native_world_leaves_detail::Port<State> port(s, {&pc, {}}, nullptr);
            native_particle_birth_interface_detail::BirthInterface frame{port, unused, dispatch};
            frame.call_method(port.gp[2] + 24, site, site + 3);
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
            std::optional<integer::Scope<Fixture>> scope, nested;
            if (enabled) scope.emplace(permit, services, *this, controls);
            if (enabled && mode == Mode::no_controls)
                nested.emplace(permit, services, *this, SourcePhysicsFactoryFloatingPoint{0, 0});
            try { invoke(s); }
            catch (const native_move_queries::Resume &) { fault = "resume"; }
            catch (const native_player_finished_detail::Resume &) { fault = "player resume"; }
            catch (const std::exception &e) { fault = e.what(); }
        }
        require(!integer::Provider::current, "Leaked integer query scope");
        return {s.save(), pc, calls, serial->load() - before, bank.checkpoint(), events, stores, fault};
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
    require(result.fault.empty() && result.writes == row.at("stores").size(), "Physical store count");
    require(result.cursor == row.at("exit"), "Wrong return cursor");
    for (const auto &r : row.at("banks")) {
        auto bytes = decode(r.at("before"));
        const Word base = r.at("address");
        if (base == stack) {
            for (const auto &store : row.at("stores")) {
                const auto after = decode(store[3]);
                const auto offset = store[1].get<Word>() - base;
                require(after.size() == 4 && offset <= bytes.size() - 4 &&
                        std::ranges::equal(decode(store[2]), std::span(bytes).subspan(offset, 4)),
                        "Physical call or saved-register preimage");
                std::memcpy(bytes.data() + offset, after.data(), 4);
            }
        }
        require(std::ranges::equal(bytes, current.bank.view(base, bytes.size())), "Physical memory differs");
    }
}

bool applies(Mode mode, Word target) {
    switch (mode) {
    case Mode::observed_save: case Mode::stopped_save: return target == 0xbbd10 || target == 0xcfb40;
    case Mode::changed_case: case Mode::rejected_case: return target == 0x11e060;
    case Mode::moved_method: case Mode::other_method: case Mode::missing_method: return target == 0x22ac90;
    default: return true;
    }
}

Word fault_site(Word target) {
    switch (target) {
    case 0x11e780: return 0x11e780;
    case 0x13f620: return 0x13f62c;
    case 0xbbd10: return 0xbbd29;
    case 0xce230: return 0xce251;
    case 0x11e060: return 0x11e079;
    case 0xcfb40: return 0xcfb56;
    case 0x22ac90: return 0x22ac93;
    default: throw std::logic_error("Unexpected fault target");
    }
}
} // namespace

int main(int argc, char **argv) try {
    require(argc == 3, "Expected input file and direct/control selector");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    const bool active = std::string_view(argv[2]) == "direct";
    std::uint64_t comparisons{}, direct{}, stopped{}, aliases{};
    require(integer::route(0xdad34, 0xce230) == integer::Query::none &&
            integer::route(0xdbc84, 0xce230) == integer::Query::none, "Damage caller was selected");
    for (const auto &row : rows) {
        const unsigned modes = active && row.at("id").get<unsigned>() < 18 ? unsigned(Mode::count) : 1;
        for (unsigned n = 0; n < modes; ++n) {
            const auto mode = Mode(n);
            if (!applies(mode, row.at("target"))) continue;
            Fixture baseline(row, mode), candidate(row, mode);
            const auto checked = baseline.run(false), actual = candidate.run(true);
            const bool expected_direct = active && candidate.target != 0x22ac80 &&
                                                    (mode == Mode::normal || mode == Mode::late_fault ||
                                                     mode == Mode::moved_method || mode == Mode::changed_case);
            if (!same(checked.abi, actual.abi) || checked.memory != actual.memory ||
                checked.cursor != actual.cursor || checked.events != actual.events ||
                checked.writes != actual.writes || checked.fault != actual.fault || checked.stores != actual.stores ||
                checked.calls != actual.calls + unsigned(expected_direct)) {
                differences(checked.abi, actual.abi);
                std::cerr << "case " << row.at("name") << " mode " << n << " calls " << checked.calls << "/"
                          << actual.calls << " faults " << checked.fault << "/" << actual.fault << '\n';
                throw std::runtime_error("Checked dispatch differs");
            }
            if (mode == Mode::normal) {
                physical(row, candidate, actual);
                if (row.at("alias").get<bool>()) ++aliases;
            }
            if (mode == Mode::late_fault)
                require(!actual.fault.empty() && actual.cursor == fault_site(candidate.target), "Faulting access PC");
            if (mode == Mode::stopped_child) require(actual.fault == "stopped child", "Lost child stop");
            if (mode == Mode::stopped_guard) require(actual.writes == 0 && !actual.fault.empty(), "Guard prefix");
            if (mode == Mode::stopped_store) require(actual.writes == 1 && !actual.fault.empty(), "Observer prefix");
            if (mode == Mode::stopped_save) require(actual.writes == 1 && !actual.fault.empty(), "Save guard");
            if (mode == Mode::observed_save) require(actual.events.size() == 6, "Missing save observation");
            if (mode == Mode::rejected_case) require(!actual.fault.empty() && actual.cursor == 0x11e069, "Bad case");
            if (mode == Mode::replaced || mode == Mode::other_method)
                require(actual.calls == 1, "Replaced owner was skipped");
            ++comparisons;
            stopped += !actual.fault.empty();
            direct += expected_direct;
        }
    }
    const auto *stats = integer::counts();
    require(stats && stats->direct == direct && stats->calls == stats->direct + stats->policy + stats->inputs &&
            stats->direct == stats->cluster + stats->hierarchy + stats->slot + stats->kind + stats->both + stats->channel + stats->hold &&
            stats->stopped == (active ? 18 : 0), "Integer query accounting");
    std::cout << Json{{"comparisons",comparisons},{"direct",direct},{"all_stops",stopped},{"aliases",aliases},
                      {"policy",stats->policy},{"inputs",stats->inputs},{"calls",stats->calls},
                      {"cluster",stats->cluster},{"hierarchy",stats->hierarchy},{"slot",stats->slot},
                      {"kind",stats->kind},{"both",stats->both},{"channel",stats->channel},{"hold",stats->hold},{"stopped",stats->stopped}}
              << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
