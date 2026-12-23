// Compiled by tools/validate_native_frame_wake_tu15.py.
#include "physics/runtime/native_tu15_frame_wake_scope.hpp"
#include "physics/runtime/native_tu15_pose_completion_c8b65.hpp"
#include "halo2/source_scene_device_constructor_tu15.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include "wake_component.inc"
#include <ctime>

namespace {
using namespace motion_transfer_test;
namespace wake = native_frame_wake;
using S = physics_world_runtime_detail::WorldState;
using Owner = native_frame_tick::Owner;
constexpr SourcePhysicsFactoryFloatingPoint controls{0x27f, 0x1f80};

enum class Mode {
    normal, guard, observe, stop_after, stale, nested, wrong_executor, active_fp, unsealed, wrong_cursor,
    switch_trace, replaced, lost_owner, watched, split, changed_image, no_controls, active_mmx,
    redirected_handle, rewritten_return, child_trace, stop_child, changed_fp, stop_fp, status_only, unmasked, unreadable, read_only, count
};

struct Result {
    Abi abi;
    std::array<std::uint32_t, 4> hardware;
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
    Mode mode;
    Word site, top, pc{}, calls{}, stop{}, guarded{};
    bool trace{}, second{}, nested_caller_frame{}, changed{}, recording{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;

    std::vector<std::vector<std::byte>> preimages;

    struct Required {
        Fixture *self;
        void operator()(SourcePhysicsContactMemory &m, const SourcePhysicsContactRuntimeCall &call,
                        Abi &abi, const Observer &o) const {
            require(&m == &self->bank && call.instruction == self->site && !call.tail &&
                    call.target == wake::target, "Wrong required call");
            ++self->calls;
            source_run_scene_device_constructor_tu15(m, call.target, abi, controls, self->services, o);
        }
        static bool matches(const Services::RequiredOwner &fn, const void *expected) noexcept {
            const auto *p = fn.target<Required>();
            return p && p->self == expected;
        }
    };
    static bool valid_frame_transfer(const void *ctx, const Owner &owner, const Services &active) noexcept {
        const auto &self = *static_cast<const Fixture *>(ctx);
        return self.mode != Mode::stale && &self.services == &active && owner.receipts == &self &&
               &owner.bank == &self.bank && &owner.cursor == &self.pc && &owner.serial == self.serial &&
               active.immutable_instruction_cursor.identifies(active) && Required::matches(active.required_owner, ctx);
    }
    static bool unwatched(const void *ctx, Word, std::size_t) noexcept {
        return static_cast<const Fixture *>(ctx)->mode != Mode::watched;
    }
    void put(Word at, Word value) { bank.write(at, std::as_bytes(std::span(&value, 1))); }
    void guard(Word at, std::size_t bytes) {
        events.insert(events.end(), {pc, at, Word(bytes)});
        if (mode == Mode::normal) {
            const auto before = bank.view(at, bytes);
            preimages.emplace_back(before.begin(), before.end());
        }
        if (++guarded == stop) throw std::runtime_error("rejected write");
        if (pc == site) {
            if (mode == Mode::wrong_cursor) ++pc;
            if (mode == Mode::switch_trace) second = true;
            if (mode == Mode::lost_owner) services.required_owner = {};
            if (mode == Mode::replaced)
                services.required_owner = [owner = Required{this}](auto &m, const auto &c, auto &abi, const auto &o) {
                    owner(m, c, abi, o);
                    abi.gp[0] ^= 0x50505050u;
                };
        }
        if (pc == 0xbda98u && !changed) {
            changed = true;
            if (mode == Mode::redirected_handle) put(at + 4, 0);
            if (mode == Mode::rewritten_return) put(top, 0x72730000u);
            if (mode == Mode::child_trace || mode == Mode::stop_child) second = true;
            if (mode == Mode::changed_fp || mode == Mode::stop_fp) {
                constexpr std::uint16_t cw = 0x67f;
                asm volatile("fldcw %0" :: "m"(cw) : "memory");
                _mm_setcsr(0x3f91u);
                physics_contact_runtime_detail::source_load_x87_exception_flags(0x25u);
                if (mode == Mode::stop_fp) throw std::runtime_error("stopped with changed FP");
            }
            if (mode == Mode::status_only)
                asm volatile("fld1\n\tftst\n\tfstp %%st(0)" ::: "st", "memory");
            if (mode == Mode::unmasked) {
                _mm_setcsr(0x1f00u);
                throw std::runtime_error("stopped after unmasking");
            }
        }
    }
    Fixture(const Json &row, Mode selection, Word failure = 0, bool timed = false)
        : mode(selection), site(row.at("site")), top(row.at("top")), stop(failure) {
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        input.fs_base = 0x62300000u;
        floating(input, row.at("before_fp"));
        for (const auto &region : row.at("banks")) {
            const Word base = region.at("address");
            auto data = decode(region.at("before"));
            if (base == stack && mode == Mode::split) {
                const auto n = top + 2u - base;
                bank.mount(base, std::span(data).first(n), Access::ReadWrite, "split start");
                bank.mount(base+n, std::span(data).subspan(n), Access::ReadWrite, "split end");
            } else {
                bank.mount(base, data, mode == Mode::read_only && base == 0x61000000u ?
                           Access::ReadOnly : Access::ReadWrite, "wake fixture");
            }
        }
        if (mode == Mode::unreadable) put(0x4ecbd0, 0x73210000u);
        if (mode == Mode::active_fp) { input.x87_depth = 1; input.x87[0] = 2.25L; }
        if (mode == Mode::active_mmx) {
            input.active_mmx.emplace();
            input.x87_status &= ~0x3800u;
        }
        if (mode == Mode::nested) nested_caller_frame = true;
        services.instruction = [this](Word value) {
            pc = value;
            events.push_back(value);
            if (mode == Mode::stop_child && value == 0xbe7e4u)
                throw std::runtime_error("child callback stopped");
        };
        services.instruction_cursor = {&pc, &trace, &second, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        if (mode == Mode::wrong_executor) services.required_owner_policy.executor = {};
        if (mode != Mode::unsealed) PhysicsLiveWorldTu15::seal(services);
        if (mode == Mode::observe || mode == Mode::stop_after) {
            observer = [this](const Store &event) {
                stores.push_back(event);
                if (mode == Mode::stop_after && event.instruction == 0xbda98u)
                    throw std::runtime_error("stopped after store");
            };
        }
        if (!timed) {
            source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t bytes) { guard(at, bytes); });
            recording = true;
        }
    }
    ~Fixture() {
        if (recording) source_runtime_unregister_write_guard(bank, this);
    }

