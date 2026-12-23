// Compiled by tools/validate_native_frame_audio_root_tu15.py.
#include "audio/native_tu15_frame_audio_root_scope.hpp"
#include "audio/native_tu15_sound_kernels_object_loop_frame.cpp"
#include "native_tu15_motion_transfer_common.hpp"

namespace halo2::native_tu15_sound {
// Both calls leave the object-loop group. Keep its real site lookup.
void object_loop_call(LoopContext &c, Abi &a, std::uint32_t address) {
    if (address != 0xbbd50 && address != 0xbc330) throw std::runtime_error("Unexpected audio child");
    c.services.required_owner(c.m, {u32(c.m,a.gp[4])-5u,address,false}, a, c.o);
}
} // namespace halo2::native_tu15_sound

namespace halo2::native_object_sound_transfer {
// RequestScope also binds mixer and emitter entry points. None is
// reachable before 18EFF7.
void build_emitter(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &, EmitterInput) {
    std::terminate();
}
void submit_request(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &, RequestPrefix) {
    std::terminate();
}
void model_channel(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &, const Observer &,
                   ChannelInputs) { std::terminate(); }
void map_relation(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &, const Observer &,
                  RelationInputs) { std::terminate(); }
void marker_locations(Memory &, Abi &, const Services &, MarkerInput) { std::terminate(); }
} // namespace halo2::native_object_sound_transfer

namespace {
using namespace motion_transfer_test;
namespace roots = native_frame_audio_root;
namespace transfer = native_object_sound_transfer;
namespace sound = native_tu15_sound;
using Owner = native_frame_tick::Owner;
using State = physics_world_runtime_detail::WorldState;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};
#include "root_reference.inc"

void original(State &s, Word target) {
    if (target == 0xbbd50) {
        if (!native_root_flag_detail::bridge(s, run_bbd50)) run_bbd50(s);
    } else {
        native_observed_object_root_location::run<true>(s);
    }
}

enum class Mode {
    normal, observed, stopped_guard, stopped_store, stopped_child, stopped_location, replaced,
    preexisting_trace, activated_trace, stale, active_fp, wrong_executor, nested, bad_extent, watched,
    split_stack, read_only, foreign_owner, no_request, no_mixer, caller_frame, missing_table,
    missing_parent, missing_location, protected_output, observe_writes, change_output, change_call,
    every_store, parked, descending, wrong_frame, changed_request, count
};

struct Result {
    Abi abi;
    Word cursor, calls;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> events;
    std::vector<Store> stores;
    std::string fault;
    bool active;
};

struct Fixture {
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observer;
    const Serial *serial{};
    const Mode mode;
    bool loop_sound_request_observer{true};
    Word pc{}, calls{}, stop, ordinal{};
    bool trace{}, second_trace{}, nested_caller_frame{}, guarding{}, watching{};
    unsigned execution_depth{};
    std::vector<Word> events;
    std::vector<Store> stores;

