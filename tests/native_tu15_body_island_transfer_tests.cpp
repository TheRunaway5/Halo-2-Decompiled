// Managed by validate_native_body_island_transfer_tu15.py. The two callers
// retain their ordinary entry and have an extra stop just after CMP.
#include "physics/runtime/native_tu15_body_island_transfer_kernel.hpp"
#include "native_tu15_motion_transfer_common.hpp"
#include "island_transform.inc"
#include "island_tick.inc"

namespace {
using namespace motion_transfer_test;
namespace island = native_body_island_transfer;
#include "island_owner.inc"

enum class Case {
    clean, presented, full, republished, republished_stale, republished_traced, missing_body, missing_island,
    guard_output, protect_output, output_fp, observer, observer_throw, guard, protect_arg, protect_call,
    replace_arg, registered, watch_serial, anchored, unsealed, retired, wrong_cursor, wrong_owner,
    wrong_stack, wrong_executor, policy, trace, second_trace, no_provider, nested_provider, nested_caller,
    split_stack, missing_output, readonly_output, misaligned, wrong_image, live_x87, live_mmx, count
};
struct Result {
    Abi packet;
    Word cursor, external;
    std::uint64_t writes;
    SourceRuntimeMemory::Checkpoint memory;
    std::vector<Word> events;
    std::vector<Store> observed;
    std::string fault;
};
struct Fixture {
    static constexpr Word component = 0x61000600u, table = 0x61000800u, body = 0x610002c0u;
    SourceRuntimeMemory bank;
    Services services;
    Abi input{};
    Observer observer;
    Word site{}, pc{}, other_pc{}, external{};
    bool trace{}, trace2{}, current = true, guarded{}, observed{}, nested_caller_frame{};
    unsigned execution_depth = 1;
    std::vector<Word> vehicle_input_resets, events;
    std::vector<Store> stores;
    const Serial *serial{};
    Case test;
    bool transfer;
    struct Receipt { bool anchored{}; } receipt;
    bool transform() const { return site == island::transform_site; }
    bool full() const { return test >= Case::full && test <= Case::republished_traced; }

    struct Required {
        Fixture *f;
        void operator()(SourcePhysicsContactMemory &memory, const SourcePhysicsContactRuntimeCall &call,
                        Abi &packet, const Observer &observer) const {
            require(&memory == &f->bank && !call.tail && call.target == island::target &&
                    call.instruction == f->site, "Unexpected island call");
            ++f->external;
            physics_step_detail::FpScope scope({0x27fu, 0x1f80u});
            ObservedWorldState state{memory, observer, f->services, SourcePhysicsContactImage::TitleUpdate15};
            state.load(packet);
            state.selected_observation_pcs = true;
            try { run_3121a0(state); }
            catch (...) { packet = state.save(); throw; }
            packet = state.save();
        }
        static bool matches(const Services::RequiredOwner &fn, const void *expected) noexcept {
            const auto *callback = fn.target<Required>();
            return callback && callback->f == expected;
        }
    };
    static bool valid_frame_transfer(const void *context, const island::Owner &owner, const Services &services) noexcept {
        const auto &f = *static_cast<const Fixture *>(context);
        return f.current && owner.receipts == &f.receipt && &owner.bank == &f.bank && &owner.cursor == &f.pc &&
               &services == &f.services && &owner.serial == f.serial;
    }
    void put(Word address, Word value) { bank.write(address, std::as_bytes(std::span(&value, 1))); }
    void full_setup() {
        put(component + 4, transform() ? (test == Case::full ? 0u : 64u) : 0x24u);
        put(component + 0x70u, table);
        put(component + 0x74u, 1);
        put(table + 0x40u, body);
        put(body + 8u, 1);
        put(body + 0x40u, 1);
        put(body + 0x44u, 0);
        put(body + 0x3cu, 0x61000b00u);
        put(0x61000b00u, 0x61000c00u);
        put(0x61000c18u, 0x370000u);
        if (transform()) {
            input.gp[0] = 0x61001000u;
            input.gp[3] = component;
            input.gp[1] = 0;
        } else {
            for (auto at : {0x51d000u, 0x52b000u})
                bank.mount(at, std::vector<std::byte>(4096), Access::ReadWrite, "tick globals");
            put(0x51df54u, 0x61000d00u);
            put(0x52be68u, 0x61000d10u);
            input.gp[7] = component;
        }
    }
    void route(WorldState &state, Word target, Word pc) {
        if (target == island::target) {
            state.required(pc, target, false);
            return;
        }
        require(full(), "Unexpected surrounding owner");
        events.insert(events.end(), {pc, target});
        switch (target) {
        case 0x1d9ec0u: state.gp[0] = 1; break;
        case 0xbda50u: break;
        case 0x370000u: state.gp[0] = 6; break;
        case 0x2e4470u: state.gp[4] += 4; break;
        case 0x1d7260u:
        case 0x2e4650u:
            state.gp[4] += 4;
            if (test == Case::full) break;
            // Replace a body before this invocation's key loads. The
            // original row is inactive, the replacement is active.
            put(table + 0x40u, body + 0x100u);
            put(body + 0x108u, 1);
            put(body + 0x140u, 1);
            put(body + 0x144u, 0x61000440u);
            put(0x61000469u, 0xf1u);
            if (test == Case::republished_stale) current = false;
            if (test == Case::republished_traced) trace2 = true;
            break;
        default: throw std::runtime_error("Unexpected enclosing call " + std::to_string(target));
        }
        state.gp[4] += 4;
    }