    void invoke(S &s) {
        if (site == wake::component) {
            auto dispatch = [](S &state, Word target, Word from, bool tail) {
                state.required(from, target, tail);
            };
            native_object_component_tick::Frame<S, decltype(dispatch)> tick(s, dispatch, nullptr, &pc);
            tick.publish_object_and_acceleration();
        } else {
            auto notify = [](S &state) { state.required(wake::pose, wake::target, false); };
            if (!native_pose_completion_c8b65::run(s, notify))
                throw std::runtime_error("pose caller refused");
        }
    }

    Result run(bool enabled) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial serial_number(bank, Serial::Visibility::CallBoundary);
        serial = &serial_number;
        Owner permit{bank, serial_number, this, pc, stack, stack + 4096, &unwatched};
        S state(bank, observer, services, mode == Mode::changed_image ?
                SourcePhysicsContactImage::MapPack11 : SourcePhysicsContactImage::TitleUpdate15);
        state.load(input);
        const auto before = serial->load();
        std::string fault;
        {
            std::optional<wake::Scope<Fixture>> scope, nested;
            if (enabled) scope.emplace(permit, services, *this, controls, wake::enter);
            if (enabled && mode == Mode::no_controls)
                nested.emplace(permit, services, *this, SourcePhysicsFactoryFloatingPoint{0, 0}, wake::enter);
            try { invoke(state); }
            catch (const std::exception &e) { fault = e.what(); }
        }
        require(!wake::Provider::current, "Leaked wake scope");
        // Compare the x87 control, status and tag words and the complete
        // MXCSR. Host instruction and data pointers vary across invocations.
        std::array<std::uint32_t, 7> raw{};
        asm volatile("fnstenv %0\n\tfldenv %0" : "=m"(raw) :: "memory");
        std::array<std::uint32_t, 4> hardware{raw[0] & 0xffffu, raw[1] & 0xffffu, raw[2] & 0xffffu, _mm_getcsr()};
        return {state.save(), hardware, pc, calls, serial->load() - before, bank.checkpoint(), events, stores, fault};
    }