    template<class... Args> void deliver_loop_sound_request(Args &&...) {
        throw std::runtime_error("Unexpected mixer request");
    }
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            require(&m == &self->bank && !call.tail &&
                    ((call.instruction == 0x18efdf && call.target == 0xbbd50) ||
                     (call.instruction == 0x18eff2 && call.target == 0xbc330)),
                    "Unexpected object sound child");
            ++self->calls;
            if (self->mode == Mode::stopped_child ||
                (self->mode == Mode::stopped_location && call.instruction == 0x18eff2)) {
                abi.gp[5] ^= 0x7fffffff;
                abi.gp[4] -= 8;
                self->pc = call.target;
                throw std::runtime_error("stopped child");
            }
            physics_step_detail::FpScope environment(abi.floating_point.value_or(controls));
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
    Word slot() const { return input.gp[4] - 4; }
    Fixture(const Json &row, Mode test, Word interrupt) : mode(test), stop(interrupt) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000u;
        floating(input, row.at("before_fp"));
        for (auto &r : row.at("banks")) {
            const Word base = r.at("address");
            auto bytes = decode(r.at("before"));
            if ((mode == Mode::split_stack || mode == Mode::protected_output) && base == stack) {
                const Word n = (mode == Mode::split_stack ? slot() : input.gp[4] + 20) - base;
                bank.mount(base, std::span(bytes).first(n), Access::ReadWrite, "split begin");
                bank.mount(base + n, std::span(bytes).subspan(n), mode == Mode::protected_output ?
                           Access::ReadOnly : Access::ReadWrite, "split end");
            } else {
                bank.mount(base, bytes, mode == Mode::read_only && base == stack ?
                           Access::ReadOnly : Access::ReadWrite, "TU1.5 fixture");
            }
        }
        if (mode == Mode::active_fp) { input.x87_depth = 1; input.x87[0] = 33.125L; }
        if (mode == Mode::missing_table) put(0x4ecbd0, 0x71000000);
        if (mode == Mode::missing_parent) put(0x61000214, 0x71000000);
        if (mode == Mode::missing_location) {
            put(0x61000214, 0x61001fd4);
            put(0x61001fe8, ~0u);
        }
        if (mode == Mode::descending) input.eflags |= 0x400;
        if (mode == Mode::no_mixer) loop_sound_request_observer = false;
        if (mode == Mode::observed || mode == Mode::stopped_store ||
            mode == Mode::change_call || mode == Mode::change_output) {
            observer = [this](const Store &event) {
                stores.push_back(event);
                if (mode == Mode::stopped_store && ++ordinal == stop)
                    throw std::runtime_error("stopped after write");
                if (mode == Mode::change_call && event.instruction == 0x18efdf)
                    put(0x6100020c, 0);
                if (mode == Mode::change_output && event.instruction == 0xbc36e)
                    put(0x6100072c, 0x2304acbd);
            };
        }
        trace = mode == Mode::preexisting_trace;
        nested_caller_frame = mode == Mode::caller_frame;
        execution_depth = mode == Mode::nested ? 1 : 0;
        services.instruction = [this](Word value) {
            pc = value;
            if (trace || second_trace) events.push_back(pc);
        };
        services.instruction_cursor = {&pc, &trace, &second_trace, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::foreign_owner) services.required_owner_policy.owner = &events;
        if (mode == Mode::wrong_executor) services.required_owner_policy.executor = {};
        if (mode == Mode::stopped_child || mode == Mode::stopped_location)
            services.required_owner_policy.matches = nullptr;
        if (mode == Mode::stopped_guard) {
            source_runtime_register_write_guard(bank, &guarding, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (++ordinal == stop) throw std::runtime_error("stopped before write");
            });
            guarding = true;
        }
        if (mode == Mode::activated_trace ||
            mode == Mode::observe_writes || mode == Mode::replaced) {
            source_runtime_register_write_observer(bank, &watching, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (address != slot()) return;
                if (mode == Mode::activated_trace) second_trace = true;
                if (mode == Mode::replaced) {
                    services.required_owner = [owner = Required{this}](auto &m, auto &c, auto &a, auto &o) {
                        owner(m, c, a, o);
                        a.gp[0] = 0;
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

    bool invoke(Abi &a) {
        sound::LoopContext context{bank, controls, observer, services, nullptr};
        sound::Cpu x(context, a);
        return x.attached_location();
    }

    Result run(bool enabled) {
        Serial serial_number(bank, mode == Mode::every_store ? Serial::Visibility::EveryStore :
                                                               Serial::Visibility::CallBoundary);
        serial = &serial_number;
        Owner permit{bank, serial_number, mode == Mode::parked ? nullptr : this, pc,
                     mode == Mode::bad_extent ? input.gp[4] : stack, stack + 0x1000,
                     [](const void *p, Word, std::size_t) noexcept {
                         return static_cast<const Fixture *>(p)->mode != Mode::watched;
                     }};
        Abi abi = input;
        const auto before = serial->load();
        std::string fault;
        bool active = false;
        {
            const Word frame = input.gp[4] + (mode == Mode::wrong_frame ? 44 : 40);
            std::optional<transfer::RequestScope<Fixture>> request, different;
            std::optional<roots::Scope<Fixture>> scope;
            if (mode != Mode::no_request) request.emplace(permit, services, *this, controls, frame);
            if (enabled) scope.emplace(permit, services, *this, frame);
            if (mode == Mode::changed_request) different.emplace(permit, services, *this, controls, frame);
            try { active = invoke(abi); }
            catch (const std::exception &e) { fault = e.what(); }
        }
        require(!roots::Provider::current && !transfer::RequestProvider::current, "Leaked audio root");
        return {abi, pc, calls, serial->load() - before, bank.checkpoint(), events, stores, fault, active};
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
    require(result.cursor == row.at("exit") && result.active == row.at("active"), "Wrong return or branch");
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
    static auto emitter_counts() {
        const auto *m = transfer::frame_metrics();
        require(m != nullptr, "Emitter metrics disabled");
        return std::array{m->calls, m->locations, m->stores, m->inputs, m->returns, m->declined, m->faults};
    }
    void compare(const Json &row, const std::vector<Store> &stores, Mode mode, bool enabled, Word stop = 0) {
        Fixture baseline(row, mode, stop), candidate(row, mode, stop);
        const auto before = emitter_counts();
        const auto checked = baseline.run(false);
        const auto between = emitter_counts();
        const auto actual = candidate.run(true);
        const auto after = emitter_counts();
        for (std::size_t i = 0; i < after.size(); ++i)
            require(after[i] - between[i] == between[i] - before[i], "Emitter accounting differs");
        const bool selected = enabled && mode == Mode::normal && row.at("direct").get<bool>();
        if (!same(checked.abi, actual.abi) || checked.memory != actual.memory ||
            checked.cursor != actual.cursor || checked.events != actual.events ||
            checked.writes != actual.writes || checked.fault != actual.fault || checked.stores != actual.stores ||
            checked.active != actual.active || checked.calls != actual.calls + unsigned(selected)) {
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
        if (mode == Mode::missing_table)
            require(!actual.fault.empty() && actual.cursor == 0xbbd5f, "Header table PC");
        if (mode == Mode::missing_parent)
            require(!actual.fault.empty() && actual.cursor == 0xbbd70, "Parent PC");
        if (mode == Mode::missing_location)
            require(!actual.fault.empty() && actual.cursor == 0xbc370, "Location read PC");
        if (mode == Mode::protected_output)
            require(!actual.fault.empty() && actual.cursor == 0xbc373, "Location update PC");
        if (mode == Mode::change_call || mode == Mode::replaced)
            require(!actual.active && actual.calls == 1 && actual.abi.gp[0] == 0, "Ignored new root result");
        if (mode == Mode::change_output)
            require(actual.active && actual.abi.gp[2] == 0x2304acbd, "Ignored location reload");
        if (mode == Mode::observe_writes) require(actual.events.size() == 3*stores.size(), "Mutation observations");
        if (mode == Mode::stopped_child || mode == Mode::stopped_location)
            require(actual.fault == "stopped child", "Lost child stop");
        if (mode == Mode::stopped_guard || mode == Mode::stopped_store) {
            auto cursor = stores.at(stop-1).instruction;
            // The audio caller publishes its store PC in the event. Its
            // instruction cursor still names the last completed child.
            if (cursor == 0x18efdf) cursor = 0;
            if (cursor == 0x18eff2) cursor = 0xbbd91;
            require(!actual.fault.empty() && actual.cursor == cursor &&
                    actual.writes == stop - unsigned(mode == Mode::stopped_guard), "Interrupted store prefix");
            if (mode == Mode::stopped_store)
                require(std::ranges::equal(actual.stores, std::span(stores).first(stop)), "Observer prefix");
            ++prefixes;
        }
        ++comparisons;
        stopped += !actual.fault.empty();
        direct += selected;
    }
};
} // namespace

int main(int argc, char **argv) try {
    require(argc == 3, "Expected input file and direct/control selector");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    const bool enabled = std::string_view(argv[2]) == "direct";
    Totals totals;
    for (const auto &row : rows) {
        const auto stores = stream(row);
        const auto id = row.at("id").get<unsigned>();
        totals.compare(row, stores, Mode::normal, enabled);
        if (!enabled) continue;
        totals.compare(row, stores, Mode::observed, true);
        if (id < 4 || (id >= 48 && id < 52) || id == 72) {
            for (Word stop = 1; stop <= stores.size(); ++stop) {
                totals.compare(row, stores, Mode::stopped_guard, true, stop);
                totals.compare(row, stores, Mode::stopped_store, true, stop);
            }
        }
        if (!id) {
            for (unsigned n = unsigned(Mode::stopped_child); n < unsigned(Mode::count); ++n)
                totals.compare(row, stores, Mode(n), true);
        }
    }
    const auto *stats = roots::counts();
    require(stats && stats->direct == totals.direct && stats->calls == stats->direct + stats->policy +
            stats->inputs + stats->writes && stats->locations == stats->active &&
            stats->stores == 2*stats->direct + 5*stats->locations && stats->direct == (enabled ? 48 : 0) &&
            stats->chained == (enabled ? 36 : 0) && stats->active == (enabled ? 32 : 0), "Audio root accounting");
    std::cout << Json{{"comparisons",totals.comparisons},{"direct",totals.direct},{"all_stops",totals.stopped},
                      {"aliases",totals.aliases},{"interrupted_stores",totals.prefixes},{"observed",totals.observed},
                      {"policy",stats->policy},{"inputs",stats->inputs},{"calls",stats->calls},
                      {"chained",stats->chained},{"active",stats->active},{"locations",stats->locations},
                      {"writes",stats->writes},{"stores",stats->stores}} << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
