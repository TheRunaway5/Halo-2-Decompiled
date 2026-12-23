// Compiled by tools/validate_native_frame_body_matrix_tu15.py.
#include "physics/runtime/native_tu15_frame_body_matrix_scope.hpp"
#include "physics/runtime/native_tu15_component_transform.hpp"
#include "gameplay/objects/native_tu15_record_frame.hpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace {
using namespace motion_transfer_test;
namespace matrix = native_frame_body_matrix;
using Owner = native_frame_tick::Owner;
using State = physics_world_runtime_detail::WorldState;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};
#include "matrix_reference.inc"

// Genuine checked Scene owner. Verify mode replays its child at the same
// boundary, including the original 2E4650 and 2E44D0 when bit 6 is set.
void original(State &s) {
    if (!native_body_matrix_detail::bridge(s, replay_matrix, run_2e4650)) run_1d8b90(s);
}

enum class Mode {
    normal, observed, stopped_guard, stopped_store, stopped_child, replaced, preexisting_trace,
    activated_trace, stale, unsealed, active_fp, wrong_executor, nested, bad_extent, watched,
    split_stack, split_transform, read_only, foreign_owner, wrong_pc, no_controls, active_mmx,
    changed_image, caller_frame, late_fault, missing_body, no_scale, read_only_output, unaligned,
    observe_writes, change_row, every_store, traced_caller, reset,
    presented, wrong_entry, wrong_component, no_journal, wrong_journal, foreign_lease,
    presented_stale, watched_gap, empty_slots, many_slots, single_body, count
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
    bool trace{}, second_trace{}, nested_caller_frame{}, guarding{}, watching{}, journal{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;

    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            require(&m == &self->bank && call.instruction == self->site && !call.tail &&
                    call.target == matrix::target, "Wrong selected body matrix");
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
        return self.mode != Mode::stale && self.mode != Mode::presented_stale &&
               &active == &self.services && owner.receipts == &self &&
               &owner.bank == &self.bank && &owner.cursor == &self.pc && &owner.serial == self.serial;
    }
    void put(Word address, Word value) { bank.write(address, std::as_bytes(std::span(&value, 1))); }
    Word slot() const { return input.gp[4] - (site == matrix::marker ? 8 : 4); }
    Word output() const { return input.gp[4] + (site == matrix::marker ? 0 : 0xac); }
    Fixture(const Json &row, Mode test, Word interrupt) : mode(test), site(row.at("site")), stop(interrupt) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000u;
        floating(input, row.at("before_fp"));
        for (auto &r : row.at("banks")) {
            const Word base = r.at("address");
            auto bytes = decode(r.at("before"));
            if (mode == Mode::no_scale && base == 0x46a000) continue;
            if ((mode == Mode::split_stack && base == stack) ||
                (mode == Mode::split_transform && base == 0x61000000) ||
                (mode == Mode::read_only_output && base == stack)) {
                const Word n = base != stack ? 0xe20 : output() - base + 16;
                bank.mount(base, std::span(bytes).first(n), Access::ReadWrite, "split begin");
                bank.mount(base + n, std::span(bytes).subspan(n), mode == Mode::read_only_output ?
                           Access::ReadOnly : Access::ReadWrite, "split end");
            } else {
                bank.mount(base, bytes, mode == Mode::read_only && base == stack ?
                           Access::ReadOnly : Access::ReadWrite, "TU1.5 fixture");
            }
        }
        if (mode == Mode::active_fp) { input.x87_depth = 1; input.x87[0] = 33.125L; }
        if (mode == Mode::active_mmx) input.active_mmx.emplace();
        if (mode == Mode::late_fault) put(0x61000c3c, 0x61001f50); // Fourth MOVAPS at end of mapping.
        if (mode == Mode::missing_body) put(0x61000c3c, 0x61002000);
        if (mode == Mode::unaligned) put(0x61000c3c, 0x61000d81);
        if (mode == Mode::reset) vehicle_input_resets.push_back(1);
        if (mode == Mode::empty_slots) put(input.gp[7] + 0x74, 0);
        if (mode == Mode::many_slots) put(input.gp[7] + 0x74, 33);
        if (mode == Mode::single_body) put(input.gp[7] + 4, 0x200);
        if (mode == Mode::observed || mode == Mode::stopped_store || mode == Mode::change_row) {
            observer = [this](const Store &event) {
                stores.push_back(event);
                if (mode == Mode::stopped_store && ++ordinal == stop)
                    throw std::runtime_error("stopped after write");
                if (mode == Mode::change_row && event.instruction == 0x1d8bb8 && event.written.size() == 8)
                    put(0x61000e10, 0xa1234567);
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
        if (mode >= Mode::presented) {
            source_runtime_register_write_observer(bank, &journal, [](Word, std::size_t) {});
            journal = true;
        }
    }
    ~Fixture() {
        if (journal) source_runtime_unregister_write_observer(bank, &journal);
        if (guarding) source_runtime_unregister_write_guard(bank, &guarding);
        if (watching) source_runtime_unregister_write_observer(bank, &watching);
    }

    void invoke(State &s) {
        auto dispatch = [](State &child, Word target, Word caller) { child.required(caller, target, false); };
        auto unused = [](State &) { throw std::logic_error("Unexpected sibling"); };
        native_object_tick_detail::Trace<State> log;
        auto *record = mode == Mode::traced_caller ? &log : nullptr;
        if (site == matrix::marker) {
            native_record_frame_detail::RecordFrame<State, decltype(dispatch), decltype(unused)>
                frame(s, &pc, record, dispatch, unused);
            frame.load();
            frame.marker_frame(s.gp[7], s.gp[0] & 255);
            frame.publish(pc);
        } else {
            using Component = native_object_motion_tail::transform::Component<0x1dc270, State, decltype(dispatch)>;
            Component frame(s, &pc, record, dispatch);
            frame.load();
            frame.row_matrix();
            frame.publish(pc);
        }
        if (record) require(log.calls.size() == 1 && log.calls.front().target == matrix::target, "Missing trace edge");
    }

    Result run(bool enabled) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial serial_number(bank, mode == Mode::every_store ? Serial::Visibility::EveryStore :
                                                               Serial::Visibility::CallBoundary);
        serial = &serial_number;
        Owner permit{bank, serial_number, this, pc, mode == Mode::bad_extent ? input.gp[4] : stack,
                     stack + 0x1000, [](const void *p, Word, std::size_t bytes) noexcept {
                         const auto mode = static_cast<const Fixture *>(p)->mode;
                         return mode != Mode::watched && (mode != Mode::watched_gap || bytes <= 64);
                     }};
        State s(bank, observer, services, mode == Mode::changed_image ?
                SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15);
        s.load(input);
        const auto before = serial->load();
        std::string fault;
        if (mode >= Mode::presented) {
            const std::array range{SourceRuntimeNativeWriteRange{stack,4096}};
            const std::array<const void *,2> inert{permit.receipts,&journal};
            const auto lease = Lease::for_call_boundary(bank, range, serial_number, inert);
            require(bool(lease), "Expected active placement lease");
            const auto visit = [&](const Lease &parent) {
                const Word entry = input.gp[4] + (site == matrix::marker ? 0x180 : 0x148);
                matrix::Placement placement{parent, mode == Mode::no_journal ? nullptr :
                    (mode == Mode::wrong_journal ? &watching : &journal),
                    entry + (mode == Mode::wrong_entry ? 4u : 0u),
                    input.gp[7] + (mode == Mode::wrong_component ? 4u : 0u)};
                std::optional<matrix::Scope<Fixture>> scope;
                if (enabled) scope.emplace(permit, services, *this, controls, placement);
                invoke(s);
            };
            if (mode == Mode::foreign_lease) {
                SourceRuntimeMemory unrelated;
                unrelated.mount(stack, std::array<std::byte,4096>{}, Access::ReadWrite, "other");
                Serial other_serial(unrelated, Serial::Visibility::CallBoundary);
                const auto other = Lease::for_call_boundary(unrelated, range, other_serial);
                require(bool(other), "Expected unrelated lease");
                visit(other);
            } else visit(lease);
        } else {
            std::optional<matrix::Scope<Fixture>> scope, nested;
            if (enabled) scope.emplace(permit, services, *this, controls);
            if (enabled && mode == Mode::no_controls)
                nested.emplace(permit, services, *this, SourcePhysicsFactoryFloatingPoint{0, 0});
            try { invoke(s); }
            catch (const std::exception &e) { fault = e.what(); }
        }
        require(!matrix::Provider::current, "Leaked body matrix scope");
        return {s.save(), pc, calls, serial->load() - before, bank.checkpoint(), events, stores, fault};
    }
};