    Fixture(const Json &row, Case scenario, bool direct) : test(scenario), transfer(direct) {
        site = row.at("site");
        input.gp = row.at("gp");
        input.xmm = row.at("xmm");
        input.eflags = row.at("eflags");
        floating(input, row.at("before_fp"));
        for (const auto &region : row.at("banks")) {
            const Word at = region.at("address");
            const auto bytes = decode(region.at("before"));
            if ((test == Case::missing_output || test == Case::readonly_output) && at == stack) {
                const Word split = input.gp[4] - stack + 15u;
                bank.mount(at, std::span(bytes).first(split), Access::ReadWrite, "stack prefix");
                if (test == Case::readonly_output)
                    bank.mount(at + split, std::span(bytes).subspan(split, 1), Access::ReadOnly, "protected output");
                bank.mount(at + split + 1u, std::span(bytes).subspan(split + 1u), Access::ReadWrite, "stack tail");
            } else if (test == Case::split_stack && at == stack) {
                const Word split = input.gp[4] - stack - 4u;
                bank.mount(at, std::span(bytes).first(split), Access::ReadWrite, "return");
                bank.mount(at + split, std::span(bytes).subspan(split), Access::ReadWrite, "argument");
            } else bank.mount(at, bytes, Access::ReadWrite, "island input");
        }
        if (full()) full_setup();
        if (test == Case::missing_body) {
            if (transform()) input.gp[7] = 0x73800000u;
            else put(table + input.gp[3] + 0x40u, 0x73800000u);
        }
        if (test == Case::missing_island) put(row.at("body").get<Word>() + 0x44u, 0x73200000u);
        if (test == Case::misaligned) ++input.gp[4];
        if (test == Case::live_x87) { input.x87_depth = 1; input.x87[0] = -1.25L; }
        if (test == Case::live_mmx) { input.active_mmx.emplace(); input.x87_status = 0; }
        if (test == Case::trace) trace = true;
        if (test == Case::second_trace) trace2 = true;
        if (test == Case::retired) current = false;
        if (test == Case::nested_caller) nested_caller_frame = true;
        if (test == Case::anchored) receipt.anchored = true;
        services.instruction = [this](Word instruction) {
            pc = instruction;
            if (trace || trace2) events.push_back(pc);
        };
        services.instruction_cursor = {&pc, &trace, &trace2, literal_sites, std::this_thread::get_id(),
                                       &services.instruction.target_type(), true, true};
        services.required_owner = Required{this};
        services.required_owner_policy = {&services.required_owner.target_type(), std::this_thread::get_id(),
                                          this, &Required::matches};
        if (test == Case::wrong_executor) services.required_owner_policy.executor = {};
        if (test == Case::policy) services.required_owner_policy.owner = &other_pc;
        if (test == Case::observer || test == Case::observer_throw || (test == Case::clean && !transfer))
            observer = [this](const Store &event) {
                stores.push_back(event);
                if (test == Case::observer_throw && event.instruction == site)
                    throw std::runtime_error("Injected CALL observation failure");
            };
        if (test == Case::registered || test == Case::replace_arg) {
            source_runtime_register_write_observer(bank, this, [this](Word at, std::size_t size) {
                events.insert(events.end(), {pc, at, Word(size)});
                if (test == Case::replace_arg && pc == site && at == input.gp[4] - 8u)
                    put(at + 4u, 0x61000701u);
            });
            observed = true;
        }
        if ((test >= Case::guard_output && test <= Case::output_fp) ||
            (test >= Case::guard && test <= Case::protect_call)) {
            source_runtime_register_write_guard(bank, this, [this](Word at, std::size_t size) {
                events.insert(events.end(), {pc, at, Word(size)});
                if ((test == Case::protect_output && size == 1) ||
                    (test == Case::protect_arg && at == input.gp[4] - 4u) ||
                    (test == Case::protect_call && at == input.gp[4] - 8u))
                    throw std::runtime_error("Injected island protection");
                if (test == Case::output_fp && size == 1) {
                    _mm_setcsr(_mm_getcsr() ^ 0x6021u);
                    source_load_x87_exception_flags(0x1du);
                }
            }, test <= Case::output_fp ? input.gp[4] + 15u : 0u);
            guarded = true;
        }
    }
    ~Fixture() {
        if (observed) source_runtime_unregister_write_observer(bank, this);
        if (guarded) source_runtime_unregister_write_guard(bank, this);
    }

