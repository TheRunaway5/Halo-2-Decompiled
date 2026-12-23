// Compiled by tools/validate_native_frame_audio_distance_tu15.py.
// Invoke each original CALL in the real audio group, with a controlled
// World owner for the checked path and a real retained memory bank.
#include "audio/native_tu15_frame_audio_root_scope.hpp"
#include "audio/native_tu15_sound_kernels_object_loop_update.cpp"
#include "native_tu15_motion_transfer_common.hpp"
namespace halo2::native_tu15_sound {
void object_loop_call(LoopContext &c, Abi &a, std::uint32_t address) {
    if (address != 0x14dd70) throw std::runtime_error("Unexpected distance child");
    c.services.required_owner(c.m, {u32(c.m, a.gp[4]) - 5u, address, false}, a, c.o);
}
} // namespace halo2::native_tu15_sound
namespace halo2::native_object_sound_transfer {
// RequestScope also binds mixer and emitter entry points. None is
// reachable inside 14DD70.
void build_emitter(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &, EmitterInput) {
    std::terminate();
}
void submit_request(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &, RequestPrefix) {
    std::terminate();
}
void model_channel(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &, const Observer &,
                   ChannelInputs) {
    std::terminate();
}
void map_relation(Memory &, Abi &, SourcePhysicsFactoryFloatingPoint, const Services &, const Observer &,
                  RelationInputs) {
    std::terminate();
}
void marker_locations(Memory &, Abi &, const Services &, MarkerInput) {
    std::terminate();
}
} // namespace halo2::native_object_sound_transfer
namespace {
using namespace motion_transfer_test;
namespace roots = native_frame_audio_root;
namespace transfer = native_object_sound_transfer;
namespace sound = native_tu15_sound;
using Owner = native_frame_tick::Owner;
using State = physics_world_runtime_detail::WorldState;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};
namespace original {
using halo2::physics_world_runtime_detail::WorldState;
std::uint32_t selected(std::uint32_t p, SourcePhysicsContactImage) {
    return p;
}
std::uint32_t native_single_spill(long double x, std::uint16_t &status) {
    float result;
    std::uint16_t actual;
    asm volatile("fldt %2\n\tfstps %0\n\tfnstsw %1" : "=m"(result), "=m"(actual) : "m"(x) : "st");
    status = (status & ~0x200u) | (actual & 0x200u);
    return std::bit_cast<std::uint32_t>(result);
}
#include "point_segment_body.inc"
} // namespace original