// A physical MOVAPS is one instruction. World records its two halves.
std::vector<Store> stream(const Json &row) {
    std::vector<Store> result;
    for (const auto &item : row.at("stores")) {
        const auto before = decode(item[2]), after = decode(item[3]);
        require(before.size() == after.size() && (after.size() == 4 || after.size() == 16), "Store width");
        const Word bytes = after.size() == 4 ? 4 : 8;
        for (Word i = 0; i < after.size(); i += bytes)
            result.push_back({item[0], item[1].get<Word>() + i,
                              {before.begin()+i, before.begin()+i+bytes}, {after.begin()+i, after.begin()+i+bytes}});
    }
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
        if (base == stack) {
            for (const auto &store : stores) {
                const auto offset = store.address - base;
                require(offset <= bytes.size() - store.written.size() &&
                        std::ranges::equal(store.before, std::span(bytes).subspan(offset, store.before.size())),
                        "Physical store preimage");
                std::memcpy(bytes.data() + offset, store.written.data(), store.written.size());
            }
        }
        require(std::ranges::equal(bytes, current.bank.view(base, bytes.size())), "Physical memory differs");
    }
}

struct Totals {
    std::uint64_t comparisons{}, direct{}, stopped{}, aliases{}, prefixes{}, observed{};
    void compare(const Json &row, const std::vector<Store> &stores, Mode mode, bool enabled, Word stop = 0) {
        Fixture baseline(row, mode, stop), candidate(row, mode, stop);
        const auto checked = baseline.run(false), actual = candidate.run(true);
        const bool selected = enabled && (mode == Mode::normal || mode == Mode::presented) && row.at("direct").get<bool>();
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
        if (mode == Mode::normal || mode == Mode::observed || mode == Mode::presented) {
            physical(row, stores, candidate, actual);
            if (mode == Mode::normal && row.at("alias").get<bool>()) ++aliases;
            if (mode == Mode::observed) observed += stores.size();
        }
        if (mode == Mode::late_fault) require(!actual.fault.empty() && actual.cursor == 0x1d8bd4, "Fourth row PC");
        if (mode == Mode::missing_body) require(!actual.fault.empty() && actual.cursor == 0x1d8ba9, "First row PC");
        if (mode == Mode::no_scale) require(!actual.fault.empty() && actual.cursor == 0x1d8bec, "Scale PC");
        if (mode == Mode::read_only_output)
            require(!actual.fault.empty() && actual.cursor == 0x1d8c1e, "Output PC");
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
        totals.compare(row, stores, Mode::presented, active);
        if (!active) continue;
        totals.compare(row, stores, Mode::observed, true);
        if (id < 2 || id == 32 || id == 33) {
            for (Word stop = 1; stop <= stores.size(); ++stop) {
                totals.compare(row, stores, Mode::stopped_guard, true, stop);
                totals.compare(row, stores, Mode::stopped_store, true, stop);
            }
        }
        if (id < 2)
            for (unsigned n = unsigned(Mode::stopped_child); n < unsigned(Mode::count); ++n)
                if (Mode(n) != Mode::presented) totals.compare(row, stores, Mode(n), true);
    }
    const auto *stats = matrix::counts();
    require(stats && stats->direct == totals.direct && stats->direct == stats->marker + stats->row &&
            stats->calls == stats->direct + stats->policy + stats->inputs + stats->offset + stats->writes &&
            stats->stores == 22*stats->direct && stats->direct == (active ? 64 : 0) &&
            stats->presented == (active ? 32 : 0), "Body matrix accounting");
    std::cout << Json{{"comparisons",totals.comparisons},{"direct",totals.direct},{"all_stops",totals.stopped},
                      {"aliases",totals.aliases},{"interrupted_stores",totals.prefixes},{"observed",totals.observed},
                      {"policy",stats->policy},{"inputs",stats->inputs},{"calls",stats->calls},
                      {"offset",stats->offset},{"writes",stats->writes},{"marker",stats->marker},
                      {"row",stats->row},{"stores",stats->stores},{"presented",stats->presented}} << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