    Result run(unsigned iterations = 1) {
        physics_step_detail::FpScope ambient(*input.floating_point);
        Serial counter(bank, Serial::Visibility::CallBoundary);
        serial = &counter;
        std::optional<Serial> extra;
        if (test == Case::watch_serial) extra.emplace(bank);
        const Services copy = services;
        island::Owner permit{bank, counter, &receipt, test == Case::wrong_cursor ? other_pc : pc,
            test == Case::wrong_stack ? input.gp[4] - 4u : stack, stack + 8192u,
            [](const void *context, Word, std::size_t) noexcept {return !static_cast<const Receipt *>(context)->anchored;}};
        if (test != Case::unsealed) PhysicsLiveWorldTu15::seal(services);
        WorldState state{bank, observer, services, test == Case::wrong_image ? SourcePhysicsContactImage::MapPack11
                                                                           : SourcePhysicsContactImage::TitleUpdate15};
        // Both real parents have already written their stack when execution
        // reaches the physical slice. Establish the same warm bank identity.
        put(input.gp[4] - 128, 0);
        events.clear();
        const auto before = counter.load();
        std::string fault;
        auto invoke = [&](const Lease *lease) {
            std::optional<island::Scope<Fixture>> scope, nested;
            if (transfer && test != Case::no_provider)
                scope.emplace(permit, test == Case::wrong_owner ? copy : services, *this, lease);
            if (transfer && test == Case::nested_provider) nested.emplace(permit, services, *this);
            try {
                for (unsigned i = 0; i < iterations; ++i) {
                    state.load(input);
                    if (transform()) {
                        pc = 0x1d9005u;
                        auto dispatch = [this](WorldState &value, Word entry, Word instruction) {
                            route(value, entry, instruction);
                        };
                        native_object_motion_tail::transform::Component<0x1d8fa0u, WorldState, decltype(dispatch)>
                            frame(state, &pc, nullptr, dispatch);
                        frame.load();
                        if (full()) frame.set_body();
                        else frame.compare_slice();
                    } else {
                        auto dispatch = [this](WorldState &value, Word entry, Word instruction, bool tail) {
                            require(!tail, "Unexpected tick tail");
                            route(value, entry, instruction);
                        };
                        native_object_component_tick::Frame<WorldState, decltype(dispatch)>
                            frame(state, dispatch, nullptr, &pc);
                        if (full()) frame.update();
                        else frame.compare_slice();
                    }
                }
            } catch (const std::exception &error) { fault = error.what(); }
        };
        if (test == Case::presented) {
            const auto lease = Lease::for_call_boundary(bank,
                std::array{SourceRuntimeNativeWriteRange{stack, 8192u}}, counter);
            require(bool(lease) || std::getenv("HALO2_REFERENCE_WRITE_DISPATCH"), "Missing placement lease");
            invoke(lease ? &lease : nullptr);
        } else invoke(nullptr);
        require(!island::Provider::current, "Stale body-island provider");
        return {state.save(), pc, external, counter.load() - before, bank.checkpoint(), events, stores, fault};
    }
};

struct Summary {
    bool enabled{};
    unsigned comparisons{}, physical{}, ordered{}, full{}, transform{}, tick{}, presented{}, faults{}, external{};
    void original(const Json &row, const Fixture &fixture, const Result &actual, const Result &checked) {
        Abi expected = fixture.input;
        expected.gp = row.at("final_gp");
        expected.xmm = row.at("final_xmm");
        expected.eflags = row.at("final_eflags");
        floating(expected, row.at("final_fp"));
        if (!same(expected, actual.packet)) {
            differences(expected, actual.packet);
            throw std::runtime_error("Xbox island registers differ");
        }
        std::vector<Store> records;
        for (const auto &write : row.at("writes"))
            records.push_back({write.at("instruction"), write.at("address"), decode(write.at("before")),
                               decode(write.at("written"))});
        require(records == checked.observed && records.size() == actual.writes, "Xbox island write order");
        for (const auto &region : row.at("banks")) {
            const auto bytes = decode(region.at("after"));
            const auto span = fixture.bank.view(region.at("address").get<Word>(), bytes.size());
            require(std::equal(span.begin(), span.end(), bytes.begin()), "Xbox island bank mismatch");
        }
        ++physical;
        ordered += records.size();
    }
    void compare(const Json &row, Case test) {
        Fixture reference(row, test, false), candidate(row, test, true);
        const auto checked = reference.run(), actual = candidate.run();
        if (!same(checked.packet, actual.packet) || checked.cursor != actual.cursor ||
            checked.writes != actual.writes || checked.memory != actual.memory || checked.events != actual.events ||
            (test != Case::clean && checked.observed != actual.observed) || checked.fault != actual.fault) {
            std::cerr << "Body-island " << row.at("id") << " test " << unsigned(test) << " pc "
                      << checked.cursor << '/' << actual.cursor << " writes " << checked.writes << '/'
                      << actual.writes << " faults " << checked.fault << '/' << actual.fault << '\n';
            differences(checked.packet, actual.packet);
            throw std::runtime_error("Typed body-island outcome changed");
        }
        const bool admitted = enabled && test <= Case::republished;
        const auto bypassed = checked.external - actual.external;
        const bool fault = test == Case::missing_body || test == Case::missing_island ||
                           test == Case::missing_output || test == Case::readonly_output ||
                           test == Case::protect_output || test == Case::protect_arg ||
                           test == Case::protect_call || test == Case::observer_throw || test == Case::live_mmx;
        if (bypassed != unsigned(admitted) || !actual.fault.empty() != fault ||
            (!fault && checked.external != 1)) {
            std::cerr << "Admission " << row.at("id") << " test " << unsigned(test)
                      << " calls " << checked.external << '/' << actual.external << " pc " << actual.cursor
                      << " fault " << actual.fault << '\n';
            throw std::runtime_error("Unexpected island admission or fault");
        }
        if (test == Case::clean) original(row, candidate, actual, checked);
        if (test == Case::republished) {
            const Word top = candidate.input.gp[4];
            const Word output = candidate.transform() ? ((top - 4u) & ~15u) - 0x90u + 15u : top - 0x3cu + 15u;
            require(std::to_integer<unsigned>(candidate.bank.view(output, 1).front()) == 0xf1u,
                    "Reused stale body after a child republished the row");
        }
        ++comparisons;
        full += candidate.full();
        faults += fault;
        external += actual.external;
        transform += candidate.transform() && bypassed;
        tick += !candidate.transform() && bypassed;
        presented += test == Case::presented && bypassed;
    }
};
} // namespace