enum class Mode {
    normal,
    observed,
    stopped_guard,
    stopped_store,
    stopped_child,
    replaced,
    preexisting_trace,
    activated_trace,
    stale,
    active_fp,
    wrong_executor,
    nested,
    bad_extent,
    watched,
    split_stack,
    read_only,
    foreign_owner,
    no_request,
    no_mixer,
    caller_frame,
    missing_table,
    missing_point,
    missing_collision,
    missing_row,
    observe_writes,
    change_output,
    change_call,
    every_store,
    parked,
    descending,
    wrong_frame,
    changed_request,
    nesting,
    bad_site,
    overflow,
    missing_portal,
    preexisting_callback,
    wrong_controls,
    short_point,
    exact_point,
    revised_point,
    stale_point,
    stale_portal,
    stale_structure,
    count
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
    bool loop_sound_request_observer{true};
    Word pc{}, calls{}, stop, ordinal{}, resume{}, depth{};
    bool trace{}, second_trace{}, nested_caller_frame{}, guarding{}, watching{};
    unsigned execution_depth{};
    std::vector<Word> events;
    std::vector<Store> stores;
    template <class... Args> void deliver_loop_sound_request(Args &&...) { std::terminate(); }
    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call, Abi &abi,
                        const Observer &o) const {
            require(&m == &self->bank && !call.tail && call.target == 0x14dd70 &&
                        call.instruction + 5 == self->resume,
                    "Unexpected object sound child");
            ++self->calls;
            if (self->mode == Mode::stopped_child) {
                abi.gp[5] ^= 0x7fffffff;
                abi.gp[4] -= 8;
                self->pc = call.target;
                throw std::runtime_error("stopped child");
            }
            physics_step_detail::FpScope environment(abi.floating_point.value_or(controls));
            State callee(m, o, self->services, SourcePhysicsContactImage::TitleUpdate15);
            callee.load(abi);
            try {
                using namespace native_tu15_leaves;
                if (!x87_room(callee, 2) || !native_tu15_leaves::run(
                                                callee, [](auto &io, auto &m) { kernel_14dd70(io, m); },
                                                [](auto &r) { original::run_14dd70(r); }, 0))
                    original::run_14dd70(callee);
            } catch (...) {
                abi = callee.save();
                throw;
            }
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
        resume = row.at("entry").get<Word>() + 5;
        depth = row.at("depth");
        require(roots::distance_depth(resume) == depth, "Unexpected frame depth");
        if (mode == Mode::bad_site) resume = 0x18df7d;
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000u;
        floating(input, row.at("before_fp"));
        for (auto &r : row.at("banks")) {
            const Word base = r.at("address");
            auto bytes = decode(r.at("before"));
            if (mode == Mode::split_stack && base == stack) {
                const Word n = slot() - base;
                bank.mount(base, std::span(bytes).first(n), Access::ReadWrite, "split begin");
                bank.mount(base + n, std::span(bytes).subspan(n), Access::ReadWrite, "split end");
            } else
                bank.mount(base, bytes,
                           mode == Mode::read_only && base == stack ? Access::ReadOnly : Access::ReadWrite,
                           "TU1.5 fixture");
        }
        if (mode == Mode::active_fp) {
            input.x87_depth = 1;
            input.x87[0] = 33.125L;
        }
        if (mode == Mode::missing_table) input.gp[0] = 0x72000000;
        if (mode == Mode::missing_point) input.gp[2] = 0x72000000;
        if (mode == Mode::short_point) input.gp[2] = 0x61000ff5;
        if (mode == Mode::exact_point) input.gp[2] = 0x61000ff4;
        if (mode == Mode::missing_portal) input.gp[1] = 0x72000000;
        if (mode == Mode::missing_collision) put(input.gp[0] + 0x18, 0x72000000);
        if (mode == Mode::missing_row) put(input.gp[1] + 4, 0x99000);
        if (mode == Mode::overflow) put(input.gp[1] + 4, 0x10000001);
        if (mode == Mode::descending) input.eflags |= 0x400;
        if (mode == Mode::wrong_controls) input.floating_point->x87_control_word |= 0x8000u;
        if (mode == Mode::no_mixer) loop_sound_request_observer = false;
        if (mode == Mode::observed || mode == Mode::stopped_store || mode == Mode::change_output) {
            observer = [this](const Store &event) {
                stores.push_back(event);
                if (mode == Mode::stopped_store && ++ordinal == stop)
                    throw std::runtime_error("stopped after write");
                if (mode == Mode::change_output && event.instruction == 0x14dd90)
                    put(input.gp[1] + 0x14, 0x2304acbd);
            };
        }
        trace = mode == Mode::preexisting_trace;
        nested_caller_frame = mode == Mode::caller_frame;
        execution_depth = mode == Mode::nested ? 1 : 0;
        services.instruction = [this](Word value) {
            pc = value;
            if (trace || second_trace) events.push_back(pc);
        };
        services.instruction_cursor = {&pc,
                                       &trace,
                                       &second_trace,
                                       literal_sites,
                                       std::this_thread::get_id(),
                                       &services.instruction.target_type(),
                                       true,
                                       true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(), this,
                                          &Required::matches};
        PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::foreign_owner) services.required_owner_policy.owner = &events;
        if (mode == Mode::wrong_executor) services.required_owner_policy.executor = {};
        if (mode == Mode::stopped_child) services.required_owner_policy.matches = nullptr;
        if (mode == Mode::preexisting_callback)
            services.instruction = [this](Word p) {
                pc = p;
                events.push_back(p);
            };
        if (mode == Mode::stopped_guard) {
            source_runtime_register_write_guard(bank, &guarding, [this](Word at, std::size_t size) {
                events.insert(events.end(), {pc, at, Word(size)});
                if (++ordinal == stop) throw std::runtime_error("stopped before write");
            });
            guarding = true;
        }
        if (mode == Mode::activated_trace || mode == Mode::observe_writes || mode == Mode::replaced ||
            mode == Mode::change_call) {
            source_runtime_register_write_observer(bank, &watching, [this](Word address, std::size_t bytes) {
                events.insert(events.end(), {pc, address, Word(bytes)});
                if (address != slot()) return;
                if (mode == Mode::activated_trace) second_trace = true;
                if (mode == Mode::change_call) put(input.gp[2], 0x7fc00003);
                if (mode == Mode::replaced) {
                    services.required_owner = [owner = Required{this}](auto &memory, auto &c, auto &a, auto &o) {
                        owner(memory, c, a, o);
                        a.gp[0] = 0x123456;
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

    void invoke(Abi &a) {
        sound::LoopContext context{bank, controls, observer, services, nullptr};
        sound::Floating held(a, controls);
        __m128 xm[8];
        for (int i = 0; i < 8; ++i) xm[i] = sound::xmm(a, i);
        // The caller's SSE register file is live. Its last serialized
        // image need not contain the current XMM7.
        a.xmm[7][0] ^= 0xffffffff;
        if (mode == Mode::revised_point) put(input.gp[2], 0xc1528000);
        if (mode == Mode::stale_point || mode == Mode::stale_structure || mode == Mode::stale_portal) {
            if (const auto *route = roots::Provider::current) {
                const Abi before = a;
                roots::Distance wrong{resume, a.gp[0], a.gp[1], a.gp[2]};
                if (mode == Mode::stale_point) ++wrong.point;
                if (mode == Mode::stale_portal) ++wrong.portal;
                if (mode == Mode::stale_structure) ++wrong.structure;
                require(!route->distance(route->context, bank, services, a, xm, wrong) && same(a, before),
                        "stale inputs");
            }
            sound::ext_call(context, a, xm, resume, 0x14dd70u);
        } else
            sound::distance_call(context, a, xm, resume);
        for (int i = 0; i < 8; ++i)
            require(native_tu15_leaves::same_bits(xm[i], sound::xmm(a, i)), "caller XMM result");
    }
    Owner owner(const Serial &s) {
        serial = &s;
        return {bank,
                s,
                mode == Mode::parked ? nullptr : this,
                pc,
                mode == Mode::bad_extent ? input.gp[4] : stack,
                stack + 0x1000,
                [](const void *p, Word, std::size_t) noexcept {
                    return static_cast<const Fixture *>(p)->mode != Mode::watched;
                }};
    }
    Result run(bool enabled) {
        Serial sn(bank,
                  mode == Mode::every_store ? Serial::Visibility::EveryStore : Serial::Visibility::CallBoundary);
        Owner permit = owner(sn);
        Abi abi = input;
        const auto before = serial->load();
        std::string fault;
        {
            const Word frame = input.gp[4] + depth + (mode == Mode::wrong_frame ? 4 : 0);
            std::optional<transfer::RequestScope<Fixture>> request, different;
            std::optional<roots::Scope<Fixture>> scope, other;
            if (mode != Mode::no_request) request.emplace(permit, services, *this, controls, frame);
            if (enabled) scope.emplace(permit, services, *this, frame);
            if (enabled && mode == Mode::nesting) other.emplace(permit, services, *this, frame);
            if (mode == Mode::changed_request) different.emplace(permit, services, *this, controls, frame);
            try {
                invoke(abi);
            } catch (const std::exception &e) {
                fault = e.what();
            }
        }
        require(!roots::Provider::current && !transfer::RequestProvider::current, "leaked scope");
        return {abi, pc, calls, serial->load() - before, bank.checkpoint(), events, stores, fault};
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
    require(result.cursor == row.at("exit"), "Wrong return or branch");
    // The native caller stores the CALL word with no record observer.
    // Compare it in the physical bank below and all five child notifications here.
    if (current.mode == Mode::observed)
        require(std::ranges::equal(result.stores, std::span(stores).subspan(1)), "Physical ordered stores");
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
    Word checked{}, direct{}, interrupted{}, physical_cases{}, observed{}, aliases{};
    void compare(const Json &row, const std::vector<Store> &stores, Mode mode, bool enabled, Word stop = 0) {
        Fixture baseline(row, mode, stop), candidate(row, mode, stop);
        const auto before = baseline.run(false), after = candidate.run(true);
        const bool selected = enabled &&
                              (mode == Mode::normal || mode == Mode::revised_point || mode == Mode::exact_point) &&
                              row.at("direct").get<bool>();
        if (!same(before.abi, after.abi) || before.memory != after.memory || before.cursor != after.cursor ||
            before.events != after.events || before.writes != after.writes || before.fault != after.fault ||
            before.stores != after.stores || before.calls != after.calls + unsigned(selected)) {
            differences(before.abi, after.abi);
            std::cerr << row.at("name") << " mode " << int(mode) << " stop " << stop << " calls " << before.calls
                      << '/' << after.calls << " cursor " << std::hex << before.cursor << '/' << after.cursor
                      << " failure " << before.fault << '/' << after.fault << '\n';
            throw std::runtime_error("checked result differs");
        }
        if (mode == Mode::normal || mode == Mode::observed) {
            physical(row, stores, candidate, after);
            ++physical_cases;
            if (mode == Mode::normal)
                aliases += row.at("alias").get<bool>();
            else
                observed += after.stores.size();
        }
        if (mode == Mode::short_point || mode == Mode::stopped_guard || mode == Mode::stopped_store ||
            mode == Mode::stopped_child || mode == Mode::read_only || mode == Mode::missing_row ||
            mode == Mode::missing_point || mode == Mode::missing_collision || mode == Mode::missing_table ||
            mode == Mode::missing_portal) {
            require(!after.fault.empty(), "unexpected control completion");
            ++interrupted;
        }
        if (mode == Mode::short_point) require(after.cursor == 0x14dd7d && after.writes == 1, "short point prefix");
        if (mode == Mode::stopped_guard) require(after.writes == stop - 1, "guard prefix");
        if (mode == Mode::stopped_store) require(after.writes == stop + 1, "observer prefix");
        if (mode == Mode::replaced) require(after.abi.gp[0] == 0x123456, "replacement ignored");
        if (mode == Mode::activated_trace || mode == Mode::preexisting_trace || mode == Mode::preexisting_callback)
            require(after.events.size() > 5, "trace ignored");
        direct += selected;
        ++checked;
    }
};
} // namespace
int main(int argc, char **argv) try {
    require(argc == 3, "input and mode");
    const Json rows = Json::parse(std::ifstream(argv[1]));
    const auto mode = std::string_view(argv[2]);
    const bool enabled = mode == "direct";
    Totals totals;
    for (auto &row : rows) {
        const Word n = row.at("id");
        const auto stores = stream(row);
        totals.compare(row, stores, Mode::normal, enabled);
        if (!enabled) continue;
        totals.compare(row, stores, Mode::observed, true);
        if (n < 6) {
            for (unsigned stop = 1; stop <= 6; ++stop) {
                totals.compare(row, stores, Mode::stopped_guard, true, stop);
                if (stop < 6) totals.compare(row, stores, Mode::stopped_store, true, stop);
            }
            for (unsigned m = unsigned(Mode::stopped_child); m < unsigned(Mode::count); ++m)
                totals.compare(row, stores, Mode(m), true);
        }
    }
    const auto *m = roots::distance_counts();
    require(m && m->direct == totals.direct && m->direct == m->gain + m->pan + m->background &&
                m->stores == m->direct * 6 && m->inside + m->outside == m->direct &&
                m->calls == m->direct + m->inputs + m->writes + m->policy &&
                (enabled ? (m->pan && m->gain && m->background && m->inside && m->outside) : !m->calls),
            "accounting");
    std::cout << Json{{"checked", totals.checked},
                      {"direct", totals.direct},
                      {"physical", totals.physical_cases},
                      {"observed", totals.observed},
                      {"aliases", totals.aliases},
                      {"faults", totals.interrupted},
                      {"calls", m->calls},
                      {"inside", m->inside},
                      {"outside", m->outside},
                      {"pan", m->pan},
                      {"gain", m->gain},
                      {"background", m->background},
                      {"stores", m->stores},
                      {"policy", m->policy},
                      {"inputs", m->inputs},
                      {"writes", m->writes}}
              << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