    std::uint64_t time_calls(bool direct, unsigned iterations) {
        physics_step_detail::FpScope environment(*input.floating_point);
        Serial counter(bank, Serial::Visibility::CallBoundary);
        serial = &counter;
        Owner owner{bank, counter, this, pc, stack, stack + 4096, &unwatched};
        S state(bank, observer, services, SourcePhysicsContactImage::TitleUpdate15);
        state.load(input);
        std::optional<wake::Scope<Fixture>> scope;
        if (direct) scope.emplace(owner, services, *this, controls, wake::enter);
        auto repeat = [&](unsigned count) {
            for (unsigned i = 0; i < count; ++i) {
                state.gp = input.gp;
                state.flags.load(input.eflags);
                invoke(state);
            }
        };
        auto clock = [] {
            struct timespec t{};
            if (clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t)) throw std::runtime_error("Thread clock unavailable");
            return t.tv_sec * 1000000000ull + t.tv_nsec;
        };
        repeat(64);
        const auto start = clock();
        repeat(iterations);
        const auto elapsed = clock() - start;
        require(calls == (direct ? 0 : iterations + 64), "Unexpected timing route");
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
    require(result.fault.empty(), "Original did not fault");
    const auto &writes = row.at("stores");
    std::vector<Word> address_log;
    require(current.preimages.size() == writes.size(), "Original store count differs");
    for (std::size_t i = 0; i < writes.size(); ++i) {
        const auto &w = writes[i];
        require(current.preimages[i] == decode(w[2]), "Original store preimage differs");
        address_log.insert(address_log.end(), {w[0], w[1], Word(decode(w[3]).size())});
    }
    if (address_log != result.events) {
        std::cerr << "original " << Json(address_log) << " versus " << Json(result.events) << '\n';
        throw std::runtime_error("Original store locations differ");
    }
    for (const auto &region : row.at("banks")) {
        auto data = decode(region.at("before"));
        const Word base = region.at("address");
        for (const auto &w : writes) {
            const auto offset = w[1].get<Word>() - base;
            if (offset >= data.size()) continue;
            const auto bytes = decode(w[3]);
            require(bytes.size() <= data.size() - offset &&
                    std::ranges::equal(decode(w[2]), std::span(data).subspan(offset, bytes.size())), "Store preimage");
            std::memcpy(data.data() + offset, bytes.data(), bytes.size());
        }
        require(std::ranges::equal(data, current.bank.view(base, data.size())), "Original memory differs");
    }
}
} // namespace