int main(int argc, char **argv) try {
    require(argc == 3, "Supply island cases and mode");
    std::ifstream stream(argv[1]);
    const auto rows = Json::parse(stream);
    const std::string mode = argv[2];
    if (mode == "bench") {
        Fixture sample(rows[3], Case::clean, true);
        constexpr unsigned iterations = 100000;
        const auto start = std::chrono::steady_clock::now();
        const auto result = sample.run(iterations);
        const auto elapsed = std::chrono::steady_clock::now() - start;
        require(result.fault.empty() && result.external == (island::reference() ? iterations : 0u),
                "Island timing route changed");
        std::cout << Json{{"ns", std::chrono::duration<double, std::nano>(elapsed).count() / iterations}} << '\n';
        return 0;
    }
    Summary totals{};
    totals.enabled = mode == "direct";
    for (const auto &row : rows) totals.compare(row, Case::clean);
    for (const auto index : {0u, 3u, 72u, 75u})
        for (unsigned i = unsigned(Case::presented); i < unsigned(Case::count); ++i)
            totals.compare(rows[index], Case(i));
    std::cout << Json{{"comparisons", totals.comparisons}, {"physical", totals.physical}, {"ordered", totals.ordered},
                      {"faults", totals.faults}, {"full", totals.full}, {"transform", totals.transform},
                      {"tick", totals.tick}, {"presented", totals.presented}, {"external", totals.external}} << '\n';
    return 0;
} catch (const std::exception &error) {
    std::cerr << error.what() << '\n';
    return 1;
}