int main(int argc, char **argv) try {
    require(argc == 3, "Expected input cases and mode");
    const auto rows = Json::parse(std::ifstream(argv[1]));
    if (std::string_view(argv[2]) == "bench") {
        constexpr unsigned iterations = 2000;
        Json costs = Json::array();
        for (unsigned i = 0; i < 16; ++i) {
            const auto &row = rows.at(i);
            Json pairs = Json::array();
            for (unsigned k = 0; k < 11; ++k) {
                std::array<double, 2> times;
                for (unsigned j : {k % 2, 1 - k % 2}) {
                    Fixture fixture(row, Mode::normal, 0, true);
                    times[j] = double(fixture.time_calls(j != 0, iterations)) / iterations;
                }
                pairs.push_back(times);
            }
            costs.push_back({{"name",row.at("name")},{"pairs",pairs},{"iterations",iterations}});
        }
        std::cout << costs << '\n';
        return 0;
    }
    const bool active = std::string_view(argv[2]) == "direct";
    std::uint64_t comparisons{}, direct{}, interrupted{}, stopped{}, prefixes{};
    const auto *stats = wake::counts();
    require(stats, "Missing counters");
    for (const auto &row : rows) {
        const unsigned modes = active && row.at("id").get<unsigned>() < 16 ? unsigned(Mode::count) : 1;
        const auto &writes = row.at("stores");
        const auto call = std::find_if(writes.begin(), writes.end(), [&](const auto &w) { return w[0] == row.at("site"); });
        const auto at_call = std::distance(writes.begin(), call) + 1;
        for (unsigned n = 0; n < modes; ++n) {
            const auto mode = Mode(n);
            for (unsigned i = 1; i <= (mode == Mode::guard ? writes.size() : 1); ++i) {
                Fixture baseline(row, mode, mode == Mode::guard ? i : 0);
                Fixture candidate(row, mode, mode == Mode::guard ? i : 0);
                const auto checked = baseline.run(false);
                const auto before = stats->direct + stats->faults;
                const auto failures = stats->faults;
                const auto actual = candidate.run(true);
                const bool selected = active && (mode == Mode::normal || (mode == Mode::guard && i > at_call) ||
                        mode == Mode::redirected_handle || mode == Mode::rewritten_return ||
                        mode == Mode::child_trace || mode == Mode::stop_child ||
                        mode == Mode::changed_fp || mode == Mode::stop_fp || mode == Mode::status_only || mode == Mode::unmasked ||
                        mode == Mode::unreadable || mode == Mode::read_only);
                if (!same(checked.abi, actual.abi) || checked.hardware != actual.hardware || checked.memory != actual.memory ||
                    checked.cursor != actual.cursor || checked.events != actual.events ||
                    baseline.preimages != candidate.preimages ||
                    checked.writes != actual.writes || checked.fault != actual.fault || checked.stores != actual.stores ||
                    checked.calls != actual.calls + unsigned(selected) ||
                    stats->direct + stats->faults != before + unsigned(selected)) {
                    differences(checked.abi, actual.abi);
                    std::cerr << "environment " << Json(checked.hardware) << "/" << Json(actual.hardware) << '\n';
                    std::cerr << "case " << row.at("name") << " mode " << n << " i " << i
                              << " pc " << checked.cursor << "/" << actual.cursor << " calls "
                              << checked.calls << "/" << actual.calls << " expected direct " << selected
                              << " writes " << checked.writes << "/" << actual.writes
                              << " faults " << checked.fault << "/" << actual.fault << '\n';
                    throw std::runtime_error("Checked dispatch differs");
                }
                if (mode == Mode::normal && active) physical(row, candidate, actual);
                if (mode == Mode::guard) {
                    require(actual.fault == "rejected write" && actual.events.size() == i*3, "Guard prefix");
                    ++prefixes;
                }
                if (mode == Mode::stop_after) require(actual.fault == "stopped after store", "Observer stop");
                if (mode == Mode::stop_child) require(actual.fault == "child callback stopped", "Child stop");
                if (mode == Mode::stop_fp) require(actual.fault == "stopped with changed FP", "FP stop");
                if (mode == Mode::unmasked) require(!actual.fault.empty(), "Unmasked stop");
                if (mode == Mode::replaced) require(actual.calls == 1, "Replaced owner was skipped");
                ++comparisons;
                stopped += !actual.fault.empty();
                interrupted += stats->faults != failures;
                direct += selected && stats->faults == failures;
            }
        }
    }
    require(stats->direct == direct && stats->calls == stats->direct + stats->policy + stats->inputs + stats->faults &&
            stats->faults == interrupted && stats->direct == stats->component + stats->pose, "Wake accounting");
    std::cout << Json{{"comparisons",comparisons},{"direct",direct},{"stopped",stopped},{"prefixes",prefixes},
                      {"policy",stats->policy},{"inputs",stats->inputs},{"calls",stats->calls},
                      {"component",stats->component},{"pose",stats->pose},{"faults",stats->faults}} << '\n';
    return 0;
} catch (const std::exception &e) {
    std::cerr << e.what() << '\n';
    return 1;
}
